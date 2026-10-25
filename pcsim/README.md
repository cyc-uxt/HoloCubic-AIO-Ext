# HoloCubic DeepSeek — LVGL 8.3 PC simulator

Host-side (Windows) harness that compiles and runs the **real** firmware GUI
(`src/app/deepseek/deepseek_gui.c` + `font_zh18/24/40.c`) against LVGL 8.3.3
with SDL2, feeds it a representative `DeepSeekState`, and saves one 240x240 PNG
per page.

Nothing under `src/` is modified. All harness code lives in `pcsim/`; the
screenshots go to `docs/pcsim/`.

## Files

| Path | Purpose |
| --- | --- |
| `pcsim/lv_conf.h` | LVGL config: `LV_COLOR_DEPTH 32`, Montserrat 14/20/24/48, no custom tick (uses `lv_tick_inc`), no Arduino includes |
| `pcsim/main.c` | LVGL display driver + SDL2 240x240 surface, flush callback, tick loop, page capture |
| `pcsim/png_write.c/.h` | Minimal RGBA PNG writer on top of zlib |
| `pcsim/ds_state_stub.c/.h` | Representative `DeepSeekState` (balance 11.78 CNY, today 3.38 CNY / 79.5M tokens / 143 calls, 99.6 % cache hit, peak, 46 s, rates 0.02/1/4, `deepseek-flash`) |
| `pcsim/CMakeLists.txt` | Globs all 185 LVGL `src/**/*.c` files, links the firmware GUI + fonts + harness |
| `pcsim/build.ps1` | Configure + build with CMake "MinGW Makefiles" |
| `pcsim/run.ps1` | Headless run (`SDL_VIDEODRIVER=dummy`, software renderer) and PNG export |

## Toolchain (already present on this machine)

- GCC: `E:\MSYS2\mingw64\bin\gcc.exe` (GCC 15.2.0, MinGW-w64)
- SDL2: `E:\MSYS2\mingw64` (SDL 2.32.8, `libSDL2.dll.a`, `SDL2.dll`)
- zlib: `E:\MSYS2\mingw64\lib\libz.a` (static, so no extra DLL)
- CMake: `E:\cmake-4.2\bin\cmake.exe`
- make: `E:\mingw64\bin\mingw32-make.exe`
- LVGL: `lib\lvgl-v8.3` (v8.3.3)

## Build

```powershell
powershell -ExecutionPolicy Bypass -File pcsim\build.ps1
```

Equivalent manual commands:

```powershell
cmake -S pcsim -B pcsim\build -G "MinGW Makefiles" --fresh `
      "-DCMAKE_C_COMPILER=E:/MSYS2/mingw64/bin/gcc.exe" `
      "-DCMAKE_MAKE_PROGRAM=E:/mingw64/bin/mingw32-make.exe" `
      "-DCMAKE_BUILD_TYPE=Release"
cmake --build pcsim\build -j 8
```

> PowerShell note: the `-D...=...` values must be quoted. Unquoted
> `-DCMAKE_C_COMPILER=$gcc` is passed through literally as `"$gcc"` (parameter
> token, no expansion), which makes CMake report
> `The C compiler identification is unknown`.

## Run / capture

```powershell
powershell -ExecutionPolicy Bypass -File pcsim\run.ps1
```

This runs headless:

```
set PATH=E:\MSYS2\mingw64\bin;%PATH%
set SDL_VIDEODRIVER=dummy
set SDL_RENDER_DRIVER=software
pcsim\build\pcsim.exe E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\docs\pcsim
```

`run.ps1` copies `SDL2.dll` next to `pcsim.exe`; no PATH is needed at run time
other than for the compile step.

To run with a real window (still hidden by default in code):

```powershell
powershell -ExecutionPolicy Bypass -File pcsim\run.ps1 -Windowed
```

## Rendering path

1. `lv_init()` + `lv_disp_drv_register()` with a static 240x240 `lv_color_t`
   buffer and `full_refresh = 1`, so every refresh repaints all 240x240 pixels.
2. `deepseek_gui_init()` / `deepseek_gui_load()` /
   `deepseek_gui_update(&state, true, "192.168.1.4")`.
3. For each page: `deepseek_gui_set_page()`, invalidate the active screen, pump
   `lv_tick_inc()` / `lv_timer_handler()`, `lv_refr_now()`.
4. `disp_flush_cb` copies each flushed area into a canonical ARGB8888 frame
   buffer (`g_fb`).
5. The frame buffer is uploaded to a streaming SDL texture,
   `SDL_RenderClear` + `SDL_RenderCopy`, then read back with
   `SDL_RenderReadPixels(..., SDL_PIXELFORMAT_ARGB8888, ...)` and encoded as
   RGBA PNG.

If SDL or `SDL_RenderReadPixels` is unavailable, the harness falls back to
writing the LVGL frame buffer directly, so PNGs are still produced.

## Output

- `docs/pcsim/page0.png` — balance page
- `docs/pcsim/page1.png` — today's cost page
- `docs/pcsim/page2.png` — cache hit page
- `docs/pcsim/page3.png` — billing window page

All four are exactly **240x240**, 32-bit RGBA PNG.

## Notes / limitations

- Only the four page renderings are exercised; there is no touch/keyboard input
  device, so gestures (`deepseek_gui_ball`), `set_zoom`, and HUD show/hide are
  not simulated.
- The animation engine is ticked manually; no animation is needed for the
  screenshots.
- The GUI uses the firmware's own `font_zh18/24/40.c`; the harness does not
  regenerate fonts.
- `LV_COLOR_DEPTH` is 32 in the host build (firmware uses 16); all colours and
  geometry otherwise match the firmware source.
- Page 2 is rendered from the current firmware source, whose four token metrics
  are inline labels at y=124/152 plus a `总计` line at y=180. This layout no
  longer collides with the 216x8 progress bar at y=112.
