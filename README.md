# ESP32-Galaxy

A luminous rotating spiral galaxy for an ESP32 with an M5Stack display.

<p align="center">
  <img src="docs/images/demo.gif" width="326" alt="Simulated M5StickC Plus displaying a rotating spiral galaxy">
</p>

![ESP32](https://img.shields.io/badge/platform-ESP32-blue)
![Arduino](https://img.shields.io/badge/framework-Arduino-00979D)
![M5Unified](https://img.shields.io/badge/display-M5Unified-orange)
![License](https://img.shields.io/badge/sketch-Apache--2.0-green)

Thousands of stars form four sweeping arms around a bright core. Cool blue stars,
white clusters and pink knots rotate together against a black sky. The animation
is generated on the ESP32; it uses no stored frames, network or external sensors.

## Features

- 3,200 particles with smooth subpixel motion and additive light.
- Four spiral arms, scattered halo stars and a warm white core.
- An inclined disk with perspective, a little thickness and subtle twinkling.
- Pause/resume and three rotation speeds.
- A centered viewport sized from the display, capped to limit RAM use.
- A desktop simulator that builds the real sketch and generates the images above.

## How it works

The renderer places particles along four Archimedean spirals:
`angle = armOffset + 2*pi*turns*radius + scatter`. A small fraction of particles
are spread between the arms. The positions and colors are generated once using
a fixed seed, so every boot starts with the same galaxy.

Each frame rotates the precomputed positions in the galaxy plane, then tilts the
3D disk by about 41 degrees. Perspective makes the near side slightly larger;
a small vertical spread gives the disk thickness. The projected major axis is
angled across the display. A star shares its light between its four nearest
pixels. This bilinear splat makes slow
movement smooth even on the 135-pixel-wide StickC Plus display. Additive color
accumulation produces bright overlapping clusters. A radial lookup table adds
the glowing core, then the image is converted to RGB565 for the display.

<p align="center">
  <img src="docs/images/galaxy.png" width="270" alt="Detail of the procedurally rendered spiral galaxy">
</p>

This is a visual effect, not a gravitational simulation. The arms rotate as a
single pattern to preserve their shape. The renderer uses about 141 KiB of heap
at 135 × 135, or 177 KiB at its 160 × 160 cap, excluding display/library overhead.

## Hardware

| Device | Status |
| --- | --- |
| M5StickC Plus | 🟡 Compiles with ESP32 core 4.0.0; not tested on hardware |

The built-in display and buttons are sufficient. No wiring is needed.
The layout reads the actual display dimensions through M5Unified. Other boards
are not claimed as verified targets.

## Controls

| Input | Action |
| --- | --- |
| Button A | Pause or resume rotation and twinkling |
| Button B | Cycle normal → fast → slow → normal |
| Reset | Restart with the same seed at normal speed |

## Getting started with Arduino IDE

1. Add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` to
   **File → Preferences → Additional boards manager URLs**.
2. Install **esp32 by Espressif Systems** in Boards Manager. The local toolchain
   used for verification is **4.0.0**.
3. Install **M5Unified 0.3.1** and **M5GFX 0.3.1** through Library Manager.
   These are the versions used for verification; earlier versions are not checked.
4. Select **Tools → Board → esp32 → M5StickCPlus**, then select the device port.
5. Open [`Galaxy/Galaxy.ino`](Galaxy/Galaxy.ino) and upload it.

To compile with Arduino CLI from the repository root:

```sh
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus Galaxy
```

Hardware performance, button behavior and available heap still need a real-device check.

## Configuration

Edit [`Galaxy/Config.h`](Galaxy/Config.h), then rebuild:

| Constant | Default | Effect |
| --- | --- | --- |
| `ParticleCount` | `3200` | Number of stars; higher values increase density and CPU/RAM use |
| `SpiralArms` | `4` | Number of spiral arms; use a positive value |
| `SpiralTurns` | `0.85` | Winding of each arm |
| `ArmScatter` | `0.17` | Angular spread around each arm |
| `InclinationRadians` | `0.72` | Disk tilt; use `0` for a face-on view |
| `PositionAngleRadians` | `-0.30` | Orientation of the projected disk |
| `CameraDistance` | `3.8` | Perspective strength; keep above `2` |
| `DiskThickness` | `0.035` | Vertical star spread |
| `MaxRenderSize` | `160` | Maximum square viewport size; higher values use more RAM |
| `FrameIntervalMs` | `33` | Minimum time between frames; actual rate depends on hardware |
| `RotationRadiansPerSecond` | `-0.24` | Signed rotation speed; change the sign to reverse direction. One revolution takes about 26 seconds |
| `Brightness` | `180` | Display brightness, from 0 to 255 |
| `Seed` | `0x6A1A7` | Reproducible particle arrangement |

## Simulator

With CMake, a C++17 compiler and optionally ImageMagick on your PATH:

```powershell
./tools/simulator/make_images.ps1
```

See [simulator instructions](tools/simulator/README.md) for individual build steps
and Linux/macOS commands. The GIF is a recording of the same renderer at a
simulated 20 fps, not a video of hardware. Its six-second loop restarts before
a complete revolution.

## Project structure

```text
Galaxy/                  Arduino sketch, configuration and portable renderer
tools/simulator/         Desktop display shim, image export and checks
docs/images/             Generated GIF and PNG previews
```

## License

The firmware in `Galaxy/` is licensed under [Apache-2.0](LICENSE).
The desktop simulator reuses helpers from ESP32-BrickBreaker and is licensed
under [AGPL-3.0](tools/simulator/LICENSE); the bundled font retains its BSD notice.

Made by [Luis Llamas](https://www.luisllamas.es).
