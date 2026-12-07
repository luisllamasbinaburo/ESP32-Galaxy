# ESP32-Galaxy

A luminous rotating spiral galaxy for an ESP32 with an M5Stack display.

<p align="center">
  <img src="docs/images/demo.gif" width="326" alt="Simulated M5StickC Plus displaying a rotating spiral galaxy">
</p>

![ESP32](https://img.shields.io/badge/platform-ESP32-blue)
![Arduino](https://img.shields.io/badge/framework-Arduino-00979D)
![M5Unified](https://img.shields.io/badge/display-M5Unified-orange)
![License](https://img.shields.io/badge/sketch-Apache--2.0-green)

A grand-design spiral galaxy turns slowly on a 135 × 240 screen: a warm, glowing
bulge, two blue-white arms edged by dark dust lanes, pink star-forming knots and a
faint field of background stars. Every frame is rendered on the ESP32 from about
3,000 particles; there are no stored frames, network or external sensors.

## Features

- Five star populations: warm bulge, old disk, young blue arms, pink nebulae and absorbing dust.
- Logarithmic spiral arms, like those of real spiral galaxies.
- A soft half-resolution glow layer under sharp, subpixel-accurate stars.
- Exponential tone mapping: dense regions roll off to white instead of clipping.
- An inclined disk with perspective, a little thickness and subtle twinkling.
- Integer-only per-pixel work, so the extra detail costs no more CPU than a plain particle splat.
- Pause/resume and three rotation speeds.
- A centered viewport sized from the display, capped to limit RAM use.
- A desktop simulator that builds the real sketch and generates the images above.

## How it works

At boot the renderer places particles with a fixed seed, so every start shows the
same galaxy. Each particle belongs to one population with its own color and spread:

| Population | Share | Placement |
| --- | --- | --- |
| Bulge | 18% | Exponential radius, round and thick, warm yellow |
| Disk | 30% | Exponential disk that loosely follows the arms |
| Arms | 47% | Logarithmic spirals, `angle = armOffset + winding * ln(r / r0)`, blue-white |
| Nebulae | 5% | Small clumps along the arms, pink |
| Dust | extra 420 | Inner edge of each arm; subtracts light, more in blue |

Each frame rotates the disk, tilts it by about 41 degrees and applies perspective.
Then the light is drawn in two layers:

1. **Sharp stars**: each star shares its light between its four nearest pixels
   (bilinear splat in 8-bit fixed point). Slow motion stays smooth even on a
   135-pixel-wide display.
2. **Haze**: every particle also adds light to a half-resolution grid that starts
   with the analytic glow of the bulge and the disk. Dust subtracts from it, which
   draws the dark lanes. The grid is blurred with a `[1 2 1]` filter and upsampled.

Both layers are added in 16-bit channels and passed through an exponential tone
curve (`1 - exp(-light)`), so overlapping stars and the core saturate gradually
towards white. The result is packed to RGB565 in place and pushed to the display.

<p align="center">
  <img src="docs/images/galaxy.png" width="270" alt="Detail of the procedurally rendered spiral galaxy">
</p>

This is a visual effect, not a gravitational simulation. The arms rotate as a
single pattern to preserve their shape. The renderer uses about 167 KiB of heap
at 135 × 135, or 222 KiB at its 160 × 160 cap, excluding display/library overhead.
No buffer is larger than 36 KiB at 135 × 135, which keeps the allocations easy to
fit in the fragmented ESP32 heap.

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
| `StarCount` | `2600` | Number of stars; higher values increase density and CPU/RAM use |
| `DustCount` | `420` | Number of dust particles that darken the inner edge of the arms |
| `SpiralArms` | `2` | Number of spiral arms; use a positive value |
| `SpiralWinding` | `1.8` | Radians of arm angle per e-fold of radius; higher winds the arms tighter |
| `ArmScatter` | `0.22` | Angular spread around each arm |
| `InclinationRadians` | `0.72` | Disk tilt; use `0` for a face-on view |
| `PositionAngleRadians` | `-0.30` | Orientation of the projected disk |
| `CameraDistance` | `3.8` | Perspective strength; keep above `2` |
| `DiskThickness` | `0.035` | Vertical star spread |
| `Exposure` | `1.0` | Overall light level before tone mapping |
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
