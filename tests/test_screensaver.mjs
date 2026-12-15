// Unit tests for the pure helpers in web/screensaver.js.
// Run: node tests/test_screensaver.mjs  (no dependencies)
import { chooseScale, alphaBBox, cssBox, spriteRect } from '../web/screensaver.js';

let failures = 0;
const check = (cond, msg) => {
  if (!cond) { failures++; console.log('FAIL: ' + msg); }
};
const W = 128, H = 112;

// chooseScale: floor(shorter side / 5 / 128), at least 1, always an integer.
const scales = [
  [[1920, 1080], 1],   // 216 / 128 = 1.69
  [[3840, 2160], 3],   // 432 / 128 = 3.375
  [[2560, 1440], 2],   // 288 / 128 = 2.25
  [[1280, 3200], 2],   // portrait: shorter side is the width
  [[640, 1280], 1],    // 128 / 128 = 1
  [[300, 200], 1],     // too small for 1/5: still 1x
  [[100, 50], 1],      // smaller than BlueGuy: 1x
  [[0, 0], 1],
  [[7680, 4320], 6],
];
for (const [[w, h], want] of scales) {
  const s = chooseScale(w, h, W, H);
  check(s === want && Number.isInteger(s), `chooseScale(${w}, ${h}) = ${s}, want ${want}`);
}
for (let w = 1; w < 5000; w += 37) {
  for (let h = 1; h < 5000; h += 53) {
    const s = chooseScale(w, h, W, H);
    if (!Number.isInteger(s) || s < 1 || (s > 1 && s * W > Math.min(w, h) / 5)) {
      check(false, `chooseScale(${w}, ${h}) = ${s}`);
    }
  }
}

// alphaBBox: bounds of alpha > 0.
function img(w, h, pts) {
  const a = new Uint8ClampedArray(w * h * 4);
  for (const [x, y, alpha] of pts) a[(y * w + x) * 4 + 3] = alpha;
  return a;
}
let b = alphaBBox(img(10, 8, [[2, 3, 255], [7, 5, 1], [4, 1, 128]]), 10, 8);
check(b.x === 2 && b.y === 1 && b.w === 6 && b.h === 5, `alphaBBox ${JSON.stringify(b)}`);
b = alphaBBox(img(10, 8, [[0, 0, 255], [9, 7, 255]]), 10, 8);
check(b.x === 0 && b.y === 0 && b.w === 10 && b.h === 8, `alphaBBox corners ${JSON.stringify(b)}`);
b = alphaBBox(img(10, 8, [[3, 3, 0]]), 10, 8);
check(b.x === 0 && b.y === 0 && b.w === 10 && b.h === 8, `alphaBBox empty ${JSON.stringify(b)}`);
// RGB values don't count, only alpha.
const rgbOnly = img(4, 4, [[1, 1, 255]]);
rgbOnly[0] = rgbOnly[1] = rgbOnly[2] = 255;
b = alphaBBox(rgbOnly, 4, 4);
check(b.x === 1 && b.y === 1 && b.w === 1 && b.h === 1, `alphaBBox alpha only ${JSON.stringify(b)}`);

// A body clamped inside the CSS bounds draws its visible box inside the
// device-px canvas, at DPR 1, 2 and fractional ones.
const box = { x: 5, y: 3, w: 118, h: 106 };
for (const [cssW, cssH, fbW, fbH] of [[1280, 720, 1280, 720], [1280, 720, 2560, 1440],
                                      [853.33, 480, 1280, 720], [1000.5, 701.25, 1501, 1052]]) {
  const kx = fbW / cssW, ky = fbH / cssH, s = chooseScale(fbW, fbH, W, H);
  const cb = cssBox(box, s, kx, ky);
  const xs = [-cb.x, cssW - cb.w - cb.x, (cssW - cb.w) / 2 - cb.x];
  const ys = [-cb.y, cssH - cb.h - cb.y, (cssH - cb.h) / 2 - cb.y];
  for (const x of xs) {
    for (const y of ys) {
      const r = spriteRect(x, y, kx, ky, s, W, H);
      const l = r.x + box.x * s, t = r.y + box.y * s;
      const ok = Number.isInteger(r.x) && Number.isInteger(r.y) && r.w === W * s &&
        r.h === H * s && l >= 0 && t >= 0 && l + box.w * s <= fbW && t + box.h * s <= fbH;
      check(ok, `spriteRect css ${cssW}x${cssH} fb ${fbW}x${fbH} at ${x},${y}: ${JSON.stringify(r)}`);
    }
  }
}

console.log(failures ? `${failures} FAILED` : 'ALL PASSED');
process.exit(failures ? 1 : 0);
