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
static uint16_t *lastBuf;        // most recently drawn frame (fade source)
static uint16_t *blendBuf[2];    // double-buffered crossfade output
static int lastW = 0, lastH = 0; // size of the frame in lastBuf
static int imgW[2], imgH[2];     // decoded frame size per slot
static volatile size_t jlen[2];
static volatile int state[2];    // ST_EMPTY / ST_JPEG / ST_PIXEL
static JPEGDEC jpeg[2];
static const int PREVIEW_SIZE = 80;
static std::vector<VideoEntry> videos;
static int playingVideo = 0, cur = 0;
static volatile int requestedVideo = -1;
static volatile bool slideshow = true;   // advance to next video at EOF
static volatile bool advanceQueued = false; // EOF hit; core 1 switches once queued frames are drawn
static volatile bool fading = false;     // crossfade in progress
static volatile bool fadeReady = false;  // new video's first frame decoded
static volatile int blendCount = 0;      // blended steps produced (core 0)
static volatile int fadeStep = 0;        // blended steps drawn (core 1)
#define FADE_STEPS 12
static bool playbackReady = false;
static volatile bool stopping = false;   // worker exits on next loop
static volatile bool stopped = false;    // worker has released the SD
static TaskHandle_t worker = nullptr;
static volatile bool pauseRequested = false;
static volatile bool paused = false;
static volatile bool photoQueued = false;
static volatile bool photoShown = false;
static bool photoRedraw = true;
static volatile uint32_t photoElapsed = 0;
static uint32_t photoTick = 0;
static const uint32_t PHOTO_MS = 15000;

static bool isPhoto(const String &path) {
  String name = path;
  name.toLowerCase();
  return name.endsWith(".jpg") || name.endsWith(".jpeg");
}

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

// Blend two RGB565 frames into dst: t = 0 (all a) .. 32 (all b).
// Output has b's dimensions; where a has no pixel the output is b.
// Red and blue channels are blended together in one multiply (their masks
// don't overlap); green uses its own. Rows/columns past a's bounds copy b.
static void blendFrame(const uint16_t *a, int aw, int ah,
                       const uint16_t *b, int bw, int bh,
                       uint16_t *dst, int t) {
  uint32_t inv = 32 - t;
  int w = min(aw, bw), h = min(ah, bh);
  for (int y = 0; y < bh; y++) {
    const uint16_t *arow = a + y * aw, *brow = b + y * bw;
    uint16_t *drow = dst + y * bw;
    if (y >= h) { memcpy(drow, brow, bw * 2); continue; }
    for (int x = 0; x < w; x++) {
      uint32_t aa = arow[x], bb = brow[x];
      uint32_t rb = ((aa & 0xF81F) * inv + (bb & 0xF81F) * t + 16) >> 5;
      uint32_t g = ((aa & 0x07E0) * inv + (bb & 0x07E0) * t + 16) >> 5;
      drow[x] = (rb & 0xF81F) | (g & 0x07E0);
    }
    memcpy(drow + w, brow + w, (bw - w) * 2);
  }
}

// Switch playback to videos[i]: open the file and restart the slot pipeline.
// Sets `fading` so the worker only fills slot 0; its first decoded frame
// becomes the target of the crossfade driven by videoPoll(). On failure the
// current file keeps looping.
static void beginTransition(int i) {
  fading = true;
  fadeReady = false;
  advanceQueued = false;
  photoQueued = false;
  photoShown = false;
  photoElapsed = 0;
  File next = SD_MMC.open(videos[i].path);
  if (next) {
    video.close();
    video = next;
    playingVideo = i;
    Serial.println("Playing: " + String(video.name()));
  } else {
    Serial.println("Could not open video");
    fading = false;
  }
  video.seek(0);
  rdLen = rdPos = 0;
  state[0] = state[1] = ST_EMPTY;
  blendCount = fadeStep = 0;
}

