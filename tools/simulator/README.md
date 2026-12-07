# Galaxy desktop simulator

Runs the actual `Galaxy.ino` and `Galaxy.cpp` with a small Arduino/M5Unified shim.
No ESP32, display or Arduino libraries are required on the desktop.

## Build and regenerate

Requires CMake 3.16+, a C++17 compiler (Visual Studio 2022 on Windows),
and optionally ImageMagick for smaller images.

Run from the repository root in PowerShell:

```powershell
./tools/simulator/make_images.ps1
```

Or run each step yourself:

```sh
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
ctest --test-dir tools/simulator/build -C Release --output-on-failure
```

Windows:

```powershell
./tools/simulator/build/Release/galaxy_sim.exe docs/images
```

Linux/macOS:

```sh
./tools/simulator/build/galaxy_sim docs/images
```

`make_images.sh` automates building and image generation on a shell with CMake.
The output directory can be passed as the first argument to `galaxy_sim`.

## Output

| File | Contents |
| --- | --- |
| `demo.gif` | Six seconds of rotation, 120 frames at 20 fps, in a drawn device frame |
| `device.png` | A frame of the same simulated display |
| `galaxy.png` | Detail of the rendered galaxy |

Images are deterministic. The frame around the display is an illustration,
not a photograph. The GIF restarts after six seconds; the firmware rotates continuously.
The simulated frame rate does not measure ESP32 performance.

## Checks

`galaxy_sim --check` checks dimensions, reproducible seeds, changing frames,
pause/resume, the speed cycle, and A/B button edges through the actual sketch.
The renderer is exercised at 80, 135 and 160 pixels.

`galaxy_sim --bench` times `render()` at 135 × 135 on the desktop. The absolute
number says nothing about the ESP32, but it is a quick way to compare two
versions of the renderer before flashing.

## How it works

- Simulated time advances in 50 ms steps and the real sketch draws RGB565 pixels.
- A median-cut palette built from all recorded frames fits the GIF's 256 color limit.
- The fake display captures the same `pushImage` calls used on the ESP32.
- The GIF and PNG helpers and Arduino/M5 shims are adapted from Luis Llamas's
  ESP32-BrickBreaker project. This simulator is covered by [AGPL-3.0](LICENSE).
  The font in `fake/glcdfont.h` retains its Adafruit BSD notice.
