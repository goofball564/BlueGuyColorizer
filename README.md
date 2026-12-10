# BlueGuy Colorizer

Recolors BlueGuy in real time with a color picker; exports the result as PNG.
C11 + Emscripten, Clay layout, libspng for all PNG decode/encode.

## Usage

Drag the saturation/value square or the hue bar, or type a hex code
(`#RRGGBB`, `RRGGBB`, `#RGB`, `RGB`; Enter applies, Escape reverts).
**Export PNG** downloads the full-resolution 128×112 result as
`blueguy_<hex>.png`, encoded with libspng in C (never via the browser canvas,
so values are exact).

## Layout

```
assets/            BlueGuyGrayscale.png, BlueGuyEyes.png (embedded in the web build)
src/colorize.c     coloring algorithm (pure C, no deps)
src/picker.c       hex parsing, HSV <-> RGB (pure C, no deps)
src/png_io.c       libspng decode (RGBA8, no gamma/ICC) and encode
src/main.c         web entry: color state, pointer input, hex bridge, main loop
src/ui.c           Clay layout + Canvas2D renderer (render commands -> glue.js)
web/glue.js        all JS glue (linked via --js-library): drawing, measureText,
                   pointer events, hex <input>
web/index.html     page shell + hex input styling
third_party/       vendored libspng v0.7.4 and Clay v0.14
tests/             native tests; tests/reference holds Magick.NET outputs
```

## Web build

Requires Emscripten (`pacman -S emscripten`; on Arch it lives in
`/usr/lib/emscripten`, added to PATH on next login, or
`export PATH=/usr/lib/emscripten:$PATH`).

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
```

Output in `build-web/`: `index.html`, `blueguy.js`, `blueguy.wasm` (assets are
embedded). libspng is vendored in `third_party/libspng` (v0.7.4); zlib comes
from Emscripten's port (`-sUSE_ZLIB=1`).

### Serve locally

Wasm won't load from `file://`; serve the folder over HTTP:

```sh
python3 -m http.server 8000 --directory build-web
# open http://localhost:8000/
```

## Native tests

Requires a C compiler, CMake, pkg-config and libspng (`pacman -S libspng`).

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`test_colorize` recolors with white, red, green and magenta and requires every
pixel (RGBA) to match `tests/reference/*.png` within ±1. It also checks that a
PNG encode/decode round trip is lossless. `test_picker` covers hex parsing and
HSV conversion.
