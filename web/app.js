// BlueGuy Colorizer UI. Owns the current color; the wasm module (blueguy.js,
// built from src/main.c) only turns a color into pixels or PNG bytes.

// ---- Pure color helpers (also used by tests/test_picker.mjs) -------------

// "#RRGGBB", "RRGGBB", "#RGB", "RGB"; case-insensitive, surrounding
// whitespace ignored. Returns {r,g,b} or null.
export function hexParse(text) {
  const m = /^#?([0-9a-f]{3}|[0-9a-f]{6})$/i.exec(String(text).trim());
  if (!m) return null;
  let d = m[1];
  if (d.length === 3) d = d[0] + d[0] + d[1] + d[1] + d[2] + d[2];
  const n = parseInt(d, 16);
  return { r: (n >> 16) & 255, g: (n >> 8) & 255, b: n & 255 };
}

// Uppercase "#RRGGBB".
export function hexFormat({ r, g, b }) {
  return '#' + ((1 << 24) | (r << 16) | (g << 8) | b).toString(16).slice(1).toUpperCase();
}

const u8 = (v) => Math.min(255, Math.max(0, Math.floor(v * 255 + 0.5)));

// h in [0,360), s,v in [0,1].
export function hsvToRgb8({ h, s, v }) {
  h = ((h % 360) + 360) % 360 / 60;
  const i = Math.floor(h) % 6, f = h - Math.floor(h);
  const p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  const [r, g, b] = [[v, t, p], [q, v, p], [p, v, t], [p, q, v], [t, p, v], [v, p, q]][i];
  return { r: u8(r), g: u8(g), b: u8(b) };
}

// Keeps prev.h when saturation is 0, and prev.h + prev.s when value is 0,
// so the picker handles don't jump.
export function rgb8ToHsv({ r, g, b }, prev) {
  r /= 255; g /= 255; b /= 255;
  const mx = Math.max(r, g, b), d = mx - Math.min(r, g, b);
  if (mx <= 0) return { h: prev.h, s: prev.s, v: 0 };
  if (d <= 0) return { h: prev.h, s: 0, v: mx };
  let h = mx === r ? (g - b) / d : mx === g ? (b - r) / d + 2 : (r - g) / d + 4;
  h *= 60;
  if (h < 0) h += 360;
  return { h, s: d / mx, v: mx };
}

const sameRgb = (a, b) => a.r === b.r && a.g === b.g && a.b === b.b;
const clamp01 = (v) => Math.min(1, Math.max(0, v));

// ---- App ---------------------------------------------------------------

if (typeof document !== 'undefined') main();

