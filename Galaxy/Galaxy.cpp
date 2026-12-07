// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Galaxy.h"
#include <algorithm>
#include <cmath>
#include <new>

namespace {
constexpr float Tau = 6.28318530718f;
uint32_t nextRandom(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}
float uniform(uint32_t& state) {
    return (nextRandom(state) >> 8) * (1.0f / 16777216.0f);
}
float scatter(uint32_t& state) {
    // Sum of uniforms gives a soft distribution without a per-particle logarithm.
    return (uniform(state) + uniform(state) + uniform(state) - 1.5f) * 2.0f;
}
uint8_t channel(float value) {
    return static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, value)));
}
}

bool Galaxy::begin(int size) {
    if (size < 16 || size > Config::MaxRenderSize) return false;
    size_ = size;
    const std::size_t count = std::size_t(size) * size;
    particles_.reset(new (std::nothrow) Particle[Config::ParticleCount]);
    light_.reset(new (std::nothrow) uint8_t[count * 3]);
    pixels_.reset(new (std::nothrow) uint16_t[count]);
    if (!particles_ || !light_ || !pixels_) return false;
    angle_ = time_ = 0.0f;
    speedIndex_ = 1;
    paused_ = false;
    uint32_t rng = Config::Seed;
    for (std::size_t i = 0; i < Config::ParticleCount; ++i) {
        Particle& star = particles_[i];
        const float radius = 0.035f + 0.94f * std::pow(uniform(rng), 0.72f);
        const float arm = float(i % Config::SpiralArms) / Config::SpiralArms;
        float theta = Tau * (arm + Config::SpiralTurns * radius);
        theta += scatter(rng) * Config::ArmScatter;
        // A sparse halo breaks up the spaces between the four bright spiral arms.
        if (i % 7 == 0) theta = uniform(rng) * Tau;
        const float spread = scatter(rng) * 0.012f;
        star.x = std::cos(theta) * radius + spread;
        star.y = std::sin(theta) * radius + spread;
        star.z = scatter(rng) * Config::DiskThickness * (1.0f - 0.65f * radius);
        const float brightness = 0.45f + 0.55f * uniform(rng);
        const float tint = uniform(rng);
        if (tint < 0.18f) {
            star.red = channel(220 * brightness);
            star.green = channel(80 * brightness);
            star.blue = channel(145 * brightness);
        } else if (tint < 0.52f) {
            star.red = channel(115 * brightness);
            star.green = channel(155 * brightness);
            star.blue = channel(250 * brightness);
        } else {
            star.red = channel(240 * brightness);
            star.green = channel(224 * brightness);
            star.blue = channel(250 * brightness);
        }
        star.phase = static_cast<uint8_t>(nextRandom(rng));
    }
    for (int i = 0; i < 512; ++i) {
        const float r2 = float(i) / 511.0f;
        const float core = 245.0f * std::exp(-r2 * 110.0f);
        const float halo = 48.0f * std::exp(-r2 * 12.0f);
        glow_[i][0] = channel(core + halo * 0.75f);
        glow_[i][1] = channel(core * 0.96f + halo * 0.6f);
        glow_[i][2] = channel(core * 0.90f + halo);
    }
    return true;
}

void Galaxy::update(float seconds) {
    if (paused_) return;
    // Bound a long frame so a debugger stop cannot cause a large visual jump.
    const float dt = std::min(0.1f, std::max(0.0f, seconds));
    constexpr float speeds[] = {0.4f, 1.0f, 2.0f};
    angle_ = std::fmod(angle_ + dt * Config::RotationRadiansPerSecond * speeds[speedIndex_], Tau);
    time_ = std::fmod(time_ + dt, Tau / 1.7f);
}

