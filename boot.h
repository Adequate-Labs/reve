#pragma once

#include <Arduino.h>

class Arduino_GFX;

// Plays the boot logo once: a sage dot rises from the bottom edge, dissolving
// mid-flight into the "rêve" wordmark, holds, then fades out (~2.7 s total).
// pollStartup runs every frame so Improv/flashing probes still get answered.
void bootLogo(Arduino_GFX &display, void (*pollStartup)());
