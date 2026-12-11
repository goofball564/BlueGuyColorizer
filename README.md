# BlueGuy Colorizer

Recolors BlueGuy in real time with a color picker; exports the result as PNG.
C11 + Emscripten for the coloring and PNG work (libspng); plain HTML/CSS and
one small JS file for the UI.

## Usage

Drag the saturation/value square or the hue bar, or type a hex code
(`#RRGGBB`, `RRGGBB`, `#RGB`, `RGB`; Enter applies, Escape reverts).
**Export PNG** downloads the full-resolution 128×112 result as
`<hex>Guy.png` (e.g. `1b97c0Guy.png`), encoded with libspng in C (never via the browser canvas,
so values are exact).
**Copy to Clipboard** puts those same PNG bytes on the clipboard so you can paste
the image straight into a chat like Discord; it only appears where the browser
supports copying images (a secure context, i.e. HTTPS or localhost).

## Layout

```
assets/            BlueGuyGrayscale.png, BlueGuyEyes.png (embedded in the web build)
src/colorize.c     coloring algorithm (pure C, no deps)
src/png_io.c       libspng decode (RGBA8, no gamma/ICC) and encode
src/main.c         wasm interface: bg_colorize (fills the 128x112 RGBA buffer)
                   and bg_png/bg_png_size (encoded PNG for a color); no UI state
web/index.html     page; preview, picker and controls are separate top-level panels
web/style.css      layout and theme
web/app.js         color state (HSV + hex), hex parsing/HSV conversion, canvas
                   drawing, pointer and hex-field input, export
third_party/       vendored libspng v0.7.4
tests/             test_colorize.c (native, vs tests/reference Magick.NET outputs)
                   and test_picker.mjs (node, hex/HSV logic from web/app.js)
```

## Web build

Requires Emscripten (`pacman -S emscripten`; on Arch it lives in
`/usr/lib/emscripten`, added to PATH on next login, or
`export PATH=/usr/lib/emscripten:$PATH`).

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
```

Output in `build-web/`: `index.html`, `style.css`, `app.js`, plus the
Emscripten-generated `blueguy.js` loader and `blueguy.wasm` (assets are embedded). libspng is vendored in `third_party/libspng` (v0.7.4); zlib comes
from Emscripten's port (`-sUSE_ZLIB=1`).

### Serve locally

Wasm won't load from `file://`; serve the folder over HTTP:

```sh
python3 -m http.server 8000 --directory build-web
# open http://localhost:8000/
```

## Native tests

Requires a C compiler, CMake and zlib; the picker test also needs node
(skipped if not found). Both the native and web builds compile the vendored
libspng in `third_party/libspng`, so no system libspng or pkg-config is needed.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`test_colorize` recolors with white, red, green and magenta and requires every
pixel (RGBA) to match `tests/reference/*.png` within ±1. It also checks that a
PNG encode/decode round trip is lossless. `tests/test_picker.mjs` covers hex
parsing and HSV conversion in `web/app.js`.
