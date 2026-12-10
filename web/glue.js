// All JS glue for BlueGuy Colorizer. Linked with --js-library; C calls these.
// Clay layout runs in CSS px; drawing applies a devicePixelRatio transform.
addToLibrary({
  $BG: {
    canvas: null,
    ctx: null,      // main canvas 2D context
    dpr: 1,
    img: null,      // offscreen canvas holding the recolored image (1:1)
    imgCtx: null,
    checker: null,  // cached checkerboard pattern
    checkerCell: 0,
    hex: null,      // the <input> over the Clay "HexSlot"
    hexRect: '',
    cursor: -1,

    font(size, id) {
      return (id === 1 ? '600 ' : '') + size + 'px system-ui, -apple-system, "Segoe UI", sans-serif';
    },
    rgba(r, g, b, a) {
      return `rgba(${r | 0},${g | 0},${b | 0},${a / 255})`;
    },
    path(x, y, w, h, radius) {
      const ctx = BG.ctx;
      ctx.beginPath();
      if (radius > 0) ctx.roundRect(x, y, w, h, Math.min(radius, w / 2, h / 2));
      else ctx.rect(x, y, w, h);
    },
    // Hand the field's text to C (copied into a C-owned buffer).
    putHexText() {
      stringToUTF8(BG.hex.value, _hex_buffer(), _hex_buffer_size());
    },
    setHexError(bad) {
      BG.hex.classList.toggle('invalid', bad);
    },
  },

  js_init__deps: ['$BG', '$stringToUTF8', '$UTF8ToString',
                  'on_pointer', 'hex_buffer', 'hex_buffer_size',
                  'hex_input', 'hex_commit', 'hex_current'],
  js_init: function () {
    const canvas = BG.canvas = document.getElementById('canvas');
    BG.ctx = canvas.getContext('2d');
    BG.img = document.createElement('canvas');
    BG.imgCtx = BG.img.getContext('2d');

    // Pointer input (mouse, touch, pen) -> C, in CSS px relative to the canvas.
    const send = (e, type) => {
      if (!e.isPrimary) return;
      const r = canvas.getBoundingClientRect();
      _on_pointer(e.clientX - r.left, e.clientY - r.top, type);
    };
    canvas.addEventListener('pointerdown', (e) => {
      if (document.activeElement === BG.hex) BG.hex.blur();
      if (e.isPrimary) try { canvas.setPointerCapture(e.pointerId); } catch (_) {}
      send(e, 0);
      e.preventDefault();
    });
    canvas.addEventListener('pointermove', (e) => send(e, 1));
    canvas.addEventListener('pointerup', (e) => send(e, 2));
    canvas.addEventListener('pointercancel', (e) => send(e, 3));

    // Hex field: a real <input>, positioned over the Clay slot each frame.
    const hex = BG.hex = document.createElement('input');
    hex.type = 'text';
    hex.id = 'hex';
    hex.maxLength = 7;
    hex.spellcheck = false;
    hex.autocomplete = 'off';
    hex.setAttribute('autocapitalize', 'characters');
    hex.setAttribute('aria-label', 'Hex color');
    document.body.appendChild(hex);

    hex.addEventListener('input', () => {
      BG.putHexText();
      BG.setHexError(!_hex_input());
    });
    const commit = () => {
      BG.putHexText();
      hex.value = UTF8ToString(_hex_commit());
      BG.setHexError(false);
    };
    hex.addEventListener('keydown', (e) => {
      if (e.key === 'Enter') {
        commit();
        hex.select();
      } else if (e.key === 'Escape') {
        hex.value = UTF8ToString(_hex_current());
        BG.setHexError(false);
        hex.blur();
      }
    });
    hex.addEventListener('blur', commit);
    // Select all on focus so a paste replaces the old code. Deferred so the
    // click that focused the field doesn't immediately collapse the selection.
    hex.addEventListener('focus', () => setTimeout(() => hex.select(), 0));
    // Trim pasted text so maxLength doesn't cut off e.g. " #FF0000".
    hex.addEventListener('paste', (e) => {
      const t = (e.clipboardData || window.clipboardData).getData('text').trim();
      if (t.length <= hex.maxLength) {
        e.preventDefault();
        hex.setRangeText(t, hex.selectionStart, hex.selectionEnd, 'end');
        hex.dispatchEvent(new Event('input'));
      }
    });
  },

  // ---- Hex field ----------------------------------------------------------

  // C pushes the color after picker changes; ignored while the user is typing.
  js_hex_set__deps: ['$BG', '$UTF8ToString'],
  js_hex_set: function (ptr) {
    if (document.activeElement === BG.hex) return;
    BG.hex.value = UTF8ToString(ptr);
    BG.setHexError(false);
  },

  // Bounding box of the Clay slot, already in CSS px (Clay lays out in CSS px;
  // the canvas backing store is CSS px * devicePixelRatio).
  js_hex_place__deps: ['$BG'],
  js_hex_place: function (x, y, w, h) {
    const key = `${x},${y},${w},${h}`;
    if (key === BG.hexRect) return;
    BG.hexRect = key;
    const s = BG.hex.style;
    s.left = x + 'px';
    s.top = y + 'px';
    s.width = w + 'px';
    s.height = h + 'px';
  },

  // ---- Export -------------------------------------------------------------

  // Bytes are PNG data encoded by libspng in C; copied out of the heap here.
  js_download__deps: ['$UTF8ToString'],
  js_download: function (ptr, size, namePtr) {
    const blob = new Blob([HEAPU8.slice(ptr, ptr + size)], { type: 'image/png' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = UTF8ToString(namePtr);
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  },

  js_set_cursor__deps: ['$BG'],
  js_set_cursor: function (pointer) {
    if (pointer === BG.cursor) return;
    BG.cursor = pointer;
    BG.canvas.style.cursor = pointer ? 'pointer' : 'default';
  },

  // ---- Clay render commands (CSS px) -------------------------------------

  js_begin_frame__deps: ['$BG'],
  js_begin_frame: function (dpr, r, g, b) {
    const ctx = BG.ctx;
    BG.dpr = dpr;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.fillStyle = `rgb(${r},${g},${b})`;
    ctx.fillRect(0, 0, BG.canvas.width, BG.canvas.height);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  },

  js_rect__deps: ['$BG'],
  js_rect: function (x, y, w, h, r, g, b, a, radius) {
    BG.ctx.fillStyle = BG.rgba(r, g, b, a);
    BG.path(x, y, w, h, radius);
    BG.ctx.fill();
  },

  // Uniform border, stroked inside the box.
  js_border__deps: ['$BG'],
  js_border: function (x, y, w, h, r, g, b, a, width, radius) {
    if (width <= 0) return;
    const hw = width / 2;
    BG.ctx.strokeStyle = BG.rgba(r, g, b, a);
    BG.ctx.lineWidth = width;
    BG.path(x + hw, y + hw, w - width, h - width, Math.max(0, radius - hw));
    BG.ctx.stroke();
  },

  js_text__deps: ['$BG', '$UTF8ToString'],
  js_text: function (ptr, len, x, y, h, size, font, r, g, b, a) {
    const ctx = BG.ctx;
    ctx.font = BG.font(size, font);
    ctx.fillStyle = BG.rgba(r, g, b, a);
    ctx.textBaseline = 'middle';
    ctx.fillText(UTF8ToString(ptr, len), x, y + h / 2);
  },

  js_measure_text__deps: ['$BG', '$UTF8ToString'],
  js_measure_text: function (ptr, len, size, font) {
    BG.ctx.font = BG.font(size, font);
    return BG.ctx.measureText(UTF8ToString(ptr, len)).width;
  },

  js_clip__deps: ['$BG'],
  js_clip: function (x, y, w, h) {
    BG.ctx.save();
    BG.path(x, y, w, h, 0);
    BG.ctx.clip();
  },

  js_unclip__deps: ['$BG'],
  js_unclip: function () {
    BG.ctx.restore();
  },

  // ---- Picker custom elements --------------------------------------------

  // Saturation (x) / value (y) square for the given hue, with a ring cursor.
  js_draw_sv__deps: ['$BG'],
  js_draw_sv: function (x, y, w, h, radius, hue, s, v) {
    const ctx = BG.ctx;
    ctx.save();
    BG.path(x, y, w, h, radius);
    ctx.clip();
    ctx.fillStyle = `hsl(${hue},100%,50%)`;
    ctx.fillRect(x, y, w, h);
    let gr = ctx.createLinearGradient(x, 0, x + w, 0);
    gr.addColorStop(0, '#fff');
    gr.addColorStop(1, 'rgba(255,255,255,0)');
    ctx.fillStyle = gr;
    ctx.fillRect(x, y, w, h);
    gr = ctx.createLinearGradient(0, y, 0, y + h);
    gr.addColorStop(0, 'rgba(0,0,0,0)');
    gr.addColorStop(1, '#000');
    ctx.fillStyle = gr;
    ctx.fillRect(x, y, w, h);
    ctx.restore();

    const cx = x + s * w, cy = y + (1 - v) * h;
    ctx.lineWidth = 2;
    ctx.strokeStyle = '#fff';
    ctx.beginPath();
    ctx.arc(cx, cy, 7, 0, Math.PI * 2);
    ctx.stroke();
    ctx.lineWidth = 1;
    ctx.strokeStyle = 'rgba(0,0,0,0.6)';
    ctx.beginPath();
    ctx.arc(cx, cy, 8.5, 0, Math.PI * 2);
    ctx.stroke();
  },

  // Horizontal hue bar with a handle.
  js_draw_hue__deps: ['$BG'],
  js_draw_hue: function (x, y, w, h, radius, hue) {
    const ctx = BG.ctx;
    const gr = ctx.createLinearGradient(x, 0, x + w, 0);
    for (let i = 0; i <= 6; i++) gr.addColorStop(i / 6, `hsl(${i * 60},100%,50%)`);
    ctx.fillStyle = gr;
    BG.path(x, y, w, h, radius);
    ctx.fill();

    const hx = x + (hue / 360) * w;
    ctx.fillStyle = `hsl(${hue},100%,50%)`;
    ctx.strokeStyle = '#fff';
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.arc(hx, y + h / 2, h / 2 + 2, 0, Math.PI * 2);
    ctx.fill();
    ctx.stroke();
    ctx.lineWidth = 1;
    ctx.strokeStyle = 'rgba(0,0,0,0.6)';
    ctx.beginPath();
    ctx.arc(hx, y + h / 2, h / 2 + 3.5, 0, Math.PI * 2);
    ctx.stroke();
  },

  // ---- Preview (device px, so integer scaling stays crisp) ----------------

  // Copy straight-alpha RGBA from the wasm heap into the offscreen canvas.
  // putImageData premultiplies internally; this only affects display.
  js_upload_image__deps: ['$BG'],
  js_upload_image: function (ptr, w, h) {
    if (BG.img.width !== w || BG.img.height !== h) {
      BG.img.width = w;
      BG.img.height = h;
    }
    const px = new Uint8ClampedArray(HEAPU8.buffer, ptr, w * h * 4).slice();
    BG.imgCtx.putImageData(new ImageData(px, w, h), 0, 0);
  },

  js_draw_checker__deps: ['$BG'],
  js_draw_checker: function (x, y, w, h, cell) {
    cell = Math.max(1, cell);
    if (BG.checkerCell !== cell) {
      const t = document.createElement('canvas');
      t.width = t.height = cell * 2;
      const c = t.getContext('2d');
      c.fillStyle = '#f0f0f0';
      c.fillRect(0, 0, cell * 2, cell * 2);
      c.fillStyle = '#c8c8c8';
      c.fillRect(cell, 0, cell, cell);
      c.fillRect(0, cell, cell, cell);
      BG.checker = BG.ctx.createPattern(t, 'repeat');
      BG.checkerCell = cell;
    }
    const ctx = BG.ctx;
    ctx.save();
    ctx.setTransform(1, 0, 0, 1, x, y); // device px, pattern anchored at corner
    ctx.fillStyle = BG.checker;
    ctx.fillRect(0, 0, w, h);
    ctx.restore();
  },

  js_draw_image__deps: ['$BG'],
  js_draw_image: function (x, y, w, h) {
    const ctx = BG.ctx;
    ctx.save();
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(BG.img, x, y, w, h);
    ctx.restore();
  },
});
