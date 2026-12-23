// pepper-grids-clone pattern view (read-only). Open http://bela.local/gui while running.

const DRUM_MAP = [
  [10, 8, 0, 9, 11],
  [15, 7, 13, 12, 6],
  [18, 14, 4, 5, 3],
  [23, 16, 21, 1, 2],
  [24, 19, 17, 20, 22],
];

const PARTS = ["BD", "SD", "HH", "BASS"];
const N_LEDS = 10;
const N_FLOATS = 151;

function uint32FromFloat(f) {
  const b = new ArrayBuffer(4);
  new Float32Array(b)[0] = f;
  return new Uint32Array(b)[0];
}

function bitAt(words, idx) {
  const w = Math.floor(idx / 32);
  return (words[w] >> (idx & 31)) & 1;
}

let state = null;

function parseBuffer(buf) {
  if (!buf || buf.length < N_FLOATS) return null;
  const levels = buf.slice(0, 128);
  const fireW = [
    uint32FromFloat(buf[128]),
    uint32FromFloat(buf[129]),
    uint32FromFloat(buf[130]),
    uint32FromFloat(buf[131]),
  ];
  const accW = [
    uint32FromFloat(buf[132]),
    uint32FromFloat(buf[133]),
    uint32FromFloat(buf[134]),
    uint32FromFloat(buf[135]),
  ];
  const flags = uint32FromFloat(buf[141]);
  return {
    mapX: buf[136],
    mapY: buf[137],
    clockStep: Math.round(buf[138]),
    audibleStep: Math.round(buf[139]),
    freezeStart: Math.round(buf[140]),
    running: (flags & 1) !== 0,
    frozen: (flags & 2) !== 0,
    fill: (flags & 4) !== 0,
    kickDrop: (flags & 8) !== 0,
    square: (flags & 16) !== 0,
    muteBd: (flags & 32) !== 0,
    muteSd: (flags & 64) !== 0,
    muteHh: (flags & 128) !== 0,
    muteBass: (flags & 256) !== 0,
    bpm: buf[142],
    swing: buf[143],
    chaos: buf[144],
    density: [buf[145], buf[146], buf[147], buf[148]],
    leds: Math.round(buf[149]) & ((1 << N_LEDS) - 1),
    freezeLen: Math.round(buf[150]),
    levels,
    fireW,
    accW,
  };
}

function setup() {
  createCanvas(windowWidth, Math.max(560, windowHeight));
  textFont("monospace");
}

function windowResized() {
  resizeCanvas(windowWidth, Math.max(560, windowHeight));
}

function draw() {
  background(28, 28, 32);
  const raw = Bela.data.buffers[0];
  const s = parseBuffer(raw);
  if (!s) {
    fill(200);
    textSize(18);
    textAlign(CENTER, CENTER);
    text("Waiting for Bela…", width / 2, height / 2);
    return;
  }
  state = s;

  const margin = 16;
  const topH = 58;
  const gap = 12;
  const stack = width < 1000;
  const panelW = stack ? width - 2 * margin : (width - 2 * margin - gap) / 2;
  const avail = height - 2 * margin - topH - (stack ? gap : 0);
  // Stacked: give map roughly half so the 5×5 stays large; side-by-side: full column height.
  const mapH = stack ? Math.floor(avail * 0.48) : avail;
  const patH = stack ? avail - mapH : avail;

  let mapX, mapY, patX, patY;
  if (stack) {
    // Pattern on top, map below when narrow.
    patX = margin;
    patY = margin + topH;
    mapX = margin;
    mapY = patY + patH + gap;
  } else {
    mapX = margin;
    mapY = margin + topH;
    patX = margin + panelW + gap;
    patY = mapY;
  }

  drawReadout(margin, 8, s);
  drawLeds(margin, 30, Math.min(320, width - 2 * margin), s);
  drawMap(mapX, mapY, panelW, mapH, s);
  drawPattern(patX, patY, panelW, patH, s);
}

function drawReadout(x, y, s) {
  fill(180);
  textSize(13);
  textAlign(LEFT, TOP);
  const run = s.running ? "RUN" : "STOP";
  const frz = s.frozen ? ` FREEZE ${s.freezeLen}` : "";
  const fillTag = s.fill ? " FILL" : "";
  text(
    `${run}${frz}${fillTag}  BPM ${s.bpm.toFixed(0)}  swing ${(s.swing / 255).toFixed(2)}  chaos ${(s.chaos / 255).toFixed(2)}  dens ${s.density.map((d) => (d / 255).toFixed(2)).join(" ")}`,
    x,
    y,
  );
}

