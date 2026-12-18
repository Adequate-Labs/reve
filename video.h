#pragma once

#include <Arduino.h>
#include <vector>

class Arduino_GFX;

struct VideoEntry {
  String path;
  uint16_t *preview;
};

void videoSetup(Arduino_GFX &display, void (*pollStartup)(), bool (*transferActive)());
void videoPoll(bool active);
const std::vector<VideoEntry> &videoEntries();
int videoCurrent();
bool videoCanSelect();
bool videoSelect(int index);
bool videoDelete(int index);
void videoSlideshow(bool on);   // true: cycle videos at EOF; false: loop one
bool videoPause();
void videoResume();
void videoStop();               // stop the worker and release SD before sleep
bool videoPrimeFade(const uint16_t *src, int w, int h);  // first frame fades from src (NULL = black)
String videoJson();
void videoUploaded(const String &path);
void videoRemoved(const String &path);
