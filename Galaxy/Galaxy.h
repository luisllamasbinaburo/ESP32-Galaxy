// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include "Config.h"
#include <cstdint>
#include <memory>

// Hardware-independent renderer. Both the sketch and the desktop simulator use it.
class Galaxy {
public:
    bool begin(int size);
    void update(float seconds);
    void render();
    void togglePause() { paused_ = !paused_; }
    void cycleSpeed() { speedIndex_ = (speedIndex_ + 1) % 3; }
    bool paused() const { return paused_; }
    int speedIndex() const { return speedIndex_; }
    float angle() const { return angle_; }
    int size() const { return size_; }
    // Native RGB565 pixels, valid after render(). The red light plane is reused as output.
    const uint16_t* pixels() const { return red_.get(); }

private:
    enum Kind : uint8_t { Bulge, Disk, Arm, Nebula, Dust, KindCount };
    // Positions are stored as 1/16384 units to keep each particle at 10 bytes.
    struct Particle {
        int16_t x, y, z;
        uint8_t red, green, blue, kind;  // kind: low bits Kind, high bit twinkle phase
    };
    struct SkyStar {
        uint16_t index;
        uint8_t level, tint;
    };
    static constexpr int MaxSkyStars = 96;
    static constexpr int ToneSize = 1024;
    static constexpr int GlowSize = 256;

    std::unique_ptr<Particle[]> particles_;
    std::unique_ptr<uint16_t[]> red_, green_, blue_;  // Full-resolution star light
    std::unique_ptr<uint16_t[]> haze_;                // Half-resolution RGB light, 1-cell border
    std::unique_ptr<uint16_t[]> rows_;                // Two upsampled haze rows
    SkyStar sky_[MaxSkyStars] = {};
    uint16_t bulgeGlow_[GlowSize][3] = {};
    uint16_t diskGlow_[GlowSize][3] = {};
    uint8_t tone_[ToneSize] = {};
    int skyCount_ = 0;
    int size_ = 0;
    int hazeWidth_ = 0;
    float angle_ = 0.0f;
    float time_ = 0.0f;
    int speedIndex_ = 1;
    bool paused_ = false;

    void fillHaze();
    void blurHaze();
    void upsampleHaze(int row, uint16_t* out) const;
};
