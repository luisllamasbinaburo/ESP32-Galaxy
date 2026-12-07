// Copyright 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-only
#include "Arduino.h"
#include "M5Unified.h"
#include "../../Galaxy/Galaxy.ino"
#include "GifWriter.h"
#include <algorithm>
#include <chrono>
#include <cmath>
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
// Median-cut palette built from every recorded frame, after the fixed device colors.
std::vector<uint32_t> palette(const std::vector<uint32_t>& histogram) {
    std::vector<uint32_t> colors = {0x0d1117, 0xB94A0C, 0xFF6A13, 0x090A0E, 0x282A30, 0};
    struct Entry { int rgb[3]; uint32_t count; };
    std::vector<Entry> entries;
    for (int c = 1; c < 65536; ++c) {
        if (!histogram[c]) continue;
        const uint32_t rgb = rgb888(uint16_t(c));
        entries.push_back({{int(rgb >> 16), int((rgb >> 8) & 255), int(rgb & 255)}, histogram[c]});
    }
    using Box = std::pair<std::size_t, std::size_t>;
    std::vector<Box> boxes = {{0, entries.size()}};
    const std::size_t wanted = 256 - colors.size();
    while (boxes.size() < wanted) {
        // Split the box with the widest weighted channel range at its weighted median.
        int bestBox = -1, bestAxis = 0;
        double bestScore = 0;
        for (std::size_t b = 0; b < boxes.size(); ++b) {
            if (boxes[b].second - boxes[b].first < 2) continue;
            uint64_t weight = 0;
            for (int axis = 0; axis < 3; ++axis) {
                int low = 255, high = 0;
                for (std::size_t i = boxes[b].first; i < boxes[b].second; ++i) {
                    low = std::min(low, entries[i].rgb[axis]);
                    high = std::max(high, entries[i].rgb[axis]);
                    if (axis == 0) weight += entries[i].count;
                }
                const double score = double(high - low) * std::sqrt(double(weight));
                if (score > bestScore) { bestScore = score; bestBox = int(b); bestAxis = axis; }
            }
        }
        if (bestBox < 0) break;
        auto [first, last] = boxes[bestBox];
        std::sort(entries.begin() + first, entries.begin() + last,
                  [bestAxis](const Entry& a, const Entry& b) { return a.rgb[bestAxis] < b.rgb[bestAxis]; });
        uint64_t total = 0, running = 0;
        for (std::size_t i = first; i < last; ++i) total += entries[i].count;
        std::size_t split = first + 1;
        for (std::size_t i = first; i < last - 1; ++i) {
            running += entries[i].count;
            split = i + 1;
            if (running * 2 >= total) break;
        }
        boxes[bestBox] = {first, split};
        boxes.push_back({split, last});
    }
    for (const auto& [first, last] : boxes) {
        double sum[3] = {}, weight = 0;
        for (std::size_t i = first; i < last; ++i) {
            for (int axis = 0; axis < 3; ++axis) sum[axis] += double(entries[i].rgb[axis]) * entries[i].count;
            weight += entries[i].count;
        }
        if (weight == 0) continue;
        colors.push_back((uint32_t(sum[0] / weight + 0.5) << 16) | (uint32_t(sum[1] / weight + 0.5) << 8)
                         | uint32_t(sum[2] / weight + 0.5));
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
// Desktop timing is not ESP32 timing, but it compares renderer versions fairly.
void bench() {
    Galaxy renderer;
    require(renderer.begin(135), "Renderer allocation failed");
    constexpr int Frames = 2000;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < Frames; ++i) { renderer.update(0.033f); renderer.render(); }
    const std::chrono::duration<double, std::micro> elapsed = std::chrono::steady_clock::now() - start;
    std::cout << "render() at 135x135: " << elapsed.count() / Frames << " us/frame\n";
}
}

int main(int argc, char** argv) {
    try {
        if (argc > 1 && std::string(argv[1]) == "--check") { check(); return 0; }
        if (argc > 1 && std::string(argv[1]) == "--bench") { bench(); return 0; }
        const std::filesystem::path output = argc > 1 ? argv[1] : "docs/images";
        std::filesystem::create_directories(output);
        setup();
        require(ready, "Sketch setup failed");
        const auto body = compose();
        // Six seconds at 20 fps; the real sketch receives the same 50 ms steps.
        constexpr int Frames = 120, ScreenPixels = 135 * 240;
        std::vector<uint16_t> screens(std::size_t(Frames) * ScreenPixels);
        std::vector<uint32_t> histogram(65536);
        for (int i = 0; i < Frames; ++i) {
            SimAdvance(50); loop();
            uint16_t* screen = screens.data() + std::size_t(i) * ScreenPixels;
            for (int y = 0; y < 240; ++y)
                for (int x = 0; x < 135; ++x) ++histogram[screen[y * 135 + x] = M5.Display.readPixel(x, y)];
            if (i == 45) {
                WritePng((output / "device.png").string(), compose(), ImageWidth, ImageHeight);
                std::vector<uint32_t> detail(galaxy.size() * galaxy.size());
                for (std::size_t p = 0; p < detail.size(); ++p) detail[p] = rgb888(galaxy.pixels()[p]);
                WritePng((output / "galaxy.png").string(), detail, galaxy.size(), galaxy.size());
            }
        }
        const auto colors = palette(histogram);
        std::vector<uint8_t> rgb565Lookup(65536);
        for (int c = 0; c < 65536; ++c)
            if (histogram[c]) rgb565Lookup[c] = nearest(rgb888(uint16_t(c)), colors);
        GifWriter gif;
        require(gif.Open((output / "demo.gif").string().c_str(), ImageWidth, ImageHeight, SCALE, colors), "Cannot open GIF");
        std::vector<uint8_t> frame(ImageWidth * ImageHeight);
        for (std::size_t i = 0; i < body.size(); ++i) frame[i] = nearest(body[i], colors);
        for (int i = 0; i < Frames; ++i) {
            const uint16_t* screen = screens.data() + std::size_t(i) * ScreenPixels;
            for (int y = 0; y < 240; ++y)
                for (int x = 0; x < 135; ++x)
                    frame[(y + 20) * ImageWidth + x + 14] = rgb565Lookup[screen[y * 135 + x]];
            gif.AddFrame(frame, 5);
        }
        gif.Close();
        std::cout << "Wrote demo.gif (120 frames, 6 s), device.png and galaxy.png to " << output << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
