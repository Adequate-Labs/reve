#include <Arduino.h>
#include "Arduino_GFX_Library.h"
#include "video.h"
#include <Wire.h>
#include "transfer.h"
#include <Preferences.h>
#include "motion.h"
#include "power.h"
#include <esp_sleep.h>
#include <math.h>
#include "FreeSansBold10pt7b.h"
#include "boot.h"
#include "pin_config.h"

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *gfx = new Arduino_CO5300(
  bus, LCD_RESET, 0, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
Arduino_Canvas *ui;                // RAM canvas for menus: avoids odd-x pixel pairing

enum Screen { PLAYBACK, MENU, VIDEOS, SETTINGS, TRANSFER };
static volatile Screen screen = PLAYBACK;
static int selected = 0;
// Mocked settings values - UI only, no behavior wired up yet
static int selectedSetting = 0;
static int setBright = 8;      // 1..10
static int editValue = 5;
static int setPlayback = 0;    // 0 Slideshow, 1 Manual
static int setSleep = 5;       // index into SLEEP_OPTS (default 30 min)
static int setShakeVideo = 0;  // 0 Random, 1 Next, 2 Off
static int setShakeSens = 5;   // 1..10
static bool editingSens = false;
static bool editingOpt = false;   // enum submenu open
static int optSel = 0;            // cursor inside enum submenu
static int selectedVideo = 0;
static bool videoMenu = false;    // Play/Delete submenu open on the Videos screen
static int videoActSel = 0;       // cursor inside the submenu
static bool buttonsReady = false;
static const uint8_t PWR_ADDRESS = 0x20;
static const uint8_t PWR_MASK = 1 << 4;
static const uint32_t DEBOUNCE_MS = 30, HOLD_MS = 400, PWR_OFF_MS = 5000;
static const int SHUTDOWN_STEPS = 49;   // indicator levels over the hold window
static uint32_t lastActivityMs = 0;
// ms per SLEEP_OPTS entry; 0 = never sleep
static const uint32_t SLEEP_MS[] = {30UL*1000, 60UL*1000, 2UL*60*1000, 5UL*60*1000, 15UL*60*1000, 30UL*60*1000, 60UL*60*1000, 24UL*60*60*1000, 0};

struct Button {
  bool raw = false, down = false, handled = false;
  uint32_t changedAt = 0, pressedAt = 0;
};
static Button buttons[2];

void applyBrightness(int value) {
  gfx->setBrightness(map(value, 1, 10, 0, 255));
}

void previewDialValue(int value) {
  editValue = constrain(value, 1, 10);
  if (selectedSetting == 0) applyBrightness(editValue);
}

void saveDialValue() {
  bool isBright = selectedSetting == 0;
  if (editValue == (isBright ? setBright : setShakeSens)) return;
  Preferences settings;
  if (!settings.begin("settings", false)) {
    Serial.println("Could not open settings for saving");
    return;
  }
  if (isBright) {
    if (settings.putInt("brightness", editValue)) setBright = editValue;
    else Serial.println("Could not save dial setting");
  } else {
    if (settings.putInt("shakeSens", editValue)) {
      setShakeSens = editValue;
      motionSetSensitivity(setShakeSens);
    } else Serial.println("Could not save dial setting");
  }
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
  // Bottom's hold is "back", which applies on every menu screen.
  if (i == 1) return screen != PLAYBACK;
  return screen == MENU || screen == SETTINGS ||
    (screen == VIDEOS && !videoEntries().empty() && videoCanSelect());
}

int holdProgress(int i, uint32_t now) {
  const Button &b = buttons[i];
  uint32_t elapsed = now - b.pressedAt;
  if (!hasHoldAction(i) || !b.down || b.handled || elapsed <= 200) return 0;
  return min(25UL, (elapsed - 200) * 25 / (HOLD_MS - 200));
}

// While PWR stays held past the select threshold the hardware cuts power at
// ~PWR_OFF_MS regardless of what the UI wants. A dim overlay with a red
// countdown ring warns that the hold is heading there; release restores the
// screen. Level = indicator progress (0 = none).
int shutdownLevel(uint32_t now) {
  const Button &b = buttons[0];
  uint32_t elapsed = now - b.pressedAt;
  if (!b.down || elapsed <= HOLD_MS) return 0;
  return min((uint32_t)SHUTDOWN_STEPS,
             (elapsed - HOLD_MS) * SHUTDOWN_STEPS / (PWR_OFF_MS - HOLD_MS));
}

// Copy of the menu pixels, taken when the indicator starts so the dim
// overlay can darken them without repainting the screen every step.
static uint16_t *menuSnapshot = nullptr;

// Dim the whole screen to ~45%, then draw the countdown ring: a full dim
// track filled red clockwise from 12 o'clock as the cutoff approaches.
void drawShutdown(int level) {
  uint16_t *fb = ui->getFramebuffer();
  if (!fb) return;
  if (menuSnapshot) {   // dim the snapshot to ~45%
    for (int i = 0; i < LCD_WIDTH * LCD_HEIGHT; i++) {
      uint16_t c = menuSnapshot[i];
      fb[i] = ((((c >> 11) & 31) * 115 / 255) << 11)
            | ((((c >> 5) & 63) * 115 / 255) << 5)
            | ((c & 31) * 115 / 255);
    }
  } else {              // playback: video isn't in the canvas, use flat dark
    for (int i = 0; i < LCD_WIDTH * LCD_HEIGHT; i++) fb[i] = 0x2104;
  }
  float fill = -90.0f + 360.0f * level / SHUTDOWN_STEPS;
  for (float a = -90; a < 270; a += 5.3f) {   // ~7 px dot spacing at r=76
    float rad = a * DEG_TO_RAD;
    ui->fillCircle(lroundf(233 + 76 * cosf(rad)),
                   lroundf(233 + 76 * sinf(rad)), 4,
                   a < fill ? 0xB2A8 : 0x630C);
  }
}

// Battery glyph + % centered near the bottom edge, drawn on every menu
// screen (drawMenuControls runs on all of them; playback never calls it).
// Hidden when the PMU didn't answer powerBatteryPercent (-1).
void drawBattery() {
  int battPct = powerBatteryPercent();
  if (battPct < 0) return;
  bool chg = powerCharging();
  String label = chg ? "Charging" : String(constrain(battPct, 0, 100)) + "%";
  int16_t x1, y1;
  uint16_t w, h;
  ui->setFont(&FreeSansBold10pt7b);
  ui->setTextSize(1);
  ui->getTextBounds(label, 0, 0, &x1, &y1, &w, &h);
  int x = 233 - (26 + 8 + w) / 2, y = 415;   // center icon + gap + label
  ui->fillRect(160, y - 9, 146, 20, COL_BG);  // clear band so a shorter label can't ghost
  ui->drawRoundRect(x, y - 6, 26, 13, 4, COL_MUTED);
  ui->fillRect(x + 27, y - 2, 3, 5, COL_MUTED);
  int fillW = 20 * constrain(battPct, 0, 100) / 100;
  if (fillW > 0)
    ui->fillRoundRect(x + 3, y - 3, fillW, 7, 2, battPct <= 20 ? COL_TEXT : 0x4C8E);
  if (chg) {                                  // thin lightning bolt, glyph style
    for (int s = 0; s <= 1; s++) {
      ui->drawLine(x + 15 + s, y - 4, x + 11 + s, y + 1, 0x32E9);
      ui->drawLine(x + 11 + s, y + 1, x + 14 + s, y + 1, 0x32E9);
      ui->drawLine(x + 14 + s, y + 1, x + 11 + s, y + 5, 0x32E9);
    }
  }
  leftText(label.c_str(), x + 34, y, 1, COL_MUTED);
}

void drawMenuControls() {
  drawBattery();
  ui->fillRect(390, 80, 63, 310, COL_BG);
  uint32_t now = millis();
  for (int i = 0; i < 2; i++) {
    // Each button draws its arc only where its hold has an action.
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
      } else {
        ui->drawLine(395, y + stroke, 400, y + 5 + stroke, 0x32E9);
        ui->drawLine(400, y + 5 + stroke, 408, y - 5 + stroke, 0x32E9);
      }
    }
  }
}

