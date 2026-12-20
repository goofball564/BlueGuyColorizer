// Bouncing BlueGuy screensaver: a full-viewport overlay on the colorizer page.
// C (src/screensaver_wasm.c) does motion and color choice; this file does
// timing (rAF), drawing, fullscreen and the DOM. BlueGuy is drawn from
// bg_colorize's output, the same pixels the colorizer shows.

// ---- Pure helpers (also used by tests/test_screensaver.mjs) ---------------

// Whole-number scale in device px: BlueGuy's larger side is about 1/5 of the
// screen's shorter side (rounded down), at least 1x.
export function chooseScale(fbW, fbH, imgW, imgH) {
  const s = Math.floor(Math.min(fbW, fbH) / 5 / Math.max(imgW, imgH));
  return s >= 1 ? s : 1;
}

// Bounding box of the pixels with alpha > 0 in a w*h RGBA buffer, or the
// full rect if none are visible.
export function alphaBBox(rgba, w, h) {
  let x0 = w, y0 = h, x1 = -1, y1 = -1;
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      if (rgba[(y * w + x) * 4 + 3] > 0) {
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
      }
    }
  }
  if (x1 < 0) return { x: 0, y: 0, w, h };
  return { x: x0, y: y0, w: x1 - x0 + 1, h: y1 - y0 + 1 };
}

// Collision box in CSS px for a box in image px drawn at `scale` device px
// per image px, with kx/ky device px per CSS px.
export function cssBox(box, scale, kx, ky) {
  return { x: box.x * scale / kx, y: box.y * scale / ky,
           w: box.w * scale / kx, h: box.h * scale / ky };
}

// Where to draw: CSS-px position -> device px. Origin rounded, size exact
// (imgW*scale x imgH*scale) so every frame is the same crisp image.
export function spriteRect(x, y, kx, ky, scale, imgW, imgH) {
  return { x: Math.round(x * kx), y: Math.round(y * ky), w: imgW * scale, h: imgH * scale };
}

// How long the pointer/keyboard must be still before the cursor and the
// controls hide.
export const SS_IDLE_MS = 3000;

// What the overlay shows, from actual state. controls: #ss-controls present
// (not while closed or while a fullscreen request is pending);
// fullscreenBtn/exitBtn: the button applies in this state (Fullscreen only
// windowed, where supported); idle: cursor hidden and controls faded out.
export function controlsView({ open, fullscreen, fsPending, fsEnabled, idle }) {
  return {
    controls: open && !fsPending,
    fullscreenBtn: fsEnabled && !fullscreen,
    exitBtn: true,
    idle: open && idle,
  };
}

// Shared idle timer. poke(): activity; not idle, restart the delay.
// release(): hover/focus ended; restart the delay. stop(): clear, not idle.
// When the delay runs out while isHeld() (pointer over or keyboard focus in
// the controls) it waits another delay instead, so a missed leave event can't
// keep the controls up forever. onChange(idle) runs when idle flips.
export function createIdleTimer({ delay, isHeld, onChange,
                                  setTimer = setTimeout, clearTimer = clearTimeout }) {
  let id = 0, idle = false;
  const set = (v) => { if (idle !== v) { idle = v; onChange(v); } };
  const arm = () => { if (id) clearTimer(id); id = setTimer(fire, delay); };
  function fire() {
    id = 0;
    if (isHeld()) arm();
    else set(true);
  }
  return {
    poke() { set(false); arm(); },
    release() { if (!idle) arm(); },
    stop() { if (id) clearTimer(id); id = 0; set(false); },
    get idle() { return idle; },
  };
}

// ---- Overlay --------------------------------------------------------------

