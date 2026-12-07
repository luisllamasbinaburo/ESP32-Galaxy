// Copyright 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-only
#include "Arduino.h"
#include "M5Unified.h"
#include "../../Galaxy/Galaxy.ino"
#include "GifWriter.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

static constexpr int SCALE = 2;
static constexpr uint32_t TRANSPARENT_KEY = 0x01000000;
#include "PngWriter.h"

namespace {
constexpr int ImageWidth = 163, ImageHeight = 318;
uint32_t rgb888(uint16_t c) {
    return (((c >> 11) * 255 / 31) << 16)
         | ((((c >> 5) & 63) * 255 / 63) << 8) | ((c & 31) * 255 / 31);
}
bool rounded(int x, int y, int left, int top, int w, int h, int r) {
    if (x < left || y < top || x >= left + w || y >= top + h) return false;
    const int cx = std::clamp(x, left + r, left + w - r - 1);
    const int cy = std::clamp(y, top + r, top + h - r - 1);
    return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
}
std::vector<uint32_t> compose() {
    std::vector<uint32_t> image(ImageWidth * ImageHeight, 0x0d1117);
    for (int y = 0; y < ImageHeight; ++y) {
        for (int x = 0; x < ImageWidth; ++x) {
            uint32_t& c = image[y * ImageWidth + x];
            if (rounded(x, y, 0, 0, ImageWidth, ImageHeight, 18)) c = 0xB94A0C;
            if (rounded(x, y, 2, 2, ImageWidth - 4, ImageHeight - 4, 16)) c = 0xFF6A13;
            if (rounded(x, y, 9, 15, 145, 250, 5)) c = 0x090A0E;
            if (rounded(x, y, 57, 283, 48, 18, 6)) c = 0x282A30;
        }
    }
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 135; ++x)
            image[(y + 20) * ImageWidth + x + 14] = rgb888(M5.Display.readPixel(x, y));
    return image;
}
// A galaxy-specific palette preserves dim blues, pink knots and the white core.
std::vector<uint32_t> palette() {
    std::vector<uint32_t> colors = {0x0d1117, 0xB94A0C, 0xFF6A13, 0x090A0E, 0x282A30, 0};
    for (int band = 0; band < 5; ++band) {
        for (int i = 1; i <= 50; ++i) {
            const float light = float(i) / 50;
            const uint8_t r = uint8_t(255 * light * (band == 0 ? 0.55f : band == 1 ? 0.8f : 1.0f));
            const uint8_t g = uint8_t(255 * light * (band == 0 ? 0.65f : band == 1 ? 0.78f : band == 2 ? 0.9f : band == 3 ? 0.5f : 1.0f));
            const uint8_t b = uint8_t(255 * light * (band == 3 ? 0.75f : 1.0f));
            colors.push_back((uint32_t(r) << 16) | (uint32_t(g) << 8) | b);
        }
    }
    return colors;
}
uint8_t nearest(uint32_t rgb, const std::vector<uint32_t>& colors) {
    int bestDistance = 1000000;
    uint8_t best = 0;
    for (std::size_t i = 0; i < colors.size(); ++i) {
        const uint32_t other = colors[i];
        const int r = int((rgb >> 16) & 255) - int((other >> 16) & 255);
        const int g = int((rgb >> 8) & 255) - int((other >> 8) & 255);
        const int b = int(rgb & 255) - int(other & 255);
        const int distance = r * r + g * g + b * b;
        if (distance < bestDistance) { bestDistance = distance; best = uint8_t(i); }
    }
    return best;
}
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
void check() {
    Galaxy invalid;
    require(!invalid.begin(0) && !invalid.begin(Config::MaxRenderSize + 1), "Invalid dimensions accepted");
    for (int size : {80, 135, 160}) {
        Galaxy first, second;
        require(first.begin(size) && second.begin(size), "Renderer allocation failed");
        first.render(); second.render();
        const int count = size * size;
        require(std::equal(first.pixels(), first.pixels() + count, second.pixels()), "Seed is not deterministic");
        std::vector<uint16_t> before(first.pixels(), first.pixels() + count);
        first.update(0.1f); first.render();
        require(!std::equal(first.pixels(), first.pixels() + count, before.begin()), "Rotation did not change image");
        const float initialAngle = first.angle();
        first.togglePause(); first.render();
        before.assign(first.pixels(), first.pixels() + count);
        first.update(0.1f); first.render();
        require(first.angle() == initialAngle && std::equal(first.pixels(), first.pixels() + count, before.begin()), "Pause changed frame");
        first.togglePause(); first.cycleSpeed(); first.update(0.1f);
        require(std::abs((first.angle() - initialAngle) - Config::RotationRadiansPerSecond * 0.2f) < 0.00001f, "Fast speed is wrong");
        first.cycleSpeed(); first.cycleSpeed();
        require(first.speedIndex() == 1, "Speed cycle did not wrap");
    }
    setup();
    require(ready, "Sketch setup failed");
    M5.BtnA.pending = true; SimAdvance(33); loop();
    require(galaxy.paused(), "Sketch A button did not pause");
    SimAdvance(33); loop();
    require(galaxy.paused(), "Held button toggled repeatedly");
    M5.BtnA.pending = false; loop();
    M5.BtnA.pending = true; SimAdvance(33); loop();
    require(!galaxy.paused(), "Sketch A button did not resume");
    M5.BtnB.pending = true; SimAdvance(33); loop();
    require(galaxy.speedIndex() == 2, "Sketch B button did not change speed");
    std::cout << "Passed: dimensions, deterministic frames, rotation, pause, speed and sketch buttons.\n";
}
}

int main(int argc, char** argv) {
    try {
        if (argc > 1 && std::string(argv[1]) == "--check") { check(); return 0; }
        const std::filesystem::path output = argc > 1 ? argv[1] : "docs/images";
        std::filesystem::create_directories(output);
        setup();
        require(ready, "Sketch setup failed");
        const auto colors = palette();
        std::vector<uint8_t> rgb565Lookup(65536);
        for (int c = 0; c < 65536; ++c) rgb565Lookup[c] = nearest(rgb888(uint16_t(c)), colors);
        GifWriter gif;
        require(gif.Open((output / "demo.gif").string().c_str(), ImageWidth, ImageHeight, SCALE, colors), "Cannot open GIF");
        std::vector<uint8_t> frame(ImageWidth * ImageHeight);
        const auto body = compose();
        for (std::size_t i = 0; i < body.size(); ++i) frame[i] = nearest(body[i], colors);
        // Six seconds at 20 fps; the real sketch receives the same 50 ms steps.
        for (int i = 0; i < 120; ++i) {
            SimAdvance(50); loop();
            for (int y = 0; y < 240; ++y)
                for (int x = 0; x < 135; ++x)
                    frame[(y + 20) * ImageWidth + x + 14] = rgb565Lookup[M5.Display.readPixel(x, y)];
            gif.AddFrame(frame, 5);
            if (i == 45) {
                WritePng((output / "device.png").string(), compose(), ImageWidth, ImageHeight);
                std::vector<uint32_t> detail(galaxy.size() * galaxy.size());
                for (std::size_t p = 0; p < detail.size(); ++p) detail[p] = rgb888(galaxy.pixels()[p]);
                WritePng((output / "galaxy.png").string(), detail, galaxy.size(), galaxy.size());
            }
        }
        gif.Close();
        std::cout << "Wrote demo.gif (120 frames, 6 s), device.png and galaxy.png to " << output << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