void drawOptionMenu(const char *label, const char *opts[], int n, int sel);

const char *VIDEO_ACTS[] = {"Play", "Delete"};

void drawVideos() {
  const auto &videos = videoEntries();
  if (videoMenu && !videos.empty()) {
    String name = videos[selectedVideo].path;
    name = name.substring(name.lastIndexOf('/') + 1);
    name = name.substring(0, name.lastIndexOf('.'));
    if (name.length() > 16) name = name.substring(0, 15) + "...";
    drawOptionMenu(name.c_str(), VIDEO_ACTS, 2, videoActSel);
    return;
  }
  ui->fillScreen(COL_BG);
  menuText("Memories", 55, 2, COL_MUTED);
  if (videos.empty()) menuText("No memories found", 233, 1, COL_MUTED);
  for (int offset = -1; offset <= 1; offset++) {
    int index = selectedVideo + offset;
    if (index < 0 || index >= (int)videos.size()) continue;
    int y = 85 + (offset + 1) * 100;
    uint16_t card = offset == 0 ? COL_ACCENT : COL_CARD;
    ui->fillRoundRect(78, y, 310, 92, 20, card);
    const uint16_t *pixels = videos[index].preview;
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
    name = name.substring(0, name.lastIndexOf('.'));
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
    if (name.length() < fullName.lastIndexOf('.')) name += "...";
    ui->setTextColor(COL_TEXT);
    ui->setCursor(180, y + 46 - y1 - h / 2);
    ui->print(name);
  }
  drawMenuControls();
  ui->flush();
}

