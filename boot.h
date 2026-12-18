#pragma once

#include <Arduino.h>

class Arduino_GFX;

// Plays the boot logo once: a sage dot rises from the bottom edge, dissolving
// mid-flight into the "rêve" wordmark, which then holds on screen.
// pollStartup runs every frame so Improv/flashing probes still get answered.
// Call bootFadeOut to dismiss the wordmark when startup work is done.
void bootLogo(Arduino_GFX &display, void (*pollStartup)());

// Fades the held wordmark to black (~0.35 s).
void bootFadeOut(Arduino_GFX &display, void (*pollStartup)());
