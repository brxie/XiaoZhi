# Face preview

This directory renders and compares face designs on a computer. It does not flash firmware or control the physical display. The screenshots in `screenshots/` are generated previews, not photographs of the board.

## What the files do

- `main.c` runs the actual board renderer, `expressive_face.c`, through a simulated 480 × 480 LVGL display. It writes 210 RGB PPM frames at 33 ms intervals, covering idle, listening, happy/speaking, confused, sleepy and idle again. It renders the face only, without the device's status bar or subtitles.
- `lv_conf.h` configures LVGL for the host renderer. `CMakeLists.txt` builds it against the LVGL component downloaded by the firmware build.
- `compare_styles.py` reads those frames and uses Pillow to generate a four-style comparison. The turquoise face comes from LVGL. Robot, anime and pixel art are independently drawn mockups. They are not selectable firmware options.
- `capture_boot.py` resets a connected ESP32 and records serial startup output. It requires `pyserial` and `esptool`; it may capture device identifiers and network information in its log.
- `screenshots/` contains one still for each design, referenced by the main README.

## Render the installed face

First reconstruct and build the firmware as described in the [main README](../README.md). This downloads LVGL into `xiaozhi-esp32/managed_components/lvgl__lvgl`. Install CMake and a C/C++ toolchain, then run from the repository root:

```sh
cmake -S face_preview -B /tmp/xiaozhi-face-preview
cmake --build /tmp/xiaozhi-face-preview
mkdir -p /tmp/xiaozhi-face-frames
/tmp/xiaozhi-face-preview/face_preview /tmp/xiaozhi-face-frames
```

The frames are named `frame-000.ppm` through `frame-209.ppm`. You can open them in an image viewer or use them as input to the comparison script.

## Generate the comparison

Install Pillow in your Python environment and run:

```sh
python -m pip install Pillow
python face_preview/compare_styles.py /tmp/xiaozhi-face-frames
```

The script currently expects the macOS Arial Bold font at `/System/Library/Fonts/Supplemental/Arial Bold.ttf`. It writes a still and animated GIFs to `outputs/face-preview/style/`, which is ignored by Git. The mockup mouth animation is illustrative. The installed face also uses simulated speaking motion rather than phoneme-based lip sync.