// --- core 0: fill free slots from SD, then decode slot 0 ---
static void workerTask(void *arg) {
  int idx = 0;
  for (;;) {
    if (stopping) {
      video.close();
      SD_MMC.end();
      stopped = true;
      vTaskDelete(NULL);
    }
    if (pauseRequested) {
      paused = true;
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      paused = false;
      continue;
    }
    if (isTransferring() || videos.empty()) {   // SD busy, or nothing left to play
      vTaskDelay(20);
      continue;
    }
    if (requestedVideo >= 0) {
      beginTransition(requestedVideo);
      requestedVideo = -1;   // only after the slots are reset, so core 1 keeps waiting
      idx = 0;
    }
    bool photo = isPhoto(videos[playingVideo].path);
    if (state[idx] == ST_EMPTY && (!fading || idx == 0) && (!photo || !photoQueued) && !advanceQueued) {
      bool hitEof = false;
      jlen[idx] = nextFrame(jpegBuf[idx], &hitEof);
      if (photo) photoQueued = true;
      if (!photo && hitEof && slideshow && videos.size() > 1) {
        // Slideshow: drop the wrapped frame. Core 1 may still be drawing a
        // slot, so it requests the switch after showing the queued frames.
        advanceQueued = true;
        continue;
      }
      state[idx] = ST_JPEG;
      if (!fading) idx ^= 1;
    }
    if (state[0] == ST_JPEG) decodeSlot(0);   // this core owns slot 0
    if (fading && state[0] == ST_PIXEL) fadeReady = true;
    // Pre-blend the next fade step while core 1 draws the current one; the
    // double buffer stays at most one step ahead so core 1 never reads a
    // buffer being written.
    if (fading && fadeReady && blendCount < FADE_STEPS && blendCount - fadeStep < 2) {
      int s = blendCount;
      blendFrame(lastBuf, lastW, lastH, pixBuf[0], imgW[0], imgH[0],
                 blendBuf[s & 1], (s + 1) * 32 / FADE_STEPS);
      blendCount = s + 1;
    }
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
  if (!jpegBuf[0] || !pixBuf[0]) return;
  VideoEntry *entry = nullptr;
  for (auto &v : videos) if (v.path == path) entry = &v;
  if (!entry) {
    videos.push_back({path, nullptr});
    entry = &videos.back();
  }
  if (entry->preview) heap_caps_free(entry->preview);
  entry->preview = nullptr;
  makePreview(*entry);
  video.close();
  videoSelect(min(playingVideo, (int)videos.size() - 1));
}

void videoRemoved(const String &path) {
  for (auto it = videos.begin(); it != videos.end(); ++it)
    if (it->path == path) {
      int index = it - videos.begin();
      if (index == playingVideo) video.close();
      if (it->preview) heap_caps_free(it->preview);
      videos.erase(it);
      if (index < playingVideo) playingVideo--;
      if (!videos.empty()) {
        requestedVideo = -1;
        videoSelect(min(playingVideo, (int)videos.size() - 1));
      } else {
        requestedVideo = -1;
        playingVideo = 0;
      }
      break;
    }
}

// Delete videos[index] from the SD card and catalog. The worker is paused so
// the SD bus is free; the catalog entry only drops if the unlink succeeded.
// Works on the playing file too: its handle is closed first, then playback
// moves to a neighbor once the worker resumes.
bool videoDelete(int index) {
  if (index < 0 || index >= (int)videos.size()) return false;
  bool pausedWorker = !playbackReady || videoPause();
  if (!pausedWorker) Serial.println("Worker would not pause; deleting anyway");
  String path = videos[index].path;
  if (index == playingVideo) video.close();   // releases the open handle on it
  bool ok = SD_MMC.remove(path);
  if (!ok) {
    Serial.println("Delete failed: " + path);
    if (index == playingVideo) video = SD_MMC.open(path);  // restore playback
    if (pausedWorker && playbackReady) videoResume();
    return false;
  }
  if (videos[index].preview) heap_caps_free(videos[index].preview);
  videos.erase(videos.begin() + index);
  if (index < playingVideo) playingVideo--;
  else if (index == playingVideo && !videos.empty()) {
    videoSelect(min(index, (int)videos.size() - 1));   // picked up on resume
  }
  if (pausedWorker && playbackReady) videoResume();
  return true;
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
      if (!f.isDirectory() && (name.endsWith(".avi") || isPhoto(name))) videos.push_back({String(f.path()), nullptr});
    }
  }

  for (int i = 0; i < 2; i++) {
    jpegBuf[i] = (uint8_t *)heap_caps_malloc(FRAME_CAP, MALLOC_CAP_SPIRAM);
    pixBuf[i] = (uint16_t *)heap_caps_malloc(PIXEL_CAP, MALLOC_CAP_SPIRAM);
    state[i] = ST_EMPTY;
  }
  lastBuf = (uint16_t *)heap_caps_malloc(PIXEL_CAP, MALLOC_CAP_SPIRAM);
  blendBuf[0] = (uint16_t *)heap_caps_malloc(PIXEL_CAP, MALLOC_CAP_SPIRAM);
  blendBuf[1] = (uint16_t *)heap_caps_malloc(PIXEL_CAP, MALLOC_CAP_SPIRAM);
  if (lastBuf) memset(lastBuf, 0, PIXEL_CAP);
  if (!jpegBuf[0] || !jpegBuf[1] || !pixBuf[0] || !pixBuf[1] || !lastBuf || !blendBuf[0] || !blendBuf[1]) {
    Serial.println("Alloc failed - enable Tools > PSRAM > OPI PSRAM");
    return;
  }

  for (auto &entry : videos) {
    pollStartup();
    makePreview(entry);
    video.close();
  }
  if (!videos.empty()) {
    playingVideo = random(videos.size());   // start on a random video each boot
    video = SD_MMC.open(videos[playingVideo].path);
    if (!video) { Serial.println("Could not open media"); return; }
    Serial.println("Playing: " + String(video.name()));
  }
  rdLen = rdPos = 0;
  state[0] = state[1] = ST_EMPTY;
  playbackReady = xTaskCreatePinnedToCore(workerTask, "worker", 4096, NULL, 1, &worker, 0) == pdPASS;
  if (!playbackReady) Serial.println("Video worker failed to start");
}

