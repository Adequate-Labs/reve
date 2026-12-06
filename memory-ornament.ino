#include <Arduino.h>
#include "Arduino_GFX_Library.h"
#include <SD_MMC.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <JPEGDEC.h>
#include "transfer.h"
#include <Preferences.h>
#include <SensorQMI8658.hpp>
#include <vector>
#include <math.h>
#include "FreeSansBold10pt7b.h"
#include "pin_config.h"

#define FRAME_CAP (512 * 1024)   // max JPEG frame size
#define PIXEL_CAP (466 * 466 * 2)

// Slot states
#define ST_EMPTY 0    // reader may fill
#define ST_JPEG  1    // decoder may decode
#define ST_PIXEL 2    // drawer may draw

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *gfx = new Arduino_CO5300(
  bus, LCD_RESET, 0, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
Arduino_Canvas *ui;                // RAM canvas for menus: avoids odd-x pixel pairing

static File video;
static uint8_t *jpegBuf[2];      // one JPEG frame per slot
static uint16_t *pixBuf[2];      // decoded RGB565 image per slot
static int imgW[2], imgH[2];     // decoded frame size per slot
static volatile size_t jlen[2];
static volatile int state[2];    // ST_EMPTY / ST_JPEG / ST_PIXEL
static JPEGDEC jpeg[2];

enum Screen { PLAYBACK, MENU, VIDEOS, SETTINGS, TRANSFER };
static volatile Screen screen = PLAYBACK;
static int selected = 0;
// Mocked settings values - UI only, no behavior wired up yet
static int selectedSetting = 0;
static int setBright = 8;      // 1..10
static int editValue = 5;
static int setPlayback = 0;    // 0 Slideshow, 1 Manual
static int setSleep = 1;       // index into SLEEP_OPTS (default 30 min)
static int setShakeWake = 1;   // 0 Off, 1 On
static int setShakeVideo = 0;  // 0 Random, 1 Next, 2 Off
static int setShakeSens = 5;   // 1..10
static bool editingSens = false;
static bool editingOpt = false;   // enum submenu open
static int optSel = 0;            // cursor inside enum submenu
static const int PREVIEW_SIZE = 80;
struct VideoEntry {
  String path;
  uint16_t *preview;
};
static std::vector<VideoEntry> videos;
static int selectedVideo = 0, playingVideo = 0, cur = 0;
static volatile int requestedVideo = -1;
static bool playbackReady = false, buttonsReady = false;
static const uint8_t PWR_ADDRESS = 0x20;
static const uint8_t PWR_MASK = 1 << 4;
static const uint32_t DEBOUNCE_MS = 30, HOLD_MS = 700;

struct Button {
  bool raw = false, down = false, handled = false;
  uint32_t changedAt = 0, pressedAt = 0;
};
static Button buttons[2];
static SensorQMI8658 motion;
static bool motionReady = false;

void applyBrightness(int value) {
  gfx->setBrightness(map(value, 1, 10, 0, 255));
}

void previewDialValue(int value) {
  editValue = constrain(value, 1, 10);
  if (selectedSetting == 0) applyBrightness(editValue);
}

void saveDialValue() {
  int &saved = selectedSetting == 0 ? setBright : setShakeSens;
  const char *key = selectedSetting == 0 ? "brightness" : "shakeSens";
  if (editValue == saved) return;
  Preferences settings;
  if (!settings.begin("settings", false)) {
    Serial.println("Could not open settings for saving");
    return;
  }
  if (settings.putInt(key, editValue)) saved = editValue;
  else Serial.println("Could not save dial setting");
  settings.end();
}

int readExpander(uint8_t reg) {
  Wire.beginTransmission(PWR_ADDRESS);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(PWR_ADDRESS, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

bool writeExpander(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(PWR_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

void setupButtons() {
  pinMode(0, INPUT_PULLUP);
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setTimeOut(20);
  int config = readExpander(3);
  int polarity = readExpander(2);
  buttonsReady = config >= 0 && polarity >= 0
    && writeExpander(3, config | PWR_MASK)
    && writeExpander(2, polarity & ~PWR_MASK);
  if (!buttonsReady) Serial.println("Button setup failed - check I2C expander");
}

// Draw text centered horizontally, with y as the vertical center.
void menuText(const char *text, int cy, int size, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  ui->setFont(&FreeSansBold10pt7b);
  ui->setTextSize(size);
  ui->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  ui->setTextColor(color);
  ui->setCursor((LCD_WIDTH - w) / 2 - x1, cy - y1 - h / 2);
  ui->print(text);
}

// Left/right-aligned variants of menuText: x is the edge the text hugs.
void leftText(const char *text, int x, int cy, int size, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  ui->setFont(&FreeSansBold10pt7b);
  ui->setTextSize(size);
  ui->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  ui->setTextColor(color);
  ui->setCursor(x - x1, cy - y1 - h / 2);
  ui->print(text);
}

void rightText(const char *text, int rx, int cy, int size, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  ui->setFont(&FreeSansBold10pt7b);
  ui->setTextSize(size);
  ui->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  ui->setTextColor(color);
  ui->setCursor(rx - x1 - w, cy - y1 - h / 2);
  ui->print(text);
}

// soft, light palette
#define COL_BG     0xE75C  // off-white
#define COL_CARD   0xFFFF  // white
#define COL_ACCENT 0xAEB5  // pastel teal
#define COL_TEXT   0x31A6  // dark gray
#define COL_MUTED  0x8C51  // light gray

bool hasHoldAction(int i) {
  return screen != PLAYBACK && (i == 1 || screen == MENU || screen == SETTINGS ||
    (screen == VIDEOS && !videos.empty() && playbackReady && requestedVideo < 0));
}

int holdProgress(int i, uint32_t now) {
  const Button &b = buttons[i];
  uint32_t elapsed = now - b.pressedAt;
  if (!hasHoldAction(i) || !b.down || b.handled || elapsed <= 200) return 0;
  return min(25UL, (elapsed - 200) * 25 / (HOLD_MS - 200));
}

void drawMenuControls() {
  ui->fillRect(390, 80, 63, 310, COL_BG);
  uint32_t now = millis();
  for (int i = 0; i < 2; i++) {
    if (!hasHoldAction(i)) continue;
    int progress = holdProgress(i, now);
    for (int step = 0; step <= 50; step++) {
      float angle = (i == 0 ? -41.0f : 16.0f) + step * 0.5f;
      float radians = angle * DEG_TO_RAD;
      uint16_t color = step < progress * 2 ? 0x4C8E : 0xCEB9;
      ui->fillCircle(lroundf(233 + 216 * cosf(radians)),
                     lroundf(233 + 216 * sinf(radians)), 2, color);
    }
    int y = i == 0 ? 135 : 331;
    for (int stroke = -1; stroke <= 1; stroke++) {
      if (i == 1) {
        ui->drawLine(404, y - 6 + stroke, 398, y + stroke, 0x32E9);
        ui->drawLine(398, y + stroke, 404, y + 6 + stroke, 0x32E9);
        ui->drawLine(398, y + stroke, 409, y + stroke, 0x32E9);
      } else if (screen == VIDEOS) {
        ui->drawLine(398 + stroke, y - 6, 407 + stroke, y, 0x32E9);
        ui->drawLine(407 + stroke, y, 398 + stroke, y + 6, 0x32E9);
        ui->drawLine(398 + stroke, y - 6, 398 + stroke, y + 6, 0x32E9);
      } else {
        ui->drawLine(395, y + stroke, 400, y + 5 + stroke, 0x32E9);
        ui->drawLine(400, y + 5 + stroke, 408, y - 5 + stroke, 0x32E9);
      }
    }
  }
}

void drawVideos() {
  ui->fillScreen(COL_BG);
  menuText("Videos", 55, 2, COL_MUTED);
  if (videos.empty()) menuText("No videos found", 233, 1, COL_MUTED);
  for (int offset = -1; offset <= 1; offset++) {
    int index = selectedVideo + offset;
    if (index < 0 || index >= (int)videos.size()) continue;
    int y = 85 + (offset + 1) * 100;
    uint16_t card = offset == 0 ? COL_ACCENT : COL_CARD;
    ui->fillRoundRect(78, y, 310, 92, 20, card);
    uint16_t *pixels = videos[index].preview;
    ui->fillRoundRect(88, y + 6, 80, 80, 12, COL_BG);
    if (pixels) {
      for (int py = 0; py < 80; py++) {
        for (int px = 0; px < 80; px++) {
          int dx = px < 12 ? 12 - px : px > 67 ? px - 67 : 0;
          int dy = py < 12 ? 12 - py : py > 67 ? py - 67 : 0;
          if (dx * dx + dy * dy <= 144) ui->drawPixel(88 + px, y + 6 + py, pixels[py * 80 + px]);
        }
      }
    }
    String name = videos[index].path;
    name = name.substring(name.lastIndexOf('/') + 1);
    name = name.substring(0, name.length() - 4);
    int16_t x1, y1;
    uint16_t w, h;
    ui->setFont(&FreeSansBold10pt7b);
    ui->setTextSize(1);
    ui->getTextBounds(name, 0, 0, &x1, &y1, &w, &h);
    while (w > 192 && name.length() > 1) {
      name.remove(name.length() - 1);
      ui->getTextBounds(name + "...", 0, 0, &x1, &y1, &w, &h);
    }
    String fullName = videos[index].path.substring(videos[index].path.lastIndexOf('/') + 1);
    if (name.length() < fullName.length() - 4) name += "...";
    ui->setTextColor(COL_TEXT);
    ui->setCursor(180, y + 46 - y1 - h / 2);
    ui->print(name);
  }
  drawMenuControls();
  ui->flush();
}

const char *SLEEP_OPTS[] = {"5 min", "30 min", "1 hour", "1 day", "Never"};
const char *SHAKE_OPTS[] = {"Random", "Next", "Off"};
const char *PLAY_OPTS[] = {"Slideshow", "Manual"};
const char *WAKE_OPTS[] = {"Off", "On"};
const char **OPT_LISTS[] = {NULL, PLAY_OPTS, SLEEP_OPTS, WAKE_OPTS, SHAKE_OPTS, NULL};
const int OPT_COUNTS[] = {0, 2, 5, 2, 3, 0};

int settingValue(int i) {
  switch (i) {
    case 1: return setPlayback;
    case 2: return setSleep;
    case 3: return setShakeWake;
    default: return setShakeVideo;
  }
}
void setSettingValue(int i, int v) {
  switch (i) {
    case 1: setPlayback = v; break;
    case 2: setSleep = v; break;
    case 3: setShakeWake = v; break;
    default: setShakeVideo = v;
  }
}

// Vertical option list opened by holding top on an enum row.
void drawOptionMenu(const char *label, const char *opts[], int n, int sel) {
  ui->fillScreen(COL_BG);
  menuText(label, 80, 2, COL_MUTED);
  int step = n > 4 ? 56 : 64, h = n > 4 ? 48 : 56;
  int y0 = max(140, 233 - (n * step - 8) / 2);
  for (int i = 0; i < n; i++) {
    int y = y0 + i * step;
    ui->fillRoundRect(113, y, 240, h, h / 2, sel == i ? COL_ACCENT : COL_CARD);
    menuText(opts[i], y + h / 2, 1, COL_TEXT);
  }
  drawMenuControls();
  ui->flush();
}
const int NUM_SETTINGS = 6;
const int SETTINGS_VIS = 5;   // rows on screen; the list scrolls past that

// Radial dial submenu for slider settings, drawn in the same filled-dot style
// as the hold bars. Hold top on a slider row opens it; on-device the value
// would follow device rotation (mockup: taps nudge it).
void drawValueDial(const char *label, int val) {
  ui->fillScreen(COL_BG);
  const int CX = 233, CY = 233, R = 150;
  float lit = 135 + 270.0f * (val - 1) / 9;
  for (float a = 135; a <= 405; a += 0.6f) {
    float rad = a * DEG_TO_RAD;
    ui->fillCircle(lroundf(CX + R * cosf(rad)), lroundf(CY + R * sinf(rad)), 3,
                   a <= lit ? 0x4C8E : 0xCEB9);
  }
  for (int i = 0; i < 10; i++) {           // tick marks inside the track
    float rad = (135 + i * 30) * DEG_TO_RAD;
    for (int t = 0; t <= 8; t++)
      ui->drawPixel(lroundf(CX + (R - 16 - t) * cosf(rad)),
                    lroundf(CY + (R - 16 - t) * sinf(rad)),
                    i < val ? 0x4C8E : 0xCEB9);
  }
  String num(val);
  menuText(num.c_str(), 216, 2, COL_TEXT);
  menuText(label, 272, 1, COL_MUTED);
  menuText("Rotate device", 336, 1, COL_MUTED);
  drawMenuControls();
  ui->flush();
}

void drawSettings() {
  const char *labels[] = {"Brightness", "Playback", "Auto sleep", "Shake to wake", "Shake to play", "Shake sensitivity"};
  const char *values[] = {"", setPlayback ? "Manual" : "Slideshow", SLEEP_OPTS[setSleep],
                          setShakeWake ? "On" : "Off", SHAKE_OPTS[setShakeVideo], ""};
  const int sliderVal[] = {setBright, 0, 0, 0, 0, setShakeSens};
  const bool isSlider[] = {true, false, false, false, false, true};
  if (editingSens) { drawValueDial(labels[selectedSetting], editValue); return; }
  if (editingOpt) { drawOptionMenu(labels[selectedSetting], OPT_LISTS[selectedSetting], OPT_COUNTS[selectedSetting], optSel); return; }
  int off = constrain(selectedSetting - 2, 0, NUM_SETTINGS - SETTINGS_VIS);
  ui->fillScreen(COL_BG);
  menuText("Settings", 45, 2, COL_MUTED);
  for (int i = off; i < min(off + SETTINGS_VIS, NUM_SETTINGS); i++) {
    int y = 90 + (i - off) * 62;
    ui->fillRoundRect(83, y, 300, 56, 20, selectedSetting == i ? COL_ACCENT : COL_CARD);
    leftText(labels[i], 97, y + 28, 1, COL_TEXT);
    if (isSlider[i]) {
      String num(sliderVal[i]);
      rightText(num.c_str(), 368, y + 28, 1, COL_MUTED);
    } else {
      rightText(values[i], 368, y + 28, 1, COL_MUTED);
    }
  }
  // little chevrons in the left margin hint at more rows above/below
  for (int s = -1; s <= 1; s++) {
    if (off > 0) {   // up chevron
      ui->drawLine(62 + s, 224, 68 + s, 218, COL_MUTED);
      ui->drawLine(68 + s, 218, 74 + s, 224, COL_MUTED);
    }
    if (off < NUM_SETTINGS - SETTINGS_VIS) {   // down chevron
      ui->drawLine(62 + s, 252, 68 + s, 258, COL_MUTED);
      ui->drawLine(68 + s, 258, 74 + s, 252, COL_MUTED);
    }
  }
  drawMenuControls();
  ui->flush();
}

void setupMotion() {
  if (motion.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    motionReady = motion.configAccelerometer(SensorQMI8658::ACC_RANGE_2G,
      SensorQMI8658::ACC_ODR_125Hz, SensorQMI8658::LPF_MODE_0) == 0
      && motion.enableAccelerometer();
  }
  if (!motionReady) Serial.println("Motion setup failed - dial adjustment unavailable");
}

void pollDialMotion() {
  static bool anchored = false;
  static float filteredX = 0, filteredY = 0, lastAngle = 0, position = 0;
  static uint32_t lastPoll = 0;
  if (!motionReady || screen != SETTINGS || !editingSens
      || buttons[0].raw || buttons[1].raw) {
    anchored = false;
    return;
  }
  uint32_t now = millis();
  if (now - lastPoll < 40) return;
  lastPoll = now;
  float x, y, z;
  if (!motion.getDataReady() || !motion.getAccelerometer(x, y, z)) return;
  float magnitude = x * x + y * y + z * z;
  if (magnitude < 0.49f || magnitude > 1.69f || x * x + y * y < 0.1225f) {
    anchored = false;
    return;
  }
  filteredX = anchored ? filteredX + 0.25f * (x - filteredX) : x;
  filteredY = anchored ? filteredY + 0.25f * (y - filteredY) : y;
  float angle = atan2f(filteredY, filteredX) * RAD_TO_DEG;
  if (!anchored) {
    lastAngle = angle;
    position = editValue;
    anchored = true;
    return;
  }
  float delta = angle - lastAngle;
  if (delta > 180) delta -= 360;
  if (delta < -180) delta += 360;
  lastAngle = angle;
  position -= delta / 20.0f;
  float value = constrain(position, 1.0f, 10.0f);
  if (fabsf(value - editValue) < 0.65f) return;
  previewDialValue(lroundf(value));
  drawSettings();
}

void drawMenu() {
  if (screen == VIDEOS) { drawVideos(); return; }
  if (screen == SETTINGS) { drawSettings(); return; }
  ui->fillScreen(COL_BG);
  if (screen == TRANSFER) {
    menuText("Wi-Fi Upload", 110, 2, COL_MUTED);
    int line = 200;
    for (String part = transferStatus(); part.length();) {
      int nl = part.indexOf('\n');
      String s = nl < 0 ? part : part.substring(0, nl);
      menuText(s.c_str(), line, 1, COL_TEXT);
      line += 34;
      part = nl < 0 ? "" : part.substring(nl + 1);
    }
    drawMenuControls();
    ui->flush();
    return;
  }
  menuText("Menu", 112, 1, COL_MUTED);
  const char *items[] = {"Videos", "Settings", "Wi-Fi Upload"};
  for (int i = 0; i < 3; i++) {
    int y = 151 + i * 73;
    bool sel = selected == i;
    ui->fillRoundRect(99, y, 268, 59, 29, sel ? COL_ACCENT : COL_CARD);
    menuText(items[i], y + 30, 1, COL_TEXT);
  }
  drawMenuControls();
  ui->flush();
}

void buttonAction(int i, bool held) {
  if (screen == PLAYBACK) return;
  if (held && i == 1 && !editingSens && !editingOpt) {
    screen = screen == MENU ? PLAYBACK : MENU;
    if (screen == PLAYBACK) gfx->fillScreen(RGB565_BLACK);
  } else if (screen == MENU) {
    if (held) {
      if (selected == 2) { screen = TRANSFER; transferInit(); }
      else {
        screen = selected == 0 ? VIDEOS : SETTINGS;
        selectedVideo = playingVideo;
        selectedSetting = 0;
        editingSens = editingOpt = false;
      }
    } else selected = (selected + (i == 0 ? -1 : 1) + 3) % 3;
  } else if (screen == SETTINGS) {
    if (editingSens) {
      if (held) {
        if (i == 0) saveDialValue();
        if (selectedSetting == 0) applyBrightness(setBright);
        editingSens = false;
      }
    } else if (editingOpt) {
      int n = OPT_COUNTS[selectedSetting];
      if (held) { if (i == 0) setSettingValue(selectedSetting, optSel); editingOpt = false; }
      else optSel = (optSel + (i == 0 ? -1 : 1) + n) % n;
    } else if (held) {
      if (selectedSetting == 0 || selectedSetting == 5) {
        editingSens = true;
        previewDialValue(5);
      } else { editingOpt = true; optSel = settingValue(selectedSetting); }
    } else selectedSetting = (selectedSetting + (i == 0 ? -1 : 1) + NUM_SETTINGS) % NUM_SETTINGS;
  } else if (screen == VIDEOS && !videos.empty()) {
    if (held) {
      if (!playbackReady || requestedVideo >= 0) return;
      cur = 0;
      requestedVideo = selectedVideo;
      screen = PLAYBACK;
      gfx->fillScreen(RGB565_BLACK);
    } else selectedVideo = (selectedVideo + (i == 0 ? -1 : 1) + videos.size()) % videos.size();
  } else return;
  if (screen != PLAYBACK) drawMenu();
}

void pollButtons() {
  static uint32_t lastPoll = 0;
  uint32_t now = millis();
  if (!buttonsReady || now - lastPoll < 10) return;
  lastPoll = now;
  int input = readExpander(0);
  if (input < 0) return;
  bool pressed[] = {bool(input & PWR_MASK), digitalRead(0) == LOW};
  for (int i = 0; i < 2; i++) {
    Button &b = buttons[i];
    if (pressed[i] != b.raw) {
      b.raw = pressed[i];
      b.changedAt = now;
    }
    if (now - b.changedAt < DEBOUNCE_MS) continue;
    if (b.down != b.raw) {
      b.down = b.raw;
      if (b.down) {
        b.pressedAt = now;
        b.handled = false;
        if (i == 0 && screen == PLAYBACK) {
          screen = MENU;
          selected = 0;
          b.handled = true;
          drawMenu();
        }
      } else if (!b.handled) buttonAction(i, now - b.pressedAt >= HOLD_MS);
    }
    if (b.down && !b.handled && now - b.pressedAt >= HOLD_MS) {
      b.handled = true;
      buttonAction(i, true);
    }
  }
  static uint32_t lastFeedback = 0;
  static int previousProgress[2] = {0, 0};
  if (screen != PLAYBACK && now - lastFeedback >= 20) {
    int top = holdProgress(0, now), bottom = holdProgress(1, now);
    if (top != previousProgress[0] || bottom != previousProgress[1]) {
      drawMenuControls();
      ui->flush();
    }
    previousProgress[0] = top;
    previousProgress[1] = bottom;
    lastFeedback = now;
  }
}

// --- chunked SD reader: fetch 16 KB at a time ---
static uint8_t rdbuf[16 * 1024];
static size_t rdLen = 0, rdPos = 0;

int nextByte() {
  if (rdPos >= rdLen) {
    rdLen = video.read(rdbuf, sizeof(rdbuf));
    rdPos = 0;
    if (rdLen == 0) return -1;
  }
  return rdbuf[rdPos++];
}

// --- grab the next JPEG (FF D8 .. FF D9) into dst; wraps at EOF ---
size_t nextFrame(uint8_t *dst) {
  int b, prev = 0;
  size_t n = 0;
  bool inJpg = false, wrapped = false;
  for (;;) {
    b = nextByte();
    if (b < 0) {
      if (wrapped) return 0;              // empty file: give up
      wrapped = true;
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
int putBlock(JPEGDRAW *p, int i) {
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
int drawBlock0(JPEGDRAW *p) { return putBlock(p, 0); }
int drawBlock1(JPEGDRAW *p) { return putBlock(p, 1); }

// Decode slot i's JPEG into its pixel buffer.
void decodeSlot(int i) {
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
void workerTask(void *arg) {
  int idx = 0;
  for (;;) {
    if (screen == TRANSFER) {   // SD bus belongs to uploads while transferring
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
      jlen[idx] = nextFrame(jpegBuf[idx]);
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
void makePreview(VideoEntry &entry) {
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

void setup() {
  Serial.begin(115200);
  uint32_t bootWait = millis() + 2000;
  while (millis() < bootWait) {   // catch Improv probes sent right after flashing
    improvPoll();
    delay(5);
  }
  transferSetup({videoJson, videoUploaded, videoRemoved});
  Preferences settings;
  if (settings.begin("settings", true)) {
    setBright = constrain(settings.getInt("brightness", 8), 1, 10);
    setShakeSens = constrain(settings.getInt("shakeSens", 5), 1, 10);
    settings.end();
  }
  gfx->begin();
  applyBrightness(setBright);
  gfx->fillScreen(RGB565_BLACK);
  ui = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, gfx);
  if (!ui->begin(GFX_SKIP_OUTPUT_BEGIN)) Serial.println("Canvas alloc failed");
  setupButtons();
  setupMotion();

  improvPoll();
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
    improvPoll();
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

void loop() {
  // slot to show next (alternates)
  pollButtons();
  pollDialMotion();
  improvPoll();
  if (screen == TRANSFER) {
    if (transferPoll()) drawMenu();
    delay(1);
    return;
  }
  if (screen != PLAYBACK || !playbackReady || requestedVideo >= 0) {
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