// Call once. M: the wasm module; outPtr/W/H: bg_colorize's buffer and size;
// onExit(rgb): called with the last color when the user leaves.
// Returns { open(rgb, hue) }.
export function createScreensaver({ M, outPtr, W, H, onExit }) {
  const $ = (id) => document.getElementById(id);
  const overlay = $('screensaver'), cv = $('ss-canvas'), controls = $('ss-controls');
  const exitBtn = $('ss-exit'), fsBtn = $('ss-fullscreen');
  const ctx = cv.getContext('2d');

  // Own 1:1 copy of the recolored image (the colorizer keeps its own).
  const img = document.createElement('canvas');
  img.width = W;
  img.height = H;
  const imgCtx = img.getContext('2d');

  let isOpen = false;
  let rafId = 0;
  let last = 0;          // previous frame's timestamp, ms (0: first frame)
  let start = null;      // {rgb, hue} until the first frame with a known size
  let rgb = null;        // color currently drawn
  let fsPending = false; // a fullscreen request hasn't settled yet
  let box = null;        // visible pixels in image px (same for every color)
  let cssW = 0, cssH = 0, fbW = 0, fbH = 0, scale = 1;

  let hovering = false;  // a mouse/pen pointer is over #ss-controls
  let lastPos = null;    // last mouse screen position (null: unknown)
  let swallowClick = false; // the press that revealed the controls: eat its click

  const kx = () => fbW / cssW, ky = () => fbH / cssH;

  // Held: the pointer is over the controls or a button has keyboard focus
  // (:focus-visible; a mouse click also focuses a button, which shouldn't
  // pin the controls).
  const held = () => hovering || !!controls.querySelector(':focus-visible');
  const idle = createIdleTimer({
    delay: SS_IDLE_MS,
    isHeld: held,
    onChange: (v) => {
      // A button focused by a click shouldn't keep focus while invisible.
      if (v && controls.contains(document.activeElement)) document.activeElement.blur();
      syncControls();
    },
  });

  // While open: Fullscreen + Exit windowed, Exit only in fullscreen, nothing
  // while a fullscreen request is pending; all of it (and the cursor) fades
  // out after SS_IDLE_MS idle. Driven by document.fullscreenElement, fsPending
  // and the idle timer, never by what a button meant to do. `hidden` = the
  // control doesn't apply; the ss-idle class = idle-hidden (style.css).
  function syncControls() {
    const v = controlsView({
      open: isOpen,
      fullscreen: document.fullscreenElement === overlay,
      fsPending,
      fsEnabled: document.fullscreenEnabled,
      idle: idle.idle,
    });
    controls.hidden = !v.controls;
    fsBtn.hidden = !v.fullscreenBtn;
    exitBtn.hidden = !v.exitBtn;
    overlay.classList.toggle('ss-idle', v.idle);
  }

  function requestFullscreen() {
    if (!document.fullscreenEnabled || document.fullscreenElement === overlay) return;
    fsPending = true;
    syncControls();
    // Called synchronously from a click handler: browsers need the gesture.
    let req;
    try { req = overlay.requestFullscreen(); } catch (err) { req = Promise.reject(err); }
    Promise.resolve(req).then(() => {
      fsPending = false;
      syncControls();
    }, (err) => {
      console.error('Screensaver: fullscreen request failed:', err);
      fsPending = false;
      syncControls();
    });
  }

  function colorize(c) {
    rgb = c;
    M._bg_colorize(c.r, c.g, c.b);
    // Fresh view every time: memory growth detaches old buffers.
    const px = new Uint8ClampedArray(M.HEAPU8.buffer, outPtr, W * H * 4);
    if (!box) box = alphaBBox(px, W, H);
    imgCtx.putImageData(new ImageData(px.slice(), W, H), 0, 0);
  }

  const sized = () => cssW > 0 && cssH > 0 && fbW > 0 && fbH > 0;

  function applySize() {
    scale = chooseScale(fbW, fbH, W, H);
    if (start || !sized()) return;
    const b = cssBox(box, scale, kx(), ky());
    M._bg_ss_resize(cssW, cssH, b.x, b.y, b.w, b.h);
  }

  function draw() {
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.fillStyle = '#000';
    ctx.fillRect(0, 0, cv.width, cv.height);
    if (start || !sized()) return;
    const r = spriteRect(M._bg_ss_x(), M._bg_ss_y(), kx(), ky(), scale, W, H);
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(img, r.x, r.y, r.w, r.h);
  }

  function frame(now) {
    rafId = 0;
    if (!isOpen) return;
    let dt = 0;
    if (start) {
      if (sized()) {
        const b = cssBox(box, scale, kx(), ky());
        M._bg_ss_start(cssW, cssH, b.x, b.y, b.w, b.h,
                       start.rgb.r, start.rgb.g, start.rgb.b, start.hue);
        start = null;
        last = now;
      }
    } else {
      dt = (now - last) / 1000; // C clamps it to PHYSICS_MAX_DT
      last = now;
    }
    if (!start && M._bg_ss_step(dt)) {
      const n = M._bg_ss_rgb();
      colorize({ r: (n >> 16) & 255, g: (n >> 8) & 255, b: n & 255 });
    }
    draw();
    rafId = requestAnimationFrame(frame);
  }

  // ---- Canvas backing store: CSS size * devicePixelRatio (as in app.js) ----
  // Resizing clears the canvas, so redraw synchronously (before paint).
  function resize(w, h, cw, ch) {
    if (fbW === w && fbH === h && cssW === cw && cssH === ch) return;
    fbW = w; fbH = h; cssW = cw; cssH = ch;
    if (cv.width !== w || cv.height !== h) {
      cv.width = w;
      cv.height = h;
    }
    applySize();
    if (isOpen) draw();
  }
  const ro = new ResizeObserver((entries) => {
    for (const e of entries) {
      // Hidden overlay: 0x0. Ignore; the size comes back when it shows.
      const cw = e.contentRect.width, ch = e.contentRect.height;
      if (!(cw > 0 && ch > 0)) continue;
      const d = e.devicePixelContentBoxSize?.[0];
      if (d) resize(d.inlineSize, d.blockSize, cw, ch);
      else resize(Math.round(cw * devicePixelRatio), Math.round(ch * devicePixelRatio), cw, ch);
    }
  });
  try { ro.observe(cv, { box: 'device-pixel-content-box' }); }
  catch { ro.observe(cv); }
  // Fallback for browsers without device-pixel-content-box: re-measure on DPR change.
  (function watchDpr() {
    matchMedia(`(resolution: ${devicePixelRatio}dppx)`).addEventListener('change', () => {
      if (cv.clientWidth > 0 && cv.clientHeight > 0)
        resize(Math.round(cv.clientWidth * devicePixelRatio),
               Math.round(cv.clientHeight * devicePixelRatio), cv.clientWidth, cv.clientHeight);
      watchDpr();
    }, { once: true });
  })();

  // ---- Listeners (attached once; open/exit only change state) ----
  document.addEventListener('fullscreenchange', () => {
    fsPending = false;
    if (isOpen) idle.poke(); // show what now applies (Exit only / both)
    syncControls();
  });

  // Activity. Mouse/pen moves count only if the screen position changed:
  // browsers fire stray moves when an element appears or fullscreen changes,
  // and clientX/Y shift with fullscreen while screenX/Y don't. The first move
  // after open only sets the baseline.
  overlay.addEventListener('pointermove', (e) => {
    if (!isOpen || e.pointerType === 'touch') return;
    const moved = lastPos !== null && (e.screenX !== lastPos.x || e.screenY !== lastPos.y);
    lastPos = { x: e.screenX, y: e.screenY };
    if (moved) idle.poke();
  });
  // Taps and clicks. A press that reveals the controls only reveals them:
  // the click that follows is swallowed. (A tap's click is hit-tested after
  // the finger lifts, when the controls are already clickable, so
  // pointer-events: none alone doesn't stop it.)
  overlay.addEventListener('pointerdown', () => {
    if (!isOpen) return;
    swallowClick = idle.idle;
    idle.poke();
  });
  overlay.addEventListener('click', (e) => {
    if (!swallowClick) return;
    swallowClick = false;
    e.preventDefault();
    e.stopPropagation();
  }, true);
  // Keys: runs before Tab moves focus, so the first Tab can reach Exit.
  document.addEventListener('keydown', () => {
    if (!isOpen) return;
    swallowClick = false; // never eat a keyboard-activated click
    idle.poke();
  });
  // Hover holds the controls (mouse/pen only; touch "enters" on every tap).
  controls.addEventListener('pointerenter', (e) => {
    if (e.pointerType !== 'touch') hovering = true;
  });
  controls.addEventListener('pointerleave', (e) => {
    if (e.pointerType === 'touch' || !hovering) return;
    hovering = false;
    idle.release();
  });
  controls.addEventListener('focusout', () => idle.release());

  fsBtn.addEventListener('click', requestFullscreen);
  exitBtn.addEventListener('click', () => {
    if (!isOpen) return;
    isOpen = false;
    if (rafId) cancelAnimationFrame(rafId);
    rafId = 0;
    start = null;
    if (document.fullscreenElement)
      document.exitFullscreen().catch((err) => console.error('Screensaver: exit fullscreen failed:', err));
    overlay.hidden = true;
    hovering = false;
    lastPos = null;
    swallowClick = false;
    idle.stop(); // calls syncControls if it was idle
    syncControls();
    onExit({ ...rgb });
  });

  // rgb: the colorizer's current color; hue: its (retained) hue, which the
  // first bounce moves at least 60 degrees away from.
  function open(c, hue) {
    if (isOpen) return;
    isOpen = true;
    start = { rgb: { ...c }, hue };
    colorize(start.rgb);
    overlay.hidden = false;
    hovering = false;
    lastPos = null;
    swallowClick = false;
    idle.poke(); // controls show on open, hide after SS_IDLE_MS
    syncControls();
    requestFullscreen(); // same click handler as the Screensaver button
    rafId = requestAnimationFrame(frame);
  }

  syncControls();
  return { open };
}
