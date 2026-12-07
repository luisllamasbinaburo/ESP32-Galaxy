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
    const uint16_t* pixels() const { return pixels_.get(); }

private:
    struct Particle {
        float x, y, z;
        uint8_t red, green, blue, phase;
    };
    std::unique_ptr<Particle[]> particles_;
    std::unique_ptr<uint8_t[]> light_;
    std::unique_ptr<uint16_t[]> pixels_;
    uint8_t glow_[512][3] = {};
    int size_ = 0;
    float angle_ = 0.0f;
    float time_ = 0.0f;
    int speedIndex_ = 1;
    bool paused_ = false;
    void addLight(int x, int y, float weight, const Particle& particle);
};