async function main() {
  const M = await globalThis.BlueGuy();
  const outPtr = M._bg_init();
  if (!outPtr) throw new Error('BlueGuy: failed to load assets');
  const W = M._bg_width(), H = M._bg_height();

  const $ = (id) => document.getElementById(id);
  const previewCv = $('preview'), svCv = $('sv'), hueCv = $('hue');
  const swatch = $('swatch'), hexEl = $('hex'), exportBtn = $('export');
  const copyBtn = $('copy');

  // Offscreen 1:1 copy of the recolored image.
  const img = document.createElement('canvas');
  img.width = W;
  img.height = H;
  const imgCtx = img.getContext('2d');

  // ---- State: HSV drives the picker; rgb/hex are derived. ----
  const state = { hsv: { h: 0, s: 0, v: 0 }, rgb: { r: -1, g: -1, b: -1 }, hex: '' };
  let colorDirty = false; // rgb changed: recolor + redraw everything
  let viewDirty = false;  // picker handles or canvas sizes changed
  let rafPending = false;

  function setHsv(hsv) {
    state.hsv = hsv;
    const rgb = hsvToRgb8(hsv);
    if (!sameRgb(rgb, state.rgb)) {
      state.rgb = rgb;
      state.hex = hexFormat(rgb);
      colorDirty = true;
    }
    viewDirty = true;
    requestRedraw();
  }

  function setRgb(rgb) {
    if (sameRgb(rgb, state.rgb)) return;
    state.hsv = rgb8ToHsv(rgb, state.hsv);
    state.rgb = rgb;
    state.hex = hexFormat(rgb);
    colorDirty = viewDirty = true;
    requestRedraw();
  }

  function requestRedraw() {
    if (rafPending) return;
    rafPending = true;
    requestAnimationFrame(frame);
  }

  // ---- Rendering (at most once per animation frame) ----
  function frame() {
    rafPending = false;
    if (colorDirty) {
      colorDirty = false;
      M._bg_colorize(state.rgb.r, state.rgb.g, state.rgb.b);
      // Fresh view every time: memory growth detaches old buffers.
      const px = new Uint8ClampedArray(M.HEAPU8.buffer, outPtr, W * H * 4);
      imgCtx.putImageData(new ImageData(px.slice(), W, H), 0, 0);
      swatch.style.background = state.hex;
      if (document.activeElement !== hexEl) setHexText(state.hex);
      viewDirty = true;
    }
    if (viewDirty) {
      viewDirty = false;
      drawPreview();
      drawSv();
      drawHue();
    }
  }

  // Largest integer scale that fits (in device px), centered on a checkerboard.
  let checker = null, checkerCell = 0;
  function drawPreview() {
    const ctx = previewCv.getContext('2d');
    const cw = previewCv.width, ch = previewCv.height;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.clearRect(0, 0, cw, ch);
    let s = Math.min(cw / W, ch / H);
    if (s >= 1) s = Math.floor(s);
    if (s <= 0) return;
    const iw = Math.round(W * s), ih = Math.round(H * s);
    const ix = Math.round((cw - iw) / 2), iy = Math.round((ch - ih) / 2);

    const cell = Math.max(1, Math.round(8 * devicePixelRatio));
    if (cell !== checkerCell) {
      const t = document.createElement('canvas');
      t.width = t.height = cell * 2;
      const c = t.getContext('2d');
      c.fillStyle = '#f0f0f0';
      c.fillRect(0, 0, cell * 2, cell * 2);
      c.fillStyle = '#c8c8c8';
      c.fillRect(cell, 0, cell, cell);
      c.fillRect(0, cell, cell, cell);
      checker = ctx.createPattern(t, 'repeat');
      checkerCell = cell;
    }
    ctx.setTransform(1, 0, 0, 1, ix, iy); // anchor the pattern at the corner
    ctx.fillStyle = checker;
    ctx.fillRect(0, 0, iw, ih);
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(img, ix, iy, iw, ih);
  }

  // Picker canvases overhang their layout box by --pad (CSS px) on each side.
  const padOf = (cv) => parseFloat(getComputedStyle(cv).getPropertyValue('--pad')) || 0;

  // Prepare a picker canvas for drawing in CSS px; returns the inner box.
  function pickerCtx(cv) {
    const ctx = cv.getContext('2d');
    const k = cv.width / cv.clientWidth || 1;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.clearRect(0, 0, cv.width, cv.height);
    ctx.setTransform(k, 0, 0, k, 0, 0);
    const pad = padOf(cv);
    return { ctx, x: pad, y: pad, w: cv.clientWidth - 2 * pad, h: cv.clientHeight - 2 * pad };
  }

  function drawSv() {
    const { ctx, x, y, w, h } = pickerCtx(svCv);
    const { h: hue, s, v } = state.hsv;
    ctx.save();
    ctx.beginPath();
    ctx.roundRect(x, y, w, h, 6);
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
    ring(ctx, cx, cy, 7, '#fff', 2);
    ring(ctx, cx, cy, 8.5, 'rgba(0,0,0,0.6)', 1);
  }

  function drawHue() {
    const { ctx, x, y, w, h } = pickerCtx(hueCv);
    const gr = ctx.createLinearGradient(x, 0, x + w, 0);
    for (let i = 0; i <= 6; i++) gr.addColorStop(i / 6, `hsl(${i * 60},100%,50%)`);
    ctx.fillStyle = gr;
    ctx.beginPath();
    ctx.roundRect(x, y, w, h, h / 2);
    ctx.fill();

    const hx = x + (state.hsv.h / 360) * w, cy = y + h / 2;
    ctx.fillStyle = `hsl(${state.hsv.h},100%,50%)`;
    ctx.beginPath();
    ctx.arc(hx, cy, h / 2 + 2, 0, Math.PI * 2);
    ctx.fill();
    ring(ctx, hx, cy, h / 2 + 2, '#fff', 2);
    ring(ctx, hx, cy, h / 2 + 3.5, 'rgba(0,0,0,0.6)', 1);
  }

  function ring(ctx, x, y, r, color, width) {
    ctx.strokeStyle = color;
    ctx.lineWidth = width;
    ctx.beginPath();
    ctx.arc(x, y, r, 0, Math.PI * 2);
    ctx.stroke();
  }

  // ---- Canvas backing stores: CSS size * devicePixelRatio ----
  // Resizing a canvas clears it, so redraw synchronously (ResizeObserver runs
  // before paint); deferring to rAF would show one blank frame per resize.
  function resize(cv, w, h) {
    if (cv.width === w && cv.height === h) return false;
    cv.width = w;
    cv.height = h;
    viewDirty = true;
    return true;
  }
  const ro = new ResizeObserver((entries) => {
    let changed = false;
    for (const e of entries) {
      const d = e.devicePixelContentBoxSize?.[0];
      if (d) changed = resize(e.target, d.inlineSize, d.blockSize) || changed;
      else changed = resize(e.target, Math.round(e.contentRect.width * devicePixelRatio),
                            Math.round(e.contentRect.height * devicePixelRatio)) || changed;
    }
    if (changed) frame();
  });
  for (const cv of [previewCv, svCv, hueCv]) {
    try { ro.observe(cv, { box: 'device-pixel-content-box' }); }
    catch { ro.observe(cv); }
  }
  // Fallback for browsers without device-pixel-content-box: re-measure on DPR change.
  (function watchDpr() {
    matchMedia(`(resolution: ${devicePixelRatio}dppx)`).addEventListener('change', () => {
      for (const cv of [previewCv, svCv, hueCv])
        resize(cv, Math.round(cv.clientWidth * devicePixelRatio),
               Math.round(cv.clientHeight * devicePixelRatio));
      viewDirty = true;
      frame();
      watchDpr();
    }, { once: true });
  })();

  // ---- Picker input: pointer events record the color; frame() draws. ----
  function bindDrag(cv, apply) {
    const pick = (e) => {
      const r = cv.getBoundingClientRect(), pad = padOf(cv);
      apply(clamp01((e.clientX - r.left - pad) / (r.width - 2 * pad)),
            clamp01((e.clientY - r.top - pad) / (r.height - 2 * pad)));
    };
    cv.addEventListener('pointerdown', (e) => {
      if (!e.isPrimary || e.button !== 0) return;
      e.preventDefault();
      if (document.activeElement === hexEl) hexEl.blur();
      cv.setPointerCapture(e.pointerId);
      pick(e);
    });
    cv.addEventListener('pointermove', (e) => {
      if (cv.hasPointerCapture(e.pointerId)) pick(e);
    });
  }
  bindDrag(svCv, (fx, fy) => setHsv({ h: state.hsv.h, s: fx, v: 1 - fy }));
  bindDrag(hueCv, (fx) => setHsv({ ...state.hsv, h: fx * 360 }));

  // ---- Hex field ----
  function setHexText(text) {
    hexEl.value = text;
    hexEl.classList.remove('invalid');
  }

  hexEl.addEventListener('input', () => {
    const rgb = hexParse(hexEl.value);
    hexEl.classList.toggle('invalid', !rgb);
    if (rgb) setRgb(rgb);
  });
  // Valid: normalize to "#RRGGBB". Invalid: revert to the current color.
  const commit = () => {
    const rgb = hexParse(hexEl.value);
    if (rgb) setRgb(rgb);
    setHexText(state.hex);
  };
  hexEl.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      commit();
      hexEl.select();
    } else if (e.key === 'Escape') {
      setHexText(state.hex);
      hexEl.blur();
    }
  });
  hexEl.addEventListener('blur', commit);
  // Deferred so the click that focused the field doesn't collapse the selection.
  hexEl.addEventListener('focus', () => setTimeout(() => hexEl.select(), 0));
  // Trim pasted text so maxlength doesn't cut off e.g. " #FF0000".
  hexEl.addEventListener('paste', (e) => {
    const t = e.clipboardData.getData('text').trim();
    if (t.length <= hexEl.maxLength) {
      e.preventDefault();
      hexEl.setRangeText(t, hexEl.selectionStart, hexEl.selectionEnd, 'end');
      hexEl.dispatchEvent(new Event('input'));
    }
  });

  // ---- Export / copy: full-resolution PNG encoded by libspng in C ----
  // Both buttons use these exact bytes, never a canvas re-encode.
  function pngBlob() {
    const { r, g, b } = state.rgb;
    const ptr = M._bg_png(r, g, b);
    if (!ptr) return null;
    // Encoding may have grown memory: read through a fresh view.
    const bytes = M.HEAPU8.slice(ptr, ptr + M._bg_png_size());
    return new Blob([bytes], { type: 'image/png' });
  }

  exportBtn.addEventListener('click', () => {
    const blob = pngBlob();
    if (!blob) return;
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = state.hex.slice(1).toLowerCase() + 'Guy.png';
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  });

  // Some browsers have the API but can't put images on the clipboard (e.g.
  // Firefox for Android); hide the button where the browser reports that.
  const canCopyPng = window.isSecureContext && navigator.clipboard?.write && window.ClipboardItem &&
    (typeof ClipboardItem.supports !== 'function' || ClipboardItem.supports('image/png'));
  if (canCopyPng) {
    const label = copyBtn.textContent;
    let resetTimer = 0;
    const flash = (text) => {
      copyBtn.textContent = text;
      clearTimeout(resetTimer);
      resetTimer = setTimeout(() => { copyBtn.textContent = label; }, 1500);
    };
    copyBtn.addEventListener('click', () => {
      let write;
      try {
        const blob = pngBlob();
        if (!blob) throw new Error('PNG encoding failed');
        // Built synchronously in the click handler: Safari rejects a
        // clipboard write that isn't tied to the user gesture.
        write = navigator.clipboard.write([new ClipboardItem({ 'image/png': blob })]);
      } catch (err) {
        write = Promise.reject(err);
      }
      write.then(() => flash('Copied!'), (err) => {
        console.error('Copy to clipboard failed:', err);
        flash('Copy failed');
      });
    });
    copyBtn.hidden = false;
  }

  // Initial color: BlueGuy blue.
  setRgb({ r: 0x1b, g: 0x97, b: 0xc0 });
}
