// Unit tests for hex parsing and HSV conversion in web/app.js.
// Run: node tests/test_picker.mjs  (no dependencies)
import { hexParse, hexFormat, hsvToRgb8, rgb8ToHsv } from '../web/app.js';

let failures = 0;
const check = (cond, msg) => {
  if (!cond) { failures++; console.log('FAIL: ' + msg); }
};
const hex6 = (c) => (c ? hexFormat(c) : 'null');
const feq = (a, b) => Math.abs(a - b) < 1e-3;

const parseOk = (s, r, g, b) => {
  const c = hexParse(s);
  check(c && c.r === r && c.g === g && c.b === b, `hexParse(${JSON.stringify(s)}) -> ${hex6(c)}`);
};
const parseBad = (s) => check(hexParse(s) === null, `hexParse(${JSON.stringify(s)}) should fail`);

parseOk('#FF8800', 0xff, 0x88, 0x00);
parseOk('ff8800', 0xff, 0x88, 0x00);
parseOk('#f80', 0xff, 0x88, 0x00);
parseOk('F80', 0xff, 0x88, 0x00);
parseOk('  #aBc123 \t', 0xab, 0xc1, 0x23);
parseOk(' abc ', 0xaa, 0xbb, 0xcc);
for (const s of ['', '#', '#12', '#1234', '#12345', '#1234567', '#GG0000', '##FFF', '# FFF', 'FF 000'])
  parseBad(s);

check(hexFormat({ r: 0xab, g: 0x0c, b: 0xff }) === '#AB0CFF', 'hexFormat');

// Round-trip primaries/secondaries and a few others through HSV.
const zero = { h: 0, s: 0, v: 0 };
for (const [r, g, b] of [[255, 0, 0], [0, 255, 0], [0, 0, 255], [255, 255, 0], [0, 255, 255],
                         [255, 0, 255], [18, 52, 86], [200, 100, 50], [1, 2, 3], [254, 253, 1]]) {
  const back = hsvToRgb8(rgb8ToHsv({ r, g, b }, zero));
  check(back.r === r && back.g === g && back.b === b,
        `round trip ${hex6({ r, g, b })} -> ${hex6(back)}`);
}

const red = rgb8ToHsv({ r: 255, g: 0, b: 0 }, zero);
check(feq(red.h, 0) && feq(red.s, 1) && feq(red.v, 1), 'red hsv');
const cyan = rgb8ToHsv({ r: 0, g: 255, b: 255 }, zero);
check(feq(cyan.h, 180), `cyan hue ${cyan.h}`);

// Gray/white keep hue (s=0); black keeps hue and saturation.
const prev = { h: 210, s: 0.7, v: 0.4 };
const gray = rgb8ToHsv({ r: 128, g: 128, b: 128 }, prev);
check(feq(gray.h, 210) && feq(gray.s, 0) && feq(gray.v, 128 / 255), `gray -> ${JSON.stringify(gray)}`);
const white = rgb8ToHsv({ r: 255, g: 255, b: 255 }, prev);
check(feq(white.h, 210) && feq(white.s, 0) && feq(white.v, 1), 'white');
const black = rgb8ToHsv({ r: 0, g: 0, b: 0 }, prev);
check(feq(black.h, 210) && feq(black.s, 0.7) && feq(black.v, 0), `black -> ${JSON.stringify(black)}`);

console.log(failures ? `${failures} FAILED` : 'ALL PASSED');
process.exit(failures ? 1 : 0);
