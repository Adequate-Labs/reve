#include "transfer.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <vector>
#include "transfer_page_gz.h"

// ---------- Wi-Fi transfer mode ----------

static WebServer server(80);
static Preferences prefs;
static String wifiSSID, wifiPass, statusText;
static bool wifiStarted = false, serverRunning = false, mdnsUp = false;
static File uploadFile;
static String uploadPath;
static bool uploadOk = false;

static String mediaName(String name) {
  String lower = name;
  lower.toLowerCase();
  if (!lower.endsWith(".avi") && !lower.endsWith(".jpg") && !lower.endsWith(".jpeg")) name += ".avi";
  return name;
}
static TransferCatalog catalog;

// --- Improv Wi-Fi over Serial (provisioning from the flasher page) ---
// Packet: "IMPROV" ver(1) type(1) len(1) data checksum(sum of all prior bytes & 0xFF)

static void improvSend(uint8_t type, const uint8_t *data, uint8_t len) {
  uint8_t sum = 0;
  uint8_t head[9] = {'I','M','P','R','O','V',1,type,len};
  for (int i = 0; i < 9; i++) sum += head[i];
  for (int i = 0; i < len; i++) sum += data[i];
  Serial.write(head, 9);
  Serial.write(data, len);
  Serial.write(sum);
}

static void improvState(uint8_t s) { improvSend(0x01, &s, 1); }
static void improvError(uint8_t e) { improvSend(0x02, &e, 1); }

static void improvResult(uint8_t cmd, std::vector<String> strings) {
  uint8_t buf[128];
  buf[0] = cmd;
  int p = 2;
  for (auto &s : strings) {
    buf[p++] = s.length();
    memcpy(buf + p, s.c_str(), s.length());
    p += s.length();
  }
  buf[1] = p - 2;
  improvSend(0x04, buf, p);
}

static String deviceURL() { return "http://" + WiFi.localIP().toString(); }

static bool wifiConnect(const String &ssid, const String &pass) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  for (int i = 0; i < 100 && WiFi.status() != WL_CONNECTED; i++) delay(100);
  return WiFi.status() == WL_CONNECTED;
}

static void improvRpc(uint8_t *d, uint8_t len) {
  if (len < 2) { improvError(0x01); return; }
  switch (d[0]) {
    case 0x01: {                                    // send Wi-Fi settings
      int sl = d[2], pl = (3 + sl < len) ? d[3 + sl] : 0;
      String ssid((char *)d + 3, sl), pass((char *)d + 4 + sl, pl);
      prefs.begin("wifi", false);
      prefs.putString("ssid", ssid);
      prefs.putString("pass", pass);
      prefs.end();
      wifiSSID = ssid; wifiPass = pass;
      improvState(0x03);                            // provisioning
      if (wifiConnect(ssid, pass)) {
        improvState(0x04);                          // provisioned
        improvResult(0x01, {deviceURL()});
      } else {
        improvError(0x03);
        improvState(0x02);
      }
      break;
    }
    case 0x02:                                      // request current state
      improvState(WiFi.status() == WL_CONNECTED ? 0x04 : 0x02);
      if (WiFi.status() == WL_CONNECTED) improvResult(0x02, {deviceURL()});
      break;
    case 0x03:                                      // request device info
      improvResult(0x03, {"memory-ornament", "1.0", "esp32-s3", "Memory Ornament"});
      break;
    default: improvError(0x02);
  }
}

