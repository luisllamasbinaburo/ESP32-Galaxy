// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <M5Unified.h>
#include "Galaxy.h"
#include <algorithm>

Galaxy galaxy;
uint32_t lastFrame = 0;
int galaxyLeft = 0, galaxyTop = 0;
bool ready = false;

void setup() {
    auto config = M5.config();
    M5.begin(config);
    M5.Display.setRotation(0);
    M5.Display.setBrightness(Config::Brightness);
    M5.Display.fillScreen(0);
    // The renderer stores native RGB565 values; M5GFX swaps bytes for SPI transfer.
    M5.Display.setSwapBytes(true);
    const int size = std::min(Config::MaxRenderSize,
                             std::min(int(M5.Display.width()), int(M5.Display.height())));
    ready = galaxy.begin(size);
    if (!ready) {
        M5.Display.setTextColor(0xFFFF);
        M5.Display.drawString("Not enough memory", 2, 8);
        return;
    }
    galaxyLeft = (M5.Display.width() - size) / 2;
    galaxyTop = (M5.Display.height() - size) / 2;
    // A fixed starfield fills the unused area around the square rendering viewport.
    uint32_t seed = Config::Seed;
    for (int i = 0; i < 110; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const int x = (seed >> 16) % M5.Display.width();
        seed = seed * 1664525u + 1013904223u;
        const int y = (seed >> 16) % M5.Display.height();
        M5.Display.drawPixel(x, y, (i % 5 == 0) ? 0x7C51 : 0x2947);
    }
    galaxy.render();
    M5.Display.pushImage(galaxyLeft, galaxyTop, size, size, galaxy.pixels());
    lastFrame = millis();
}

void loop() {
    M5.update();
    if (!ready) { delay(100); return; }
    if (M5.BtnA.wasPressed()) galaxy.togglePause();
    if (M5.BtnB.wasPressed()) galaxy.cycleSpeed();
    const uint32_t now = millis();
    const uint32_t elapsed = now - lastFrame;
    if (elapsed < Config::FrameIntervalMs) { delay(1); return; }
    lastFrame = now;
    galaxy.update(elapsed * 0.001f);
    galaxy.render();
    M5.Display.pushImage(galaxyLeft, galaxyTop, galaxy.size(), galaxy.size(), galaxy.pixels());
}
