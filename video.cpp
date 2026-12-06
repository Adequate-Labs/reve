#include "video.h"
#include "Arduino_GFX_Library.h"
#include <SD_MMC.h>
#include <esp_heap_caps.h>
#include <JPEGDEC.h>
#include "pin_config.h"

#define FRAME_CAP (512 * 1024)   // max JPEG frame size
#define PIXEL_CAP (466 * 466 * 2)

// Slot states
#define ST_EMPTY 0    // reader may fill
#define ST_JPEG  1    // decoder may decode
#define ST_PIXEL 2    // drawer may draw

static Arduino_GFX *gfx;
static bool (*isTransferring)();
static File video;
static uint8_t *jpegBuf[2];      // one JPEG frame per slot
static uint16_t *pixBuf[2];      // decoded RGB565 image per slot
static int imgW[2], imgH[2];     // decoded frame size per slot
static volatile size_t jlen[2];
static volatile int state[2];    // ST_EMPTY / ST_JPEG / ST_PIXEL
static JPEGDEC jpeg[2];
static const int PREVIEW_SIZE = 80;
static std::vector<VideoEntry> videos;
static int playingVideo = 0, cur = 0;
static volatile int requestedVideo = -1;
static volatile bool slideshow = true;   // advance to next video at EOF
static bool playbackReady = false;

// --- chunked SD reader: fetch 16 KB at a time ---
static uint8_t rdbuf[16 * 1024];
static size_t rdLen = 0, rdPos = 0;

static int nextByte() {
  if (rdPos >= rdLen) {
    rdLen = video.read(rdbuf, sizeof(rdbuf));
    rdPos = 0;
    if (rdLen == 0) return -1;
  }
  return rdbuf[rdPos++];
}

// --- grab the next JPEG (FF D8 .. FF D9) into dst; wraps at EOF ---
// *hitEof is set true when the read wrapped past end-of-file (may be NULL).
static size_t nextFrame(uint8_t *dst, bool *hitEof = nullptr) {
  int b, prev = 0;
  size_t n = 0;
  bool inJpg = false, wrapped = false;
  for (;;) {
    b = nextByte();
    if (b < 0) {
      if (wrapped) return 0;              // empty file: give up
      wrapped = true;
      if (hitEof) *hitEof = true;
      video.seek(0);                      // loop: keep scanning from the top
      rdLen = rdPos = 0;
      continue;
    }
    if (!inJpg) {
      if (prev == 0xFF && b == 0xD8) { inJpg = true; dst[0] = 0xFF; dst[1] = 0xD8; n = 2; }
    } else if (n < FRAME_CAP) {
      dst[n++] = b;
      if (prev == 0xFF && b == 0xD9) return n;
    }
    prev = b;
  }
}

// Copy one decoded block into slot i's pixel buffer (clipped to image bounds).
static int putBlock(JPEGDRAW *p, int i) {
  int w = p->iWidth;
  if (p->x + w > imgW[i]) w = imgW[i] - p->x;
  if (w <= 0) return 1;
  for (int y = 0; y < p->iHeight && p->y + y < imgH[i]; y++) {
    memcpy(pixBuf[i] + (p->y + y) * imgW[i] + p->x,
           p->pPixels + y * p->iWidth,
           w * 2);
  }
  return 1;
}
static int drawBlock0(JPEGDRAW *p) { return putBlock(p, 0); }
static int drawBlock1(JPEGDRAW *p) { return putBlock(p, 1); }

// Decode slot i's JPEG into its pixel buffer.
static void decodeSlot(int i) {
  if (!jpeg[i].openRAM(jpegBuf[i], jlen[i], i ? drawBlock1 : drawBlock0)) {
    state[i] = ST_EMPTY;         // corrupt frame: drop it
    return;
  }
  jpeg[i].setPixelType(RGB565_LITTLE_ENDIAN);
  imgW[i] = jpeg[i].getWidth();
  imgH[i] = jpeg[i].getHeight();
  bool valid = imgW[i] > 0 && imgH[i] > 0 && imgW[i] <= LCD_WIDTH && imgH[i] <= LCD_HEIGHT;
  bool decoded = valid && jpeg[i].decode(0, 0, 0);
  jpeg[i].close();
  state[i] = decoded ? ST_PIXEL : ST_EMPTY;
}

// --- core 0: fill free slots from SD, then decode slot 0 ---
static void workerTask(void *arg) {
  int idx = 0;
  for (;;) {
    if (isTransferring()) {   // SD bus belongs to uploads while transferring
      vTaskDelay(20);
      continue;
    }
    if (requestedVideo >= 0) {
      File next = SD_MMC.open(videos[requestedVideo].path);
      if (next) {
        video.close();
        video = next;
        playingVideo = requestedVideo;
      } else Serial.println("Could not open selected video");
      video.seek(0);
      rdLen = rdPos = 0;
      state[0] = state[1] = ST_EMPTY;
      idx = 0;
      requestedVideo = -1;
    }
    if (state[idx] == ST_EMPTY) {
      bool hitEof = false;
      jlen[idx] = nextFrame(jpegBuf[idx], &hitEof);
      if (hitEof && slideshow && videos.size() > 1) {
        // Slideshow: drop the wrapped frame and move to the next video.
        playingVideo = (playingVideo + 1) % videos.size();
        File next = SD_MMC.open(videos[playingVideo].path);
        if (next) {
          video.close();
          video = next;
          Serial.println("Playing: " + String(video.name()));
        } else Serial.println("Could not open next video");
        video.seek(0);
        rdLen = rdPos = 0;
        continue;   // leave slot empty; refill from the new file
      }
      state[idx] = ST_JPEG;
      idx ^= 1;
    }
    if (state[0] == ST_JPEG) decodeSlot(0);   // this core owns slot 0
    vTaskDelay(1);
  }
}