void improvPoll() {
  // Broadcast state once a second for the first 15 s after boot: port open
  // resets the board, so client probes sent during boot are lost and the
  // client relies on our broadcast instead.
  static uint32_t nextAnnounce = 0;
  if (Serial && millis() < 15000 && millis() >= nextAnnounce) {
    nextAnnounce = millis() + 1000;
    improvState(WiFi.status() == WL_CONNECTED ? 0x04 : 0x02);
  }
  static uint8_t buf[260];
  static int pos = 0;
  while (Serial.available()) {
    uint8_t b = Serial.read();
    if (pos < 6) {                                  // resync on "IMPROV"
      if (b == "IMPROV"[pos]) buf[pos++] = b;
      else pos = (b == 'I') ? (buf[0] = b, 1) : 0;
      continue;
    }
    buf[pos++] = b;
    if (pos == 9 && buf[8] > 248) { pos = 0; continue; }
    if (pos < 9 || pos < 10 + buf[8]) continue;
    int len = buf[8];
    uint8_t sum = 0;
    for (int i = 0; i < 9 + len; i++) sum += buf[i];
    if (sum == buf[9 + len] && buf[6] == 1 && buf[7] == 0x03) improvRpc(buf + 9, len);
    else if (sum != buf[9 + len]) improvError(0x01);
    pos = 0;
  }
}

// --- web server ---

static String safeName(String n) {
  String out;
  for (char c : n) if (isalnum(c) || c == '.' || c == '-' || c == '_') out += c;
  return out;
}

static void handleUpload() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    uploadPath = "/" + mediaName(safeName(u.filename));
    uploadFile = SD_MMC.open(uploadPath, FILE_WRITE);
    uploadOk = (bool)uploadFile;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (uploadFile && uploadFile.write(u.buf, u.currentSize) != u.currentSize) uploadOk = false;
  } else if (u.status == UPLOAD_FILE_END) {
    if (uploadFile) uploadFile.close();
    if (uploadOk) catalog.uploaded(uploadPath);
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) uploadFile.close();
    uploadOk = false;
  }
}

static void startServer() {
  server.on("/", HTTP_GET, [] {
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html", (const char*)TRANSFER_PAGE_GZ, sizeof(TRANSFER_PAGE_GZ));
  });
  server.on("/list", HTTP_GET, [] {
    server.send(200, "application/json", catalog.listJson());
  });
  server.on("/delete", HTTP_GET, [] {
    if (!server.hasArg("name")) { server.send(400, "text/plain", "name required"); return; }
    String path = "/" + safeName(server.arg("name"));
    if (!SD_MMC.remove(path)) { server.send(500, "text/plain", "delete failed"); return; }
    catalog.removed(path);
    server.send(200, "text/plain", "deleted");
  });
  server.on("/upload", HTTP_POST, [] {
    server.send(uploadOk ? 200 : 500, "text/plain", uploadOk ? "ok" : "upload failed");
  }, handleUpload);
  server.begin();
  serverRunning = true;
}

void transferSetup(TransferCatalog callbacks) {
  catalog = callbacks;
  prefs.begin("wifi", true);
  wifiSSID = prefs.getString("ssid");
  wifiPass = prefs.getString("pass");
  prefs.end();
}

void transferInit() {
  if (wifiSSID.isEmpty()) {
    statusText = "No Wi-Fi saved\nUse the flasher page";
    return;
  }
  if (WiFi.status() != WL_CONNECTED && !wifiStarted) {
    wifiStarted = true;
    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSSID.c_str(), wifiPass.c_str());
  }
  statusText = "Connecting...";
}

bool transferPoll() {
  bool changed = false;
  if (WiFi.status() == WL_CONNECTED) {
    if (!serverRunning) {
      mdnsUp = MDNS.begin("ornament");
      Serial.println(mdnsUp ? "mDNS up: ornament.local" : "mDNS failed");
      startServer();
    }
    String s = "http://" + WiFi.localIP().toString();
    if (mdnsUp) s += "\nornament.local";
    if (s != statusText) { statusText = s; changed = true; }
    server.handleClient();
  } else if (wifiStarted && WiFi.status() == WL_CONNECT_FAILED) {
    statusText = "Connect failed";
    changed = true;
    wifiStarted = false;
  }
  return changed;
}

const String &transferStatus() { return statusText; }

void transferShutdown() {
  if (serverRunning) { server.stop(); serverRunning = false; }
  if (mdnsUp) { MDNS.end(); mdnsUp = false; }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiStarted = false;
}
