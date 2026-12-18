#include "boot.h"
#include <Arduino.h>
#include "Arduino_GFX_Library.h"
#include "boot_logo_glyph.h"

// Timeline matches mockups/boot.html (ms):
//   0..1000   dot rises from below the word's position, decelerating
//   450..900  dot fades/shrinks while still moving
//   650..1450 word fades in, drifting up the last 10 px with the dot's momentum
//   ..1900    hold; caller then fades out via bootFadeOut
static const uint32_t RISE_END = 1000;
static const uint32_t DOT_FADE_A = 450, DOT_FADE_B = 900;
static const uint32_t WORD_A = 650, WORD_B = 1450;
static const uint32_t HOLD_END = 1900;
static const uint32_t FADEOUT_MS = 350;
static const int16_t START_Y = 140, WORD_DRIFT = 10;
static const uint16_t SAGE = 0xAD55;   // ~#aac9a6

static const int CX = 233, CY = 233;          // screen center
// Union of the dot's travel column and the wordmark.
static const int BX = CX - 80, BY = CY - 40, BW = 160, BH = 200;

static float seg(uint32_t t, uint32_t a, uint32_t b) {
  if (t <= a) return 0;
  if (t >= b) return 1;
  return (float)(t - a) / (b - a);
}
static float easeOutQuad(float p) { return 1 - (1 - p) * (1 - p); }
static float easeInQuad(float p) { return p * p; }
static float easeInOutSine(float p) { return -(cosf(p * PI) - 1) / 2; }

// Blend RGB565 c toward black by a/255.
static inline uint16_t fade565(uint16_t c, uint16_t a) {
  uint16_t r = (c >> 11) * a >> 8;
  uint16_t g = ((c >> 5) & 0x3F) * a >> 8;
  uint16_t b = (c & 0x1F) * a >> 8;
  return (r << 11) | (g << 5) | b;
}

// Stamp the wordmark alpha bitmap into buf, centered on (cx, cy) + yOff.
static void stampWord(uint16_t *buf, int bw, int bh, int cx, int cy,
                      int yOff, uint16_t alpha) {
  int x0 = cx - REVE_W / 2, y0 = cy - REVE_H / 2 + yOff;
  for (int y = 0; y < REVE_H; y++) {
    int py = y0 + y;
    if (py < 0 || py >= bh) continue;
    for (int x = 0; x < REVE_W; x++) {
      int px = x0 + x;
      uint8_t a = REVE_ALPHA[y * REVE_W + x];
      if (px >= 0 && px < bw && a)
        buf[py * bw + px] = fade565(0xFFFF, a * alpha / 255);
    }
  }
}

// Composite the current animation frame into the BW×BH box buffer.
static void renderBox(uint16_t *buf, float dotY, float dFade,
                      float wFade, float drift) {
  memset(buf, 0, BW * BH * 2);
  if (wFade > 0)
    stampWord(buf, BW, BH, BW / 2, 40, (int)drift, (uint16_t)(wFade * 255));
  if (dFade < 1) {
    float r = 5.5f * (1 - 0.45f * dFade);   // shrinks as it fades
    int dc = CY + (int)dotY - BY;           // dot row inside buffer
    int ra = (int)(r + 1.5f);
    uint8_t dAlpha = (uint8_t)(255 * (1 - dFade));
    for (int dy = -ra; dy <= ra; dy++) {
      int py = dc + dy;
      if (py < 0 || py >= BH) continue;
      for (int dx = -ra; dx <= ra; dx++) {
        float d = sqrtf((float)(dx * dx + dy * dy));
        float cov = r - d + 0.5f;
        if (cov > 1) cov = 1;
        if (cov <= 0) continue;
        buf[py * BW + 80 + dx] = fade565(SAGE, (uint16_t)(cov * dAlpha));
      }
    }
  }
}

// Plays the animation through the hold point and leaves the wordmark on
// screen; bootFadeOut dismisses it.
void bootLogo(Arduino_GFX &display, void (*pollStartup)()) {
  uint16_t *buf = (uint16_t *)ps_malloc(BW * BH * 2);
  if (!buf) buf = (uint16_t *)malloc(BW * BH * 2);
  if (!buf) return;                            // no framebuffer: skip the logo

  uint32_t start = millis(), t;
  while ((t = millis() - start) <= HOLD_END) {
    float dFade = easeInQuad(seg(t, DOT_FADE_A, DOT_FADE_B));
    float wFade = easeInOutSine(seg(t, WORD_A, WORD_B));
    float dotY = START_Y * (1 - easeOutQuad(seg(t, 0, RISE_END)));
    float drift = WORD_DRIFT * (1 - easeOutQuad(seg(t, WORD_A, WORD_B)));
    renderBox(buf, dotY, dFade, wFade, drift);
    display.draw16bitRGBBitmap(BX, BY, buf, BW, BH);
    pollStartup();
    delay(8);                                  // ~30 fps worst case after blit
  }
  free(buf);
}

// Fades the held wordmark to black over FADEOUT_MS; used when the video
// handoff can't happen (no media on the card, etc.).
void bootFadeOut(Arduino_GFX &display, void (*pollStartup)()) {
  uint16_t *buf = (uint16_t *)ps_malloc(BW * BH * 2);
  if (!buf) buf = (uint16_t *)malloc(BW * BH * 2);
  if (!buf) { display.fillScreen(0x0000); return; }
  uint32_t start = millis(), t;
  while ((t = millis() - start) <= FADEOUT_MS) {
    renderBox(buf, 0, 1, 1 - easeInOutSine(seg(t, 0, FADEOUT_MS)), 0);
    display.draw16bitRGBBitmap(BX, BY, buf, BW, BH);
    pollStartup();
    delay(8);
  }
  free(buf);
}