String videoJson() {
  String j = "[";
  for (size_t i = 0; i < videos.size(); i++) {
    String n = videos[i].path;
    j += (i ? ",\"" : "\"") + n.substring(n.lastIndexOf('/') + 1) + "\"";
  }
  return j + "]";
}

// Decode the first frame of an AVI into an 80x80 preview. Safe to call only
// while the worker is not reading the SD card (setup, or TRANSFER screen).
static void makePreview(VideoEntry &entry) {
  File f = SD_MMC.open(entry.path);
  if (!f) return;
  video = f;
  rdLen = rdPos = 0;
  jlen[0] = nextFrame(jpegBuf[0]);
  if (!jlen[0]) return;
  decodeSlot(0);
  if (state[0] != ST_PIXEL) return;
  entry.preview = (uint16_t *)heap_caps_malloc(PREVIEW_SIZE * PREVIEW_SIZE * 2, MALLOC_CAP_SPIRAM);
  if (!entry.preview) return;
  int side = min(imgW[0], imgH[0]);
  for (int y = 0; y < PREVIEW_SIZE; y++) {
    for (int x = 0; x < PREVIEW_SIZE; x++) {
      int sx = (imgW[0] - side) / 2 + x * side / PREVIEW_SIZE;
      int sy = (imgH[0] - side) / 2 + y * side / PREVIEW_SIZE;
      entry.preview[y * PREVIEW_SIZE + x] = pixBuf[0][sy * imgW[0] + sx];
    }
  }
}

void videoUploaded(const String &path) {
  for (auto &v : videos) if (v.path == path) return;
  videos.push_back({path, nullptr});
  makePreview(videos.back());
  video.close();
}

void videoRemoved(const String &path) {
  for (auto it = videos.begin(); it != videos.end(); ++it)
    if (it->path == path) { videos.erase(it); break; }
}

void videoSetup(Arduino_GFX &display, void (*pollStartup)(), bool (*transferActive)()) {
  gfx = &display;
  isTransferring = transferActive;
  pollStartup();
  SD_MMC.setPins(SDMMC_CLK, SDMMC_CMD, SDMMC_DATA);
  if (!SD_MMC.begin("/sdcard", true)) {
    Serial.println("SD mount failed");
    return;
  }

  const char *dirs[] = {"/", "/video"};
  for (const char *d : dirs) {
    File root = SD_MMC.open(d);
    while (root) {
      File f = root.openNextFile();
      if (!f) break;
      String name = f.name();
      name.toLowerCase();
      if (!f.isDirectory() && name.endsWith(".avi")) videos.push_back({String(f.path()), nullptr});
    }
  }
  if (videos.empty()) {
    Serial.println("No .avi found");
    return;
  }

  for (int i = 0; i < 2; i++) {
    jpegBuf[i] = (uint8_t *)heap_caps_malloc(FRAME_CAP, MALLOC_CAP_SPIRAM);
    pixBuf[i] = (uint16_t *)heap_caps_malloc(PIXEL_CAP, MALLOC_CAP_SPIRAM);
    state[i] = ST_EMPTY;
  }
  if (!jpegBuf[0] || !jpegBuf[1] || !pixBuf[0] || !pixBuf[1]) {
    Serial.println("Alloc failed - enable Tools > PSRAM > OPI PSRAM");
    return;
  }

  for (auto &entry : videos) {
    pollStartup();
    makePreview(entry);
    video.close();
  }
  video = SD_MMC.open(videos[0].path);
  if (!video) { Serial.println("Could not open video"); return; }
  rdLen = rdPos = 0;
  state[0] = state[1] = ST_EMPTY;
  Serial.println("Playing: " + String(video.name()));
  playbackReady = xTaskCreatePinnedToCore(workerTask, "worker", 4096, NULL, 1, NULL, 0) == pdPASS;
  if (!playbackReady) Serial.println("Video worker failed to start");
}

void videoPoll(bool active) {
  // slot to show next (alternates)
  if (!active || !playbackReady || requestedVideo >= 0) {
    delay(1);
    return;
  }
  uint32_t t0 = millis();

  if (state[cur] == ST_EMPTY) { delay(1); return; } // wait for reader
  if (state[cur] == ST_JPEG) {
    if (cur == 1) decodeSlot(1);                // this core owns slot 1
    else { delay(1); return; } // slot 0 belongs to core 0
  }
  if (state[cur] != ST_PIXEL) return;
  uint32_t t1 = millis();

  int x = (LCD_WIDTH - imgW[cur]) / 2;
  int y = (LCD_HEIGHT - imgH[cur]) / 2;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  gfx->draw16bitRGBBitmap(x, y, pixBuf[cur], imgW[cur], imgH[cur]);
  uint32_t t2 = millis();

  state[cur] = ST_EMPTY;   // consumed; reader may refill
  cur ^= 1;

  if (Serial) Serial.printf("wait+dec %lu  draw %lu\n", t1 - t0, t2 - t1);
}

const std::vector<VideoEntry> &videoEntries() { return videos; }
int videoCurrent() { return playingVideo; }
bool videoCanSelect() { return playbackReady && requestedVideo < 0; }

bool videoSelect(int index) {
  if (!videoCanSelect() || index < 0 || index >= (int)videos.size()) return false;
  cur = 0;
  requestedVideo = index;
  return true;
}

void videoSlideshow(bool on) { slideshow = on; }