const char *SLEEP_OPTS[] = {"30 sec", "1 min", "2 min", "5 min", "15 min", "30 min", "1 hour", "1 day", "Never"};
const char *SHAKE_OPTS[] = {"Random", "Next", "Off"};
const char *PLAY_OPTS[] = {"Slideshow", "Manual"};
const char **OPT_LISTS[] = {NULL, PLAY_OPTS, SLEEP_OPTS, SHAKE_OPTS, NULL};
const int OPT_COUNTS[] = {0, 2, 9, 3, 0};

int settingValue(int i) {
  switch (i) {
    case 1: return setPlayback;
    case 2: return setSleep;
    case 3: return setShakeVideo;
    default: return 0;
  }
}
void setSettingValue(int i, int v) {
  switch (i) {
    case 1: setPlayback = v; break;
    case 2: setSleep = v; break;
    case 3: setShakeVideo = v; break;
  }
}

// Same left-margin scroll chevrons drawSettings uses (up/down at x 62-74).
void drawScrollHints(bool moreAbove, bool moreBelow) {
  for (int s = -1; s <= 1; s++) {
    if (moreAbove) {   // up chevron
      ui->drawLine(62 + s, 224, 68 + s, 218, COL_MUTED);
      ui->drawLine(68 + s, 218, 74 + s, 224, COL_MUTED);
    }
    if (moreBelow) {   // down chevron
      ui->drawLine(62 + s, 252, 68 + s, 258, COL_MUTED);
      ui->drawLine(68 + s, 258, 74 + s, 252, COL_MUTED);
    }
  }
}

// Vertical option list opened by holding top on an enum row. At most
// OPT_VIS pills show; the list scrolls so the footer stays clear.
const int OPT_VIS = 4;
void drawOptionMenu(const char *label, const char *opts[], int n, int sel) {
  ui->fillScreen(COL_BG);
  menuText(label, 80, 2, COL_MUTED);
  int off = constrain(sel - 2, 0, max(0, n - OPT_VIS));
  int vis = min(OPT_VIS, n);
  int y0 = 233 - vis * 30 + 6;             // keep the visible group centered
  for (int i = off; i < off + vis; i++) {
    int y = y0 + (i - off) * 60;
    ui->fillRoundRect(113, y, 240, 48, 24, sel == i ? COL_ACCENT : COL_CARD);
    menuText(opts[i], y + 24, 1, COL_TEXT);
  }
  drawScrollHints(off > 0, off < n - OPT_VIS);
  drawMenuControls();
  ui->flush();
}
const int NUM_SETTINGS = 5;
const int SETTINGS_VIS = 4;   // rows on screen; the list scrolls past that

// Radial dial submenu for slider settings, drawn in the same filled-dot style
// as the hold bars. Hold top on a slider row opens it; taps nudge the value.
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
  drawMenuControls();
  ui->flush();
}

