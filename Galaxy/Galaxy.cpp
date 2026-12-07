// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Galaxy.h"
#include <algorithm>
#include <cmath>
#include <new>

namespace {
constexpr float Tau = 6.28318530718f;
constexpr float Unit = 16384.0f;
constexpr float InvUnit = 1.0f / Unit;
// Leave room for the near side of the disk, which perspective makes larger.
constexpr float ViewMargin = 1.12f;
// Glow lookup tables cover squared radii up to GlowRange.
constexpr float GlowRange = 1.44f;
constexpr int NebulaClumps = 48;

// Gain of each population in the sharp star layer and in the soft haze layer (0..256).
constexpr int SharpGain[] = {70, 120, 256, 130, 0};
constexpr int HazeGain[] = {150, 80, 100, 170, 256};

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
    // Sum of three uniforms: a bounded, roughly normal value with unit deviation.
    return (uniform(state) + uniform(state) + uniform(state) - 1.5f) * 2.0f;
}
float exponential(uint32_t& state, float scale) {
    return -scale * std::log(1.0f - uniform(state) * 0.999f);
}
uint8_t channel(float value) {
    return static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, value)));
}
int16_t fixed(float value) {
    return static_cast<int16_t>(std::lround(std::min(1.99f, std::max(-1.99f, value)) * Unit));
}
// Logarithmic spiral: real galaxy arms keep a roughly constant pitch angle.
float armAngle(int arm, float radius) {
    return Tau * arm / Config::SpiralArms + Config::SpiralWinding * std::log(radius / 0.1f);
}
uint16_t clamp16(float value) {
    return static_cast<uint16_t>(std::min(4000.0f, std::max(0.0f, value)));
}
}