void videoPoll(bool active) {
  // slot to show next (alternates)
  uint32_t now = millis(), elapsed = now - photoTick;
  photoTick = now;
  if (!active || !playbackReady || requestedVideo >= 0 || videos.empty()) {
    photoRedraw = true;
    delay(1);
    return;
  }
  if (photoShown && !fading) {
    if (!photoRedraw && slideshow) photoElapsed += elapsed;
    if (slideshow && photoElapsed >= PHOTO_MS && videos.size() > 1) {
      videoSelect((playingVideo + 1) % videos.size());
      return;
    }
    if (photoRedraw) {
      gfx->draw16bitRGBBitmap(max(0, (LCD_WIDTH - lastW) / 2),
                             max(0, (LCD_HEIGHT - lastH) / 2), lastBuf, lastW, lastH);
      photoRedraw = false;
    }
    delay(1);
    return;
  }
  if (fading) {
    // Crossfade: draw the next blended step produced by core 0, paced only
    // by the ~40 ms frame push.
    if (blendCount <= fadeStep) { delay(1); return; }
    int x = max(0, (LCD_WIDTH - imgW[0]) / 2);
    int y = max(0, (LCD_HEIGHT - imgH[0]) / 2);
    gfx->draw16bitRGBBitmap(x, y, blendBuf[fadeStep & 1], imgW[0], imgH[0]);
    fadeStep++;
    if (fadeStep >= FADE_STEPS) {
      uint16_t *tmp = lastBuf;
      lastBuf = pixBuf[0];
      pixBuf[0] = tmp;
      lastW = imgW[0];
      lastH = imgH[0];
      photoShown = isPhoto(videos[playingVideo].path);
      photoElapsed = 0;
      photoTick = millis();
      photoRedraw = false;
      state[0] = ST_EMPTY;   // release the new video's first frame
      cur = 0;               // slot 0 gets the next frame
      fading = false;
    }
    return;
  }
  uint32_t t0 = millis();

  if (state[cur] == ST_EMPTY) {   // wait for reader
    // The reader stopped at EOF and every queued frame is drawn: fade on.
    if (advanceQueued && !(slideshow && videos.size() > 1 && videoSelect((playingVideo + 1) % videos.size())))
      advanceQueued = false;      // slideshow turned off meanwhile: keep looping
    delay(1);
    return;
  }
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

  // Keep the displayed frame as the fade source for the next transition:
  // swap buffers instead of copying.
  uint16_t *tmp = lastBuf;
  lastBuf = pixBuf[cur];
  pixBuf[cur] = tmp;
  lastW = imgW[cur];
  lastH = imgH[cur];
  photoShown = isPhoto(videos[playingVideo].path);
  if (photoShown) {
    photoElapsed = 0;
    photoTick = millis();
    photoRedraw = false;
  }

  state[cur] = ST_EMPTY;   // consumed; reader may refill
  cur ^= 1;

  if (Serial) Serial.printf("wait+dec %lu  draw %lu\n", t1 - t0, t2 - t1);
}

// Queue a transition to the current video so its first decoded frame fades
// in from a source image instead of popping in. src may be NULL to fade up
// from black.
bool videoPrimeFade(const uint16_t *src, int w, int h) {
  if (!playbackReady || !lastBuf || videos.empty()) return false;
  memset(lastBuf, 0, PIXEL_CAP);
  if (src) {
    for (int y = 0; y < h && y < LCD_HEIGHT; y++)
      memcpy(lastBuf + y * w, src + y * w, min(w, LCD_WIDTH) * 2);
    lastW = w;
    lastH = h;
  } else {
    lastW = LCD_WIDTH;
    lastH = LCD_HEIGHT;
  }
  requestedVideo = playingVideo;
  return true;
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

bool videoPause() {
  if (!playbackReady) return true;
  pauseRequested = true;
  for (int i = 0; i < 500 && !paused; i++) delay(1);
  if (paused) return true;
  videoResume();
  return false;
}

void videoResume() {
  photoTick = millis();
  photoRedraw = true;
  pauseRequested = false;
  if (worker) xTaskNotifyGive(worker);
}

void videoStop() {
  stopping = true;
  if (!playbackReady) { video.close(); SD_MMC.end(); return; }
  if (worker) xTaskNotifyGive(worker);
  for (int i = 0; i < 500 && !stopped; i++) delay(1);
}
