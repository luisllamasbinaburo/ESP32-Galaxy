// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>

namespace Config {
constexpr std::size_t ParticleCount = 3200;
constexpr int SpiralArms = 4;
constexpr float SpiralTurns = 0.85f;
constexpr float ArmScatter = 0.17f;
constexpr float InclinationRadians = 0.72f;
constexpr float PositionAngleRadians = -0.30f;
constexpr float CameraDistance = 3.8f;
constexpr float DiskThickness = 0.035f;
constexpr int MaxRenderSize = 160;
constexpr uint32_t FrameIntervalMs = 33;
constexpr float RotationRadiansPerSecond = -0.24f;
constexpr uint8_t Brightness = 180;
constexpr uint32_t Seed = 0x6A1A7u;
static_assert(ParticleCount > 0 && SpiralArms > 0, "Use a positive particle and arm count");
static_assert(MaxRenderSize >= 16 && Seed != 0, "Use a viewport >= 16 and a nonzero seed");
static_assert(CameraDistance > 2.0f && DiskThickness >= 0.0f && DiskThickness < 0.2f,
              "Keep the camera outside the galaxy and use a thin disk");
}