bool Galaxy::begin(int size) {
    if (size < 16 || size > Config::MaxRenderSize) return false;
    size_ = size;
    hazeWidth_ = size / 2 + 3;
    const std::size_t count = std::size_t(size) * size;
    const std::size_t hazeCount = std::size_t(hazeWidth_) * hazeWidth_ * 3;
    particles_.reset(new (std::nothrow) Particle[Config::StarCount + Config::DustCount]);
    red_.reset(new (std::nothrow) uint16_t[count]);
    green_.reset(new (std::nothrow) uint16_t[count]);
    blue_.reset(new (std::nothrow) uint16_t[count]);
    haze_.reset(new (std::nothrow) uint16_t[hazeCount]);
    rows_.reset(new (std::nothrow) uint16_t[std::size_t(size) * 6]);
    if (!particles_ || !red_ || !green_ || !blue_ || !haze_ || !rows_) return false;
    angle_ = time_ = 0.0f;
    speedIndex_ = 1;
    paused_ = false;

    uint32_t rng = Config::Seed;
    float clumpX[NebulaClumps], clumpY[NebulaClumps];
    for (int c = 0; c < NebulaClumps; ++c) {
        const float radius = 0.22f + 0.72f * uniform(rng);
        const float theta = armAngle(c % Config::SpiralArms, radius) + scatter(rng) * Config::ArmScatter * 0.4f;
        clumpX[c] = std::cos(theta) * radius;
        clumpY[c] = std::sin(theta) * radius;
    }
    const std::size_t total = Config::StarCount + Config::DustCount;
    for (std::size_t i = 0; i < total; ++i) {
        Particle& p = particles_[i];
        const float pick = float(i) / Config::StarCount;
        const int arm = int(nextRandom(rng) % Config::SpiralArms);
        float x, y, z, r, g, b;
        Kind kind;
        if (i >= Config::StarCount) {
            // Dust lanes sit on the inner, concave edge of each arm and absorb blue light most.
            kind = Dust;
            const float radius = 0.16f + 0.8f * uniform(rng);
            const float theta = armAngle(arm, radius) + 0.24f + scatter(rng) * 0.09f;
            x = std::cos(theta) * radius;
            y = std::sin(theta) * radius;
            z = scatter(rng) * Config::DiskThickness * 0.5f;
            const float amount = 0.55f + 0.45f * uniform(rng);
            r = 60 * amount; g = 80 * amount; b = 110 * amount;
        } else if (pick < 0.18f) {
            // Old, warm stars in a rounder central bulge.
            kind = Bulge;
            const float radius = std::min(0.45f, exponential(rng, 0.09f));
            const float theta = uniform(rng) * Tau;
            x = std::cos(theta) * radius;
            y = std::sin(theta) * radius;
            z = scatter(rng) * 0.45f * radius;
            const float bright = 0.35f + 0.45f * uniform(rng);
            r = 255 * bright; g = 196 * bright; b = 128 * bright;
        } else if (pick < 0.48f) {
            // An exponential disk that only loosely follows the arms fills the gaps.
            kind = Disk;
            const float radius = 0.06f + std::min(1.0f, exponential(rng, 0.30f));
            const float theta = armAngle(arm, radius) + scatter(rng) * 0.9f;
            x = std::cos(theta) * radius;
            y = std::sin(theta) * radius;
            z = scatter(rng) * Config::DiskThickness;
            const float bright = 0.30f + 0.40f * uniform(rng);
            r = 255 * bright; g = 228 * bright; b = 200 * bright;
        } else if (pick < 0.95f) {
            // Young blue-white stars trace the arms; the spread grows with radius.
            kind = Arm;
            const float radius = 0.12f + 0.9f * std::pow(uniform(rng), 0.8f);
            const float theta = armAngle(arm, radius)
                              + scatter(rng) * Config::ArmScatter * (0.5f + 0.5f * radius);
            x = std::cos(theta) * radius;
            y = std::sin(theta) * radius;
            z = scatter(rng) * Config::DiskThickness * (1.0f - 0.5f * radius);
            const float bright = 0.5f + 0.5f * uniform(rng);
            const bool white = uniform(rng) < 0.3f;
            r = (white ? 235 : 165) * bright; g = (white ? 240 : 195) * bright; b = 255 * bright;
        } else {
            // Pink star-forming regions: small clumps along the arms.
            kind = Nebula;
            const int clump = int(nextRandom(rng) % NebulaClumps);
            x = clumpX[clump] + scatter(rng) * 0.014f;
            y = clumpY[clump] + scatter(rng) * 0.014f;
            z = scatter(rng) * Config::DiskThickness * 0.5f;
            const float bright = 0.7f + 0.3f * uniform(rng);
            r = 255 * bright; g = 80 * bright; b = 165 * bright;
        }
        p.x = fixed(x);
        p.y = fixed(y);
        p.z = fixed(z);
        p.red = channel(r);
        p.green = channel(g);
        p.blue = channel(b);
        p.kind = uint8_t(kind | (nextRandom(rng) & 0x80));
    }

    skyCount_ = std::min(MaxSkyStars, int(count / 300));
    for (int i = 0; i < skyCount_; ++i) {
        sky_[i].index = uint16_t(nextRandom(rng) % count);
        sky_[i].level = uint8_t(25 + nextRandom(rng) % 70);
        sky_[i].tint = uint8_t(nextRandom(rng) % 3);
    }

    // Light levels use 256 for one fully lit star; the tone curve maps them to 0..255.
    for (int i = 0; i < GlowSize; ++i) {
        const float r2 = GlowRange * i / (GlowSize - 1);
        const float bulge = Config::Exposure * (520.0f * std::exp(-r2 / 0.012f) + 110.0f * std::exp(-r2 / 0.07f));
        const float disk = Config::Exposure * 80.0f * std::exp(-std::sqrt(r2) / 0.33f);
        bulgeGlow_[i][0] = clamp16(bulge);
        bulgeGlow_[i][1] = clamp16(bulge * 0.80f);
        bulgeGlow_[i][2] = clamp16(bulge * 0.56f);
        diskGlow_[i][0] = clamp16(disk * 0.75f);
        diskGlow_[i][1] = clamp16(disk * 0.82f);
        diskGlow_[i][2] = clamp16(disk);
    }
    // Exponential tone mapping: dense areas roll off to white instead of clipping flat.
    for (int i = 0; i < ToneSize; ++i) {
        const float light = i * 4.0f * Config::Exposure;
        tone_[i] = channel(255.0f * std::pow(1.0f - std::exp(-light / 280.0f), 0.85f) + 0.5f);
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

// The bulge and disk glow are rotationally symmetric, so they are computed directly
// on the half-resolution haze grid instead of being drawn with particles.
void Galaxy::fillHaze() {
    const float center = (size_ - 1) * 0.5f;
    const float invScale = ViewMargin / center;
    const float ci = std::cos(Config::InclinationRadians);
    const float cp = std::cos(Config::PositionAngleRadians), sp = std::sin(Config::PositionAngleRadians);
    const float invDisk = 1.0f / ci;
    const float invBulge = 1.0f / std::max(ci, 0.8f);
    const float toIndex = (GlowSize - 1) / GlowRange;
    uint16_t* cell = haze_.get();
    for (int row = 0; row < hazeWidth_; ++row) {
        const float dy = (2 * (row - 1) - center) * invScale;
        const float dx0 = (-2 - center) * invScale;
        float u = dx0 * cp + dy * sp, v = -dx0 * sp + dy * cp;
        const float du = 2 * invScale * cp, dv = -2 * invScale * sp;
        for (int col = 0; col < hazeWidth_; ++col, cell += 3, u += du, v += dv) {
            const float vd = v * invDisk, vb = v * invBulge;
            const int disk = std::min(GlowSize - 1, int((u * u + vd * vd) * toIndex));
            const int bulge = std::min(GlowSize - 1, int((u * u + vb * vb) * toIndex));
            for (int c = 0; c < 3; ++c) cell[c] = uint16_t(diskGlow_[disk][c] + bulgeGlow_[bulge][c]);
        }
    }
}

// Separable [1 2 1] blur; the outer border cells are never displayed.
void Galaxy::blurHaze() {
    const int stride = hazeWidth_ * 3;
    for (int row = 0; row < hazeWidth_; ++row) {
        uint16_t* line = haze_.get() + row * stride;
        for (int c = 0; c < 3; ++c) {
            int previous = line[c];
            for (int col = 1; col < hazeWidth_ - 1; ++col) {
                uint16_t& value = line[col * 3 + c];
                const int current = value;
                value = uint16_t((previous + 2 * current + line[(col + 1) * 3 + c]) >> 2);
                previous = current;
            }
        }
    }
    for (int col = 0; col < stride; ++col) {
        uint16_t* column = haze_.get() + col;
        int previous = column[0];
        for (int row = 1; row < hazeWidth_ - 1; ++row) {
            uint16_t& value = column[row * stride];
            const int current = value;
            value = uint16_t((previous + 2 * current + column[(row + 1) * stride]) >> 2);
            previous = current;
        }
    }
}

// Linear 2x upsampling of one haze row: even pixels hit a cell, odd pixels average two.
void Galaxy::upsampleHaze(int row, uint16_t* out) const {
    const uint16_t* line = haze_.get() + row * hazeWidth_ * 3;
    for (int x = 0; x < size_; ++x, out += 3) {
        const uint16_t* cell = line + ((x >> 1) + 1) * 3;
        if (x & 1) {
            for (int c = 0; c < 3; ++c) out[c] = uint16_t((cell[c] + cell[c + 3]) >> 1);
        } else {
            for (int c = 0; c < 3; ++c) out[c] = cell[c];
        }
    }
}

void Galaxy::render() {
    if (!particles_ || !red_ || !haze_) return;
    const int count = size_ * size_;
    std::fill_n(red_.get(), count, uint16_t(0));
    std::fill_n(green_.get(), count, uint16_t(0));
    std::fill_n(blue_.get(), count, uint16_t(0));
    for (int i = 0; i < skyCount_; ++i) {
        const SkyStar& star = sky_[i];
        const int level = star.level;
        red_[star.index] += uint16_t(star.tint == 1 ? level * 3 / 4 : level);
        green_[star.index] += uint16_t(star.tint == 0 ? level : level * 7 / 8);
        blue_[star.index] += uint16_t(star.tint == 2 ? level * 3 / 4 : level);
    }
    fillHaze();

    const float center = (size_ - 1) * 0.5f;
    const float scale = center / ViewMargin;
    const float limit = float(size_ - 1);
    const float ca = std::cos(angle_), sa = std::sin(angle_);
    const float ci = std::cos(Config::InclinationRadians), si = std::sin(Config::InclinationRadians);
    const float cp = std::cos(Config::PositionAngleRadians) * scale;
    const float sp = std::sin(Config::PositionAngleRadians) * scale;
    const int twinkle[] = {int(256 * (0.82f + 0.18f * std::sin(time_ * 1.7f))),
                           int(256 * (0.82f + 0.18f * std::cos(time_ * 1.7f)))};
    const int hazeStride = hazeWidth_;
    const std::size_t total = Config::StarCount + Config::DustCount;
    uint16_t* const haze = haze_.get();

    for (std::size_t i = 0; i < total; ++i) {
        const Particle& p = particles_[i];
        const float px = p.x * InvUnit, py = p.y * InvUnit, pz = p.z * InvUnit;
        const float diskX = px * ca - py * sa;
        const float diskY = px * sa + py * ca;
        const float depth = diskY * si + pz * ci;
        const float perspective = Config::CameraDistance / (Config::CameraDistance - depth);
        const float projectedX = diskX * perspective;
        const float projectedY = (diskY * ci - pz * si) * perspective;
        // Tilt the disk in 3D, then orient its projected major axis on the screen.
        const float x = center + projectedX * cp - projectedY * sp;
        const float y = center + projectedX * sp + projectedY * cp;
        if (!(x >= 0.0f && y >= 0.0f && x < limit && y < limit)) continue;
        const int kind = p.kind & 0x7F;

        // Bilinear splats in 8-bit fixed point keep subpixel motion smooth.
        const int sharp = (SharpGain[kind] * twinkle[p.kind >> 7]) >> 8;
        if (sharp) {
            const int xi = int(x * 256.0f), yi = int(y * 256.0f);
            const int fx = xi & 255, fy = yi & 255;
            const int index = (yi >> 8) * size_ + (xi >> 8);
            const int w11 = fx * fy, w10 = (fx << 8) - w11, w01 = (fy << 8) - w11;
            const int weights[] = {65536 - w10 - w01 - w11, w10, w01, w11};
            const int offsets[] = {index, index + 1, index + size_, index + size_ + 1};
            for (int k = 0; k < 4; ++k) {
                const int w = (weights[k] * sharp) >> 16;
                red_[offsets[k]] += uint16_t((p.red * w) >> 8);
                green_[offsets[k]] += uint16_t((p.green * w) >> 8);
                blue_[offsets[k]] += uint16_t((p.blue * w) >> 8);
            }
        }

        const int hx = int((x * 0.5f + 1.0f) * 256.0f), hy = int((y * 0.5f + 1.0f) * 256.0f);
        const int fx = hx & 255, fy = hy & 255;
        const int cell = ((hy >> 8) * hazeStride + (hx >> 8)) * 3;
        const int w11 = fx * fy, w10 = (fx << 8) - w11, w01 = (fy << 8) - w11;
        const int weights[] = {65536 - w10 - w01 - w11, w10, w01, w11};
        const int offsets[] = {cell, cell + 3, cell + hazeStride * 3, cell + hazeStride * 3 + 3};
        const int gain = HazeGain[kind];
        if (kind == Dust) {
            for (int k = 0; k < 4; ++k) {
                const int w = (weights[k] * gain) >> 16;
                uint16_t* h = haze + offsets[k];
                h[0] = uint16_t(std::max(0, h[0] - ((p.red * w) >> 6)));
                h[1] = uint16_t(std::max(0, h[1] - ((p.green * w) >> 6)));
                h[2] = uint16_t(std::max(0, h[2] - ((p.blue * w) >> 6)));
            }
        } else {
            for (int k = 0; k < 4; ++k) {
                const int w = (weights[k] * gain) >> 16;
                uint16_t* h = haze + offsets[k];
                h[0] += uint16_t((p.red * w) >> 8);
                h[1] += uint16_t((p.green * w) >> 8);
                h[2] += uint16_t((p.blue * w) >> 8);
            }
        }
    }
    blurHaze();

    // Add the upsampled haze to the stars, tone map, and pack RGB565 in place.
    uint16_t* above = rows_.get();
    uint16_t* below = rows_.get() + size_ * 3;
    upsampleHaze(1, above);
    for (int y = 0; y < size_; ++y) {
        const bool odd = y & 1;
        if (odd) upsampleHaze(y / 2 + 2, below);
        const int start = y * size_;
        for (int x = 0; x < size_; ++x) {
            const int i = start + x, h = x * 3;
            int r = red_[i], g = green_[i], b = blue_[i];
            if (odd) {
                r += (above[h] + below[h]) >> 1;
                g += (above[h + 1] + below[h + 1]) >> 1;
                b += (above[h + 2] + below[h + 2]) >> 1;
            } else {
                r += above[h]; g += above[h + 1]; b += above[h + 2];
            }
            const int tr = tone_[std::min(ToneSize - 1, r >> 2)];
            const int tg = tone_[std::min(ToneSize - 1, g >> 2)];
            const int tb = tone_[std::min(ToneSize - 1, b >> 2)];
            red_[i] = uint16_t(((tr & 0xF8) << 8) | ((tg & 0xFC) << 3) | (tb >> 3));
        }
        if (odd) std::swap(above, below);
    }
}