function drawLeds(x, y, w, s) {
  const gap = 6;
  const d = Math.min(18, (w - gap * (N_LEDS - 1)) / N_LEDS);
  for (let i = 0; i < N_LEDS; ++i) {
    const on = (s.leds & (1 << i)) !== 0;
    const cx = x + i * (d + gap) + d / 2;
    const cy = y + d / 2;
    if (on) {
      fill(255, 210, 70);
      stroke(255, 240, 160);
      strokeWeight(1.5);
    } else {
      fill(48, 48, 52);
      stroke(70);
      strokeWeight(1);
    }
    circle(cx, cy, d);
  }
  fill(110);
  noStroke();
  textSize(11);
  textAlign(LEFT, CENTER);
  text("Pepper LEDs", x + N_LEDS * (d + gap) + 4, y + d / 2);
}

function drawMap(x, y, w, h, s) {
  fill(40);
  noStroke();
  rect(x, y, w, h, 6);
  const labelPad = 24;
  const pad = 12;
  const cell = Math.min(w - pad * 2, h - labelPad - pad) / DRUM_MAP.length;
  const ox = x + (w - cell * DRUM_MAP.length) / 2;
  const oy = y + (h - labelPad - cell * DRUM_MAP.length) / 2;
  for (let j = 0; j < DRUM_MAP.length; j++) {
    for (let i = 0; i < DRUM_MAP.length; i++) {
      const cx = ox + i * cell + cell / 2;
      const cy = oy + j * cell + cell / 2;
      const id = DRUM_MAP[j][i];
      fill(55);
      stroke(70);
      strokeWeight(1);
      rect(ox + i * cell, oy + j * cell, cell - 2, cell - 2, 3);
      fill(200);
      noStroke();
      textAlign(CENTER, CENTER);
      textSize(Math.min(28, cell * 0.42));
      text(id, cx, cy);
    }
  }
  const xi = Math.max(0, Math.min(4, Math.floor((s.mapX / 255) * 5)));
  const yi = Math.max(0, Math.min(4, Math.floor((s.mapY / 255) * 5)));
  const mx = ox + xi * cell + cell / 2;
  const my = oy + yi * cell + cell / 2;
  const r = cell * 0.22;
  if (s.square) {
    fill(255, 200, 80);
    noStroke();
    circle(mx, my, r * 1.2);
  } else {
    fill(100, 200, 255);
    noStroke();
    circle(mx, my, r * 1.2);
  }
  fill(140);
  textAlign(LEFT, BOTTOM);
  textSize(12);
  text("5×5 map (node #)", x + 8, y + h - 8);
}

function drawPattern(x, y, w, h, s) {
  fill(40);
  noStroke();
  rect(x, y, w, h, 6);
  const laneH = (h - 50) / 4;
  const stepW = (w - 52) / 32;
  const ox = x + 40;
  const oy = y + 28;
  textSize(12);
  textAlign(LEFT, TOP);
  fill(130);
  text("32-step pattern", x + 8, y + 8);

  for (let p = 0; p < 4; p++) {
    const ly = oy + p * laneH;
    let mute = false;
    if (p === 0 && s.muteBd) mute = true;
    if (p === 1 && s.muteSd) mute = true;
    if (p === 2 && s.muteHh) mute = true;
    if (p === 3 && s.muteBass) mute = true;
    fill(mute ? 90 : 200);
    textAlign(RIGHT, CENTER);
    text(PARTS[p], ox - 8, ly + laneH / 2);
    for (let st = 0; st < 32; st++) {
      const idx = p * 32 + st;
      const lvl = s.levels[idx];
      const fires = bitAt(s.fireW, idx);
      const acc = bitAt(s.accW, idx);
      const sx = ox + st * stepW;
      const isHead = st === s.audibleStep;
      let inFreezeLoop = false;
      if (s.frozen) {
        const rel = (st - s.freezeStart + 32) % 32;
        if (rel < s.freezeLen) inFreezeLoop = true;
      }
      if (st % 8 === 0) {
        stroke(70);
        strokeWeight(1);
        line(sx, ly, sx, ly + laneH - 6);
      }
      const bright = mute ? 0.15 : lvl / 255;
      fill(bright * 220, bright * 180, 60, mute ? 80 : 255);
      noStroke();
      const pad = 1;
      rect(sx + pad, ly + 4, stepW - pad * 2, laneH - 8, 2);
      if (fires && !mute) {
        fill(255, 245, 200);
        rect(sx + pad, ly + 4, stepW - pad * 2, laneH - 8, 2);
      }
      if (acc && !mute) {
        fill(255, 80, 80);
        circle(sx + stepW - 4, ly + 8, 5);
      }
      if (isHead) {
        noFill();
        stroke(255, 255, 255);
        strokeWeight(2);
        rect(sx + 0.5, ly + 2, stepW - 1, laneH - 4, 2);
      }
      if (inFreezeLoop && !isHead) {
        fill(255, 255, 255, 25);
        noStroke();
        rect(sx, ly + 3, stepW, laneH - 6);
      }
    }
  }
  if (s.fill) {
    fill(255, 200, 80);
    textAlign(RIGHT, BOTTOM);
    text("fill (Bar)", x + w - 10, y + h - 8);
  }
}