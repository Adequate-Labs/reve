#pragma once

#include <Arduino.h>

struct TransferCatalog {
  String (*listJson)();
  void (*uploaded)(const String &path);
  void (*removed)(const String &path);
};

void transferSetup(TransferCatalog catalog);
void improvPoll();
void transferInit();
bool transferPoll();
const String &transferStatus();
void transferShutdown();   // stop server + WiFi before sleep