void drawSettings() {
  const char *labels[] = {"Brightness", "Playback", "Auto sleep", "Shake to play", "Shake Sensitivity"};
  const char *values[] = {"", setPlayback ? "Manual" : "Slideshow", SLEEP_OPTS[setSleep],
                          SHAKE_OPTS[setShakeVideo], ""};
  const int sliderVal[] = {setBright, 0, 0, 0, setShakeSens};
  const bool isSlider[] = {true, false, false, false, true};
  if (editingSens) { drawValueDial(labels[selectedSetting], editValue); return; }
  if (editingOpt) { drawOptionMenu(labels[selectedSetting], OPT_LISTS[selectedSetting], OPT_COUNTS[selectedSetting], optSel); return; }
  int off = constrain(selectedSetting - 2, 0, max(0, NUM_SETTINGS - SETTINGS_VIS));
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
  drawScrollHints(off > 0, off < NUM_SETTINGS - SETTINGS_VIS);
  drawMenuControls();
  ui->flush();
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
  const char *items[] = {"Memories", "Settings", "Wi-Fi Upload"};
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
  const auto &videos = videoEntries();
  // A bottom hold always means "back": cancel an open editor or leave
  // the current screen.
  if (i == 1 && held) {
    if (editingSens) {
      if (selectedSetting == 0) applyBrightness(setBright);
      editingSens = false;
    } else if (editingOpt) editingOpt = false;
    else if (videoMenu) videoMenu = false;
    else if (screen == MENU) { screen = PLAYBACK; gfx->fillScreen(RGB565_BLACK); return; }
    else if (screen == TRANSFER) { transferShutdown(); screen = MENU; videoResume(); }
    else screen = MENU;
    drawMenu();
    return;
  }
  // Taps move the selection: top up (-1), bottom down (+1); hold top selects.
  int dir = i == 0 ? -1 : 1;
  if (screen == MENU) {
    if (held) {
      if (selected == 2) {
        if (!videoPause()) return;
        screen = TRANSFER;
        transferInit();
      }
      else {
        screen = selected == 0 ? VIDEOS : SETTINGS;
        selectedVideo = videoCurrent();
        selectedSetting = 0;
        editingSens = editingOpt = videoMenu = false;
      }
    } else selected = constrain(selected + dir, 0, 2);
  } else if (screen == SETTINGS) {
    if (editingSens) {
      if (held) { saveDialValue(); editingSens = false; }
      else previewDialValue(editValue + dir);
    } else if (editingOpt) {
      int n = OPT_COUNTS[selectedSetting];
      if (held) {
        setSettingValue(selectedSetting, optSel);
        if (selectedSetting == 1) videoSlideshow(setPlayback == 0);
        const char *keys[] = {NULL, "playback", "sleep", "shakeVideo"};
        Preferences settings;
        if (settings.begin("settings", false)) {
          if (!settings.putInt(keys[selectedSetting], settingValue(selectedSetting)))
            Serial.println("Could not save setting");
          settings.end();
        }
        editingOpt = false;
      }
      else optSel = constrain(optSel + dir, 0, n - 1);
    } else if (held) {
      if (selectedSetting == 0 || selectedSetting == 4) {
        editingSens = true;
        previewDialValue(selectedSetting == 0 ? setBright : setShakeSens);
      } else { editingOpt = true; optSel = settingValue(selectedSetting); }
    } else selectedSetting = constrain(selectedSetting + dir, 0, NUM_SETTINGS - 1);
  } else if (screen == VIDEOS && !videos.empty()) {
    if (videoMenu) {
      if (held) {
        videoMenu = false;
        if (videoActSel == 0) {
          if (!videoSelect(selectedVideo)) return;
          screen = PLAYBACK;
          gfx->fillScreen(RGB565_BLACK);
        } else if (videoDelete(selectedVideo)) {
          selectedVideo = max(0, min(selectedVideo, (int)videos.size() - 1));
        }
      } else videoActSel = constrain(videoActSel + dir, 0, 1);
    } else if (held) {
      videoMenu = true;
      videoActSel = 0;
    } else selectedVideo = constrain(selectedVideo + dir, 0, (int)videos.size() - 1);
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
      lastActivityMs = now;
      if (b.down) {
        b.pressedAt = now;
        b.handled = false;
      } else if (!b.handled) {
        // On the video screen only a PWR tap opens the menu; a hold heads
        // toward power-off instead, so it must not open the menu first.
        if (i == 0 && screen == PLAYBACK) {
          screen = MENU;
          selected = 0;
          drawMenu();
        } else buttonAction(i, now - b.pressedAt >= HOLD_MS);
      }
    }
    if (b.down && !b.handled && now - b.pressedAt >= HOLD_MS) {
      b.handled = true;
      if (screen != PLAYBACK) buttonAction(i, true);
    }
  }
  static uint32_t lastFeedback = 0;
  static int previousProgress[2] = {0, 0};
  static int prevShutdown = 0;
  if (now - lastFeedback >= 20) {
    if (screen != PLAYBACK) {
      int top = holdProgress(0, now), bottom = holdProgress(1, now);
      if (top != previousProgress[0] || bottom != previousProgress[1]) {
        drawMenuControls();
        ui->flush();
      }
      previousProgress[0] = top;
      previousProgress[1] = bottom;
    }
    int level = shutdownLevel(now);
    if (level != prevShutdown) {
      if (level == 0) {                  // released: repaint, drop the snapshot
        if (screen != PLAYBACK) drawMenu();
        else videoResume();
        free(menuSnapshot);
        menuSnapshot = nullptr;
      } else {
        // Pause the video before touching the screen or the worker's
        // frames fight the overlay flush and flicker.
        if (screen == PLAYBACK) { if (prevShutdown == 0) videoPause(); }
        else if (!menuSnapshot) {
          menuSnapshot = (uint16_t *)ps_malloc(LCD_WIDTH * LCD_HEIGHT * 2);
          if (menuSnapshot)
            memcpy(menuSnapshot, ui->getFramebuffer(), LCD_WIDTH * LCD_HEIGHT * 2);
        }
        drawShutdown(level);
        ui->flush();
      }
      prevShutdown = level;
    }
    lastFeedback = now;
  }
}