void Galaxy::addLight(int x, int y, float weight, const Particle& star) {
    if (x < 0 || y < 0 || x >= size_ || y >= size_) return;
    uint8_t* pixel = light_.get() + (y * size_ + x) * 3;
    pixel[0] = channel(pixel[0] + star.red * weight);
    pixel[1] = channel(pixel[1] + star.green * weight);
    pixel[2] = channel(pixel[2] + star.blue * weight);
}

void Galaxy::render() {
    if (!light_ || !pixels_ || !particles_) return;
    const float center = (size_ - 1) * 0.5f;
    const float scale = (size_ - 5) * 0.5f;
    const float invScale = 1.0f / scale;
    for (int y = 0; y < size_; ++y) {
        const float dy = (y - center) * invScale;
        for (int x = 0; x < size_; ++x) {
            const float dx = (x - center) * invScale;
            const int index = std::min(511, int((dx * dx + dy * dy) * 511));
            uint8_t* pixel = light_.get() + (y * size_ + x) * 3;
            for (int c = 0; c < 3; ++c) pixel[c] = glow_[index][c];
        }
    }
    const float ca = std::cos(angle_), sa = std::sin(angle_);
    const float ci = std::cos(Config::InclinationRadians), si = std::sin(Config::InclinationRadians);
    const float cp = std::cos(Config::PositionAngleRadians), sp = std::sin(Config::PositionAngleRadians);
    const float twinkleSin = std::sin(time_ * 1.7f);
    const float twinkleCos = std::cos(time_ * 1.7f);
    for (std::size_t i = 0; i < Config::ParticleCount; ++i) {
        const Particle& star = particles_[i];
        const float diskX = star.x * ca - star.y * sa;
        const float diskY = star.x * sa + star.y * ca;
        const float depth = diskY * si + star.z * ci;
        const float perspective = Config::CameraDistance / (Config::CameraDistance - depth);
        const float projectedX = diskX * perspective;
        const float projectedY = (diskY * ci - star.z * si) * perspective;
        // Tilt the disk in 3D, then orient its projected major axis on the screen.
        const float x = center + (projectedX * cp - projectedY * sp) * scale;
        const float y = center + (projectedX * sp + projectedY * cp) * scale;
        const int ix = int(std::floor(x)), iy = int(std::floor(y));
        const float fx = x - ix, fy = y - iy;
        const float twinkle = 0.85f + 0.15f * ((star.phase & 1) ? twinkleSin : twinkleCos);
        // Blur the bilinear footprint too, so diffuse light also moves smoothly.
        const float wx[] = {0.16f * (1 - fx), 0.32f - 0.16f * fx,
                            0.16f + 0.16f * fx, 0.16f * fx};
        const float wy[] = {0.5f * (1 - fy), 1.0f - 0.5f * fy,
                            0.5f + 0.5f * fy, 0.5f * fy};
        for (int dy = 0; dy < 4; ++dy)
            for (int dx = 0; dx < 4; ++dx)
                addLight(ix + dx - 1, iy + dy - 1, wx[dx] * wy[dy], star);
        // Bilinear splats preserve subpixel motion instead of snapping stars to pixels.
        addLight(ix, iy, (1 - fx) * (1 - fy) * twinkle * 1.5f, star);
        addLight(ix + 1, iy, fx * (1 - fy) * twinkle * 1.5f, star);
        addLight(ix, iy + 1, (1 - fx) * fy * twinkle * 1.5f, star);
        addLight(ix + 1, iy + 1, fx * fy * twinkle * 1.5f, star);
        if (i % 13 == 0) {
            addLight(ix - 1, iy, 0.10f, star);
            addLight(ix + 1, iy, 0.10f, star);
            addLight(ix, iy - 1, 0.10f, star);
            addLight(ix, iy + 1, 0.10f, star);
        }
    }
    for (int i = 0; i < size_ * size_; ++i) {
        const uint8_t* rgb = light_.get() + i * 3;
        pixels_[i] = uint16_t(((rgb[0] & 0xF8) << 8) | ((rgb[1] & 0xFC) << 3) | (rgb[2] >> 3));
    }
}