bool transferActive() {
  return screen == TRANSFER;
}

bool wakeButtonPressed() {
  if (digitalRead(0) == LOW) return true;
  int input = readExpander(0);
  return input >= 0 && (input & PWR_MASK);
}

void setup() {
  Serial.begin(115200);
  Serial.printf("Wake cause: %d, reset reason: %d\n",
                esp_sleep_get_wakeup_cause(), esp_reset_reason());
  Preferences settings;
  if (settings.begin("settings", true)) {
    setBright = constrain(settings.getInt("brightness", 8), 1, 10);
    setShakeSens = constrain(settings.getInt("shakeSens", 5), 1, 10);
    setPlayback = constrain(settings.getInt("playback", 0), 0, 1);
    int sleepRaw = settings.getInt("sleep", -1);
    // v1 stored the old 6-option index; remap it once so saved choices keep meaning
    if (settings.getInt("sleepV", 1) == 1) {
      const int remap[] = {0, 3, 5, 6, 7, 8};
      setSleep = sleepRaw < 0 ? 5 : remap[constrain(sleepRaw, 0, 5)];
      settings.end();
      settings.begin("settings", false);
      settings.putInt("sleep", setSleep);
      settings.putInt("sleepV", 2);
    } else {
      setSleep = sleepRaw < 0 ? 5 : constrain(sleepRaw, 0, 8);
    }
    setShakeVideo = constrain(settings.getInt("shakeVideo", 0), 0, 2);
    settings.end();
  }
  gfx->begin();
  applyBrightness(setBright);
  gfx->fillScreen(RGB565_BLACK);
  // Boot logo only on a cold power-on; flash/crash/deep-sleep resets skip it.
  // It overlaps the Improv catch window below and polls probes itself.
  uint32_t bootWait = millis() + 2000;
  bool logoHeld = esp_reset_reason() == ESP_RST_POWERON;
  if (logoHeld) bootLogo(*gfx, improvPoll);
  while (millis() < bootWait) {   // catch Improv probes sent right after flashing
    improvPoll();
    delay(5);
  }
  transferSetup({videoJson, videoUploaded, videoRemoved});
  ui = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, gfx);
  if (!ui->begin(GFX_SKIP_OUTPUT_BEGIN)) Serial.println("Canvas alloc failed");
  setupButtons();
  powerSetup();
  motionSetup();
  motionSetSensitivity(setShakeSens);

  videoSetup(*gfx, improvPoll, transferActive);
  videoSlideshow(setPlayback == 0);
  if (logoHeld) {
    // Dip to black: fade the wordmark out, then the first frame fades up
    // from black via the normal transition path.
    videoPrimeFade(nullptr, 0, 0);
    bootFadeOut(*gfx, improvPoll);
  }
}

void loop() {
  pollButtons();
  improvPoll();
  if (screen == TRANSFER) {
    lastActivityMs = millis();          // don't sleep mid-upload
    if (transferPoll()) drawMenu();
    delay(1);
    return;
  }
  if (motionShakeDetected()) {
    lastActivityMs = millis();          // shakes count as activity
    // Shake to play: during playback (past the post-boot settle) a shake
    // switches videos — Random picks a different one, Next advances.
    if (screen == PLAYBACK && setShakeVideo != 2 && millis() > 3000) {
      static uint32_t lastSwitchMs = 0;
      int n = videoEntries().size();
      if (n > 1 && videoCanSelect() && millis() - lastSwitchMs >= 1500) {
        lastSwitchMs = millis();
        int next = setShakeVideo == 1 ? (videoCurrent() + 1) % n
                                      : (videoCurrent() + 1 + random(n - 1)) % n;
        videoSelect(next);
      }
    }
  }
  uint32_t limit = SLEEP_MS[constrain(setSleep, 0, 8)];
  if (limit && millis() - lastActivityMs >= limit) {
    gfx->displayOff();
    powerSleep(wakeButtonPressed);
    gfx->displayOn();
    applyBrightness(setBright);
    while (wakeButtonPressed()) delay(5);
    for (auto &button : buttons) button = {};
    lastActivityMs = millis();
  }
  videoPoll(screen == PLAYBACK);
}
