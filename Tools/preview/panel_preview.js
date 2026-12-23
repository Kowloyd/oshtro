// =============================================================================
//  OSHTRO — panel_preview.js
//  Browser re-implementation of the JUCE front-panel drawing (VintageKnob,
//  BacklitButton, PilotLamp, PresetBar, PanelBackground), driven by the same
//  LayoutSpec JSON the plugin uses. For design review without a JUCE build.
//  Interactive: drag knobs, double-click to reset, click buttons, switch layers.
// =============================================================================
/* global LAYOUT */
(function () {
  const P = {
    panel: '#4e5658', panelLight: '#5a6365', panelShadow: '#3e4344', background: '#2e3132', glass: '#1b1d1d',
    metal: '#9c9e9e', metalLight: '#c9cbcc', metalDark: '#5d6061',
    knob: '#1e1e1e', knobTop: '#30302e', knobEdge: '#121212',
    legend: '#e9e7e0', legendDim: '#b9bab4', engrave: '#2a2e2f',
    lampRed: '#d56d6d', lampBody: '#9c2f29', lampOff: '#4a2321',
    cream: '#efe6cf', creamShade: '#cfc5ab', creamLit: '#fff6dd', backlight: '#ffe3a3', capText: '#3b3a35',
  };
  const FONT = '"Helvetica Neue", "Arial Narrow", Arial, sans-serif';
  const KNOB_START = Math.PI * 7 / 6, KNOB_END = Math.PI * 17 / 6;
  const HALO = 7;

  const canvas = document.getElementById('panel');
  const W = LAYOUT.width, H = LAYOUT.height, S = 2;
  canvas.width = W * S; canvas.height = H * S;
  canvas.style.width = W + 'px'; canvas.style.height = H + 'px';
  const g = canvas.getContext('2d');

  let selectedLayer = 0;
  let hover = null, drag = null;
  const state = { learn: false, voices: 6, lamp: 1.0 };

  // ---------------------------------------------------------------- helpers
  const polar = (cx, cy, r, a) => [cx + r * Math.sin(a), cy - r * Math.cos(a)];
  function rgba(hex, a) {
    const n = parseInt(hex.slice(1), 16);
    return `rgba(${(n >> 16) & 255},${(n >> 8) & 255},${n & 255},${a})`;
  }
  function mix(h1, h2, t) {
    const a = parseInt(h1.slice(1), 16), b = parseInt(h2.slice(1), 16);
    const c = (s) => Math.round(((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t);
    return `rgb(${c(16)},${c(8)},${c(0)})`;
  }
  function font(size, bold = true, spacing = 0.06) {
    g.font = `${bold ? '700' : '400'} ${size}px ${FONT}`;
    g.letterSpacing = (size * spacing).toFixed(2) + 'px';
  }
  function engraved(text, x, y, size, colour, align = 'center') {
    font(size, true, 0.03);
    g.textAlign = align; g.textBaseline = 'middle';
    g.fillStyle = rgba(P.engrave, 0.8); g.fillText(text, x, y + 1);
    g.fillStyle = colour; g.fillText(text, x, y);
  }
  function rrect(x, y, w, h, r) {
    g.beginPath(); g.roundRect(x, y, w, h, r);
  }
  function line(x0, y0, x1, y1, w, c) {
    g.strokeStyle = c; g.lineWidth = w; g.lineCap = 'round';
    g.beginPath(); g.moveTo(x0, y0); g.lineTo(x1, y1); g.stroke();
  }
  function shadowed(fn, blur, dx, dy, alpha) {
    g.save(); g.shadowColor = `rgba(0,0,0,${alpha})`; g.shadowBlur = blur * S; g.shadowOffsetX = dx * S; g.shadowOffsetY = dy * S;
    fn(); g.restore();
  }

  // ---------------------------------------------------------------- texture
  const texture = document.createElement('canvas');
  texture.width = W * S; texture.height = H * S;
  (function () {
    const t = texture.getContext('2d');
    const img = t.createImageData(W * S, H * S);
    let seed = 0x0517a0;
    const rnd = () => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return ((seed >>> 0) % 9) - 4; };
    const rows = []; for (let y = 0; y < H * S; y++) rows.push(rnd() / 2);
    for (let y = 0; y < H * S; y++) for (let x = 0; x < W * S; x++) {
      const dx = (x / S - W / 2) / (W / 2), dy = (y / S - H / 2) / (H / 2);
      const v = rnd() + rows[y] - 6 * (dx * dx * 0.6 + dy * dy * 0.4);
      const i = (y * W * S + x) * 4;
      img.data[i] = 0x4e + v; img.data[i + 1] = 0x56 + v; img.data[i + 2] = 0x58 + v; img.data[i + 3] = 255;
    }
    t.putImageData(img, 0, 0);
  })();

  // ---------------------------------------------------------------- panel parts
  function screw(cx, cy, r, ang) {
    g.fillStyle = 'rgba(0,0,0,0.45)'; g.beginPath(); g.arc(cx + 0.6, cy + 1.2, r + 1, 0, 7); g.fill();
    const gr = g.createLinearGradient(cx - r, cy - r, cx + r, cy + r);
    gr.addColorStop(0, P.metalLight); gr.addColorStop(1, P.metalDark);
    g.fillStyle = gr; g.beginPath(); g.arc(cx, cy, r, 0, 7); g.fill();
    g.strokeStyle = 'rgba(0,0,0,0.35)'; g.lineWidth = 0.8; g.stroke();
    const dx = Math.cos(ang) * r * 0.8, dy = Math.sin(ang) * r * 0.8;
    line(cx - dx, cy - dy, cx + dx, cy + dy, Math.max(1.4, r * 0.28), '#2b2d2e');
    line(cx - dx, cy - dy + 1, cx + dx, cy + dy + 1, 0.6, 'rgba(255,255,255,0.35)');
  }

  function engravedTitle(text, x, y, w, size) {
    font(size);
    const tw = g.measureText(text).width + 14;
    const cy = y + 8, cx = x + w / 2;
    for (const side of [-1, 1]) {
      const x0 = side < 0 ? x + 4 : cx + tw / 2, x1 = side < 0 ? cx - tw / 2 : x + w - 4;
      if (x1 - x0 < 4) continue;
      line(x0, cy, x1, cy, 1, rgba(P.engrave, 0.9));
      line(x0, cy + 1, x1, cy + 1, 0.8, rgba('#6c7577', 0.7));
    }
    engraved(text, cx, cy, size, P.legend);
  }

  function drawBackground() {
    g.drawImage(texture, 0, 0, W, H);
    for (const x of [0, W - 30]) {
      g.fillStyle = 'rgba(0,0,0,0.10)'; g.fillRect(x, 0, 30, H);
      line(x < 1 ? 30 : x, 0, x < 1 ? 30 : x, H, 1, rgba(P.engrave, 0.6));
      for (const y of [150, 610]) {
        const sx = x < 1 ? -6 : x + 12;
        rrect(sx, y - 6, 24, 12, 6); g.fillStyle = '#121414'; g.fill();
        rrect(sx, y - 5, 24, 12, 6); g.strokeStyle = 'rgba(255,255,255,0.18)'; g.lineWidth = 0.8; g.stroke();
      }
      screw(x + 15, 38, 6, 0.35); screw(x + 15, 380, 6, 1.9); screw(x + 15, H - 38, 6, 2.6);
    }
    // brand plate
    const b = LAYOUT.brandPlate;
    const ex = b.x + 22, ey = b.y + b.h / 2;
    const hex = new Path2D(), wave = new Path2D();
    for (let i = 0; i < 6; i++) {
      const a = Math.PI / 3 * i + Math.PI / 6;
      const px = ex + 17 * Math.cos(a), py = ey + 17 * Math.sin(a);
      i ? hex.lineTo(px, py) : hex.moveTo(px, py);
    }
    hex.closePath();
    for (let i = 0; i <= 24; i++) {
      const t = i / 24, px = ex - 12 + t * 24, py = ey - 7 * Math.sin(t * Math.PI * 2);
      i ? wave.lineTo(px, py) : wave.moveTo(px, py);
    }
    g.lineWidth = 1.6;
    g.save(); g.translate(0, 1); g.strokeStyle = P.engrave; g.stroke(hex); g.stroke(wave); g.restore();
    g.strokeStyle = P.legend; g.stroke(hex); g.stroke(wave);
    const tx = b.x + 52;
    font(22, true, 0.32); g.textAlign = 'left'; g.textBaseline = 'alphabetic';
    g.fillStyle = P.engrave; g.fillText('OSHTRO', tx, b.y + 24 + 1); g.fillStyle = P.legend; g.fillText('OSHTRO', tx, b.y + 24);
    font(8.5, true, 0.14); g.textBaseline = 'middle'; g.fillText('DUAL LAYER POLYPHONIC SYNTHESIZER', tx, b.y + 30.5);
    font(8, true, 0.2); g.fillStyle = P.legendDim; g.fillText('MODEL OS-80', tx, b.y + 42.5);
    // captions + dividers
    engraved('MIDI', LAYOUT.midiLamp.x + 12, LAYOUT.midiLamp.y + 27, 8.5, P.legend);
    for (const y of [69, 451]) {
      line(38, y, W - 38, y, 1.2, rgba(P.engrave, 0.9));
      line(38, y + 1.2, W - 38, y + 1.2, 0.8, 'rgba(112,122,124,0.6)');
    }
    for (const s of LAYOUT.sections) {
      const r = s.bounds;
      if (s.title === 'LAYER') {
        rrect(r.x, r.y, r.w, r.h, 5); g.fillStyle = 'rgba(0,0,0,0.14)'; g.fill();
        g.strokeStyle = rgba(P.engrave, 0.8); g.lineWidth = 1; g.stroke();
      }
      if (!s.title) continue;   // untitled header switches (e.g. MPE)
      engravedTitle(s.title, r.x, r.y, r.w, 10);
      if (r.x + r.w < W - 40) {
        const x = r.x + r.w + 3;
        line(x, r.y + 20, x, r.y + r.h - 6, 1, rgba(P.engrave, 0.55));
        line(x + 1, r.y + 20, x + 1, r.y + r.h - 6, 0.6, 'rgba(110,120,122,0.45)');
      }
    }
  }

  // ---------------------------------------------------------------- knobs
  function knobBody(cx, cy, R, angle, large) {
    shadowed(() => { g.fillStyle = '#000'; g.beginPath(); g.arc(cx, cy, R, 0, 7); g.fill(); }, R * 0.35 + 3, 1, 3, 0.55);
    const flutes = large ? 28 : 22;
    const skirt = new Path2D();
    for (let i = 0; i <= flutes * 2; i++) {
      const a = angle + i * Math.PI / flutes;
      const rr = i % 2 === 0 ? R : R - Math.max(1.2, R * 0.06);
      const [px, py] = polar(cx, cy, rr, a);
      i ? skirt.lineTo(px, py) : skirt.moveTo(px, py);
    }
    skirt.closePath();
    let gr = g.createLinearGradient(cx - R, cy - R, cx + R, cy + R);
    gr.addColorStop(0, '#3d3d3b'); gr.addColorStop(1, P.knobEdge);
    g.fillStyle = gr; g.fill(skirt);
    g.strokeStyle = 'rgba(0,0,0,0.6)'; g.lineWidth = 0.8; g.stroke(skirt);
    const capR = R * 0.8;
    gr = g.createRadialGradient(cx - capR * 0.45, cy - capR * 0.55, 0, cx - capR * 0.45, cy - capR * 0.55, capR * 1.9);
    gr.addColorStop(0, '#4a4a47'); gr.addColorStop(1, '#141414');
    g.fillStyle = gr; g.beginPath(); g.arc(cx, cy, capR, 0, 7); g.fill();
    gr = g.createLinearGradient(cx - capR, cy - capR, cx + capR, cy + capR);
    gr.addColorStop(0, 'rgba(255,255,255,0.22)'); gr.addColorStop(1, 'rgba(0,0,0,0.5)');
    g.strokeStyle = gr; g.lineWidth = 1.2; g.beginPath(); g.arc(cx, cy, capR - 0.6, 0, 7); g.stroke();
    const sx = cx - capR * 0.18, sy = cy - capR * 0.48;
    gr = g.createRadialGradient(sx, sy, 0, sx, sy, capR * 0.6);
    gr.addColorStop(0, 'rgba(255,255,255,0.16)'); gr.addColorStop(1, 'rgba(255,255,255,0)');
    g.fillStyle = gr; g.beginPath(); g.ellipse(sx, sy, capR * 0.55, capR * 0.28, 0, 0, 7); g.fill();
    const lw = Math.max(1.6, R * 0.085);
    const [x0, y0] = polar(cx, cy, capR * 0.3, angle), [x1, y1] = polar(cx, cy, R * 0.97, angle);
    line(x0, y0 + 0.8, x1, y1 + 0.8, lw, 'rgba(0,0,0,0.5)');
    line(x0, y0, x1, y1, lw, P.legend);
  }

  function selectorBody(cx, cy, R, angle) {
    shadowed(() => { g.fillStyle = P.knobEdge; g.beginPath(); g.arc(cx, cy, R * 0.65, 0, 7); g.fill(); }, 6, 1, 3, 0.55);
    const tipLen = R * 1.02, tailLen = R * 0.72, baseW = R * 0.36, tipW = R * 0.17;
    g.save(); g.translate(cx, cy); g.rotate(angle);
    const bar = new Path2D();
    bar.moveTo(-tipW, -tipLen); bar.quadraticCurveTo(0, -tipLen - tipW * 1.2, tipW, -tipLen);
    bar.lineTo(baseW, 0); bar.lineTo(baseW * 0.8, tailLen);
    bar.quadraticCurveTo(0, tailLen + baseW * 0.7, -baseW * 0.8, tailLen); bar.lineTo(-baseW, 0); bar.closePath();
    g.restore();
    g.save(); g.translate(cx, cy); g.rotate(angle);
    shadowed(() => { g.fillStyle = '#000'; g.fill(bar); }, 5, 1, 2, 0.6);
    const gr = g.createLinearGradient(-R, -R, R, R);
    gr.addColorStop(0, '#4a4f54'); gr.addColorStop(1, '#17191b');
    g.fillStyle = gr; g.fill(bar);
    g.strokeStyle = 'rgba(255,255,255,0.12)'; g.lineWidth = 1; g.stroke(bar);
    g.restore();
    const [x0, y0] = polar(cx, cy, R * 0.25, angle), [x1, y1] = polar(cx, cy, R * 0.92, angle);
    line(x0, y0, x1, y1, Math.max(1.5, R * 0.09), P.legend);
  }

  function selectorArc(n) {
    const spread = Math.min(Math.PI * 5 / 3, (Math.max(2, n) - 1) * Math.PI * 0.3);
    return [Math.PI * 2 - spread / 2, Math.PI * 2 + spread / 2];
  }

  function drawKnobControl(c) {
    const k = c.knob, R = k.w / 2, cx = k.x + R, cy = k.y + R;
    const layer = c.perLayer ? selectedLayer : 0;
    const norm = c.norm[layer];
    const isSel = c.type === 'selector';
    const [a0, a1] = isSel ? selectorArc(c.choices.length) : [KNOB_START, KNOB_END];
    const angle = a0 + norm * (a1 - a0);

    if (isSel) {
      const n = c.choices.length, cur = Math.round(norm * (n - 1));
      for (let i = 0; i < n; i++) {
        const a = a0 + (a1 - a0) * i / (n - 1);
        const [t0x, t0y] = polar(cx, cy, R + 2, a), [t1x, t1y] = polar(cx, cy, R + 5, a);
        line(t0x, t0y, t1x, t1y, 1, rgba(P.legend, 0.8));
        const [px, py] = polar(cx, cy, R + 11, a);
        font(8); const w = 8 + 5.6 * c.choices[i].length;
        engraved(c.choices[i], px + Math.sin(a) * w * 0.32, py - 1, 8, i === cur ? P.backlight : P.legendDim);
      }
    } else {
      for (let i = 0; i <= 10; i++) {
        const a = a0 + (a1 - a0) * i / 10, major = i % 5 === 0;
        const [t0x, t0y] = polar(cx, cy, R + 2.5, a), [t1x, t1y] = polar(cx, cy, R + (major ? 6.5 : 5), a);
        line(t0x, t0y, t1x, t1y, major ? 1.3 : 1, rgba(P.legend, major ? 0.95 : 0.6));
      }
      if (c.type !== 'knobS') {
        const fh = c.type === 'knobL' ? 9 : 8;
        if (c.bipolar) {
          ['-', '0', '+'].forEach((m, i) => {
            const [px, py] = polar(cx, cy, R + 11.5, a0 + (a1 - a0) * 0.5 * i);
            engraved(m, px, py, fh + 1, P.legend);
          });
        } else {
          const step = c.type === 'knobL' ? 1 : 5;
          for (let i = 0; i <= 10; i += step) {
            const [px, py] = polar(cx, cy, R + 11.5, a0 + (a1 - a0) * i / 10);
            engraved(String(i), px, py, fh, P.legend);
          }
        }
      }
    }
    if (isSel) selectorBody(cx, cy, R, angle); else knobBody(cx, cy, R, angle, c.type === 'knobL');
    const b = c.bounds;
    const showValue = hover === c || drag?.c === c;
    if (showValue) engraved(c.value[layer], b.x + b.w / 2, b.y + b.h - 6, 10.5, P.backlight);
    else engraved(c.label, b.x + b.w / 2, b.y + b.h - 6, c.type === 'knobS' ? 8.5 : 9, P.legend);
  }

  // ---------------------------------------------------------------- cream back-lit caps
  function cap(x, y, w, h, lit, text, sub, glow = 1) {
    const corner = 3;
    if (lit) {
      const cx = x + w / 2, cy = y + h / 2;
      const gr = g.createRadialGradient(cx, cy, 0, cx, cy, w / 2 + HALO);
      gr.addColorStop(0, rgba(P.backlight, 0.55 * glow)); gr.addColorStop(1, rgba(P.backlight, 0));
      g.fillStyle = gr; rrect(x - HALO, y - HALO, w + 2 * HALO, h + 2 * HALO, corner + HALO); g.fill();
    }
    rrect(x - 1.5, y - 0.5, w + 3, h + 3, corner + 1); g.fillStyle = 'rgba(0,0,0,0.55)'; g.fill();
    rrect(x - 1.5, y - 1.5, w + 3, h + 3, corner + 1); g.fillStyle = '#2b2f30'; g.fill();
    let gr = g.createLinearGradient(0, y, 0, y + h);
    if (lit) { gr.addColorStop(0, mix(P.creamLit, P.backlight, 0.25 * glow)); gr.addColorStop(1, mix(P.backlight, P.cream, 0.35)); }
    else { gr.addColorStop(0, '#e8dfc9'); gr.addColorStop(1, P.creamShade); }
    rrect(x, y, w, h, corner); g.fillStyle = gr; g.fill();
    if (lit) {
      const cx = x + w / 2, cy = y + h / 2;
      gr = g.createRadialGradient(cx, cy, 0, cx, cy, w * 0.55);
      gr.addColorStop(0, `rgba(255,255,255,${0.55 * glow})`); gr.addColorStop(1, 'rgba(255,255,255,0)');
      rrect(x + 1, y + 1, w - 2, h - 2, corner); g.fillStyle = gr; g.fill();
    }
    line(x + corner, y + 0.8, x + w - corner, y + 0.8, 1, `rgba(255,255,255,${lit ? 0.7 : 0.45})`);
    rrect(x, y, w, h, corner); g.strokeStyle = rgba(P.capText, 0.45); g.lineWidth = 0.8; g.stroke();
    const ink = lit ? '#5a4520' : P.capText;
    g.fillStyle = ink; g.textAlign = 'center'; g.textBaseline = 'middle';
    if (!sub) { font(Math.min(12, Math.max(8, h * 0.36))); g.fillText(text, x + w / 2, y + h / 2 + 0.5); }
    else {
      font(Math.min(15, Math.max(9, h * 0.34))); g.fillText(text, x + w / 2, y + h * 0.36);
      font(Math.min(10, Math.max(7.5, h * 0.22))); g.fillText(sub, x + w / 2, y + h * 0.72);
    }
  }

  function lamp(x, y, w, h, b) {
    const cx = x + w / 2, cy = y + h / 2, R = Math.min(w, h) / 2 - 2;
    if (b > 0.02) {
      const gr = g.createRadialGradient(cx, cy, 0, cx, cy, R * 1.9);
      gr.addColorStop(0, rgba(P.lampRed, 0.55 * b)); gr.addColorStop(1, rgba(P.lampRed, 0));
      g.fillStyle = gr; g.beginPath(); g.arc(cx, cy, R * 1.9, 0, 7); g.fill();
    }
    let gr = g.createLinearGradient(cx - R, cy - R, cx + R, cy + R);
    gr.addColorStop(0, P.metalLight); gr.addColorStop(1, P.metalDark);
    g.fillStyle = gr; g.beginPath(); g.arc(cx, cy, R, 0, 7); g.fill();
    gr = g.createRadialGradient(cx - R * 0.15, cy - R * 0.15, 0, cx - R * 0.15, cy - R * 0.15, R * 0.95);
    gr.addColorStop(0, mix(P.lampOff, '#ff9a8f', b)); gr.addColorStop(1, mix('#2c1514', P.lampBody, b));
    g.fillStyle = gr; g.beginPath(); g.arc(cx, cy, R * 0.78, 0, 7); g.fill();
    g.fillStyle = `rgba(255,255,255,${0.35 + 0.3 * b})`;
    g.beginPath(); g.ellipse(cx - R * 0.25, cy - R * 0.32, R * 0.27, R * 0.17, 0, 0, 7); g.fill();
  }

  function voiceMeter(r, active) {
    engraved('VOICES', r.x + r.w / 2, r.y + r.h - 5, 8.5, P.legend);
    const gap = 2, cw = (r.w - gap * 7) / 8, ch = (r.h - 11 - gap) / 2;
    for (let i = 0; i < 16; i++) {
      const x = r.x + (i % 8) * (cw + gap), y = r.y + Math.floor(i / 8) * (ch + gap);
      rrect(x - 1, y - 1, cw + 2, ch + 2, 2); g.fillStyle = 'rgba(0,0,0,0.5)'; g.fill();
      if (i < active) { rrect(x - 2, y - 2, cw + 4, ch + 4, 3); g.fillStyle = rgba(P.backlight, 0.35); g.fill(); g.fillStyle = P.creamLit; }
      else g.fillStyle = i < 8 ? '#8e8775' : P.panelShadow;
      rrect(x, y, cw, ch, 1.5); g.fill();
    }
  }

  function presetBar(r) {
    const dx = r.x + 34 + 4, dw = r.w - 34 - 34 - 3 * 46 - 8, dy = r.y + 2, dh = r.h - 4;
    rrect(dx - 2.5, dy - 1.5, dw + 5, dh + 5, 4); g.fillStyle = 'rgba(0,0,0,0.5)'; g.fill();
    let gr = g.createLinearGradient(0, dy - 2, 0, dy + dh + 2);
    gr.addColorStop(0, P.metalLight); gr.addColorStop(1, P.metalDark);
    rrect(dx - 2, dy - 2, dw + 4, dh + 4, 4); g.fillStyle = gr; g.fill();
    rrect(dx, dy, dw, dh, 3); g.fillStyle = P.glass; g.fill();
    gr = g.createRadialGradient(dx + dw / 2, dy + dh / 2, 0, dx + dw / 2, dy + dh / 2, dw / 2);
    gr.addColorStop(0, rgba(P.backlight, 0.10)); gr.addColorStop(1, rgba(P.backlight, 0));
    rrect(dx, dy, dw, dh, 3); g.fillStyle = gr; g.fill();
    font(9); g.textAlign = 'left'; g.textBaseline = 'middle'; g.fillStyle = rgba(P.backlight, 0.7);
    g.fillText((LAYOUT.presetCategory || 'BRASS').toUpperCase() + '  /  FACTORY', dx + 10, dy + 9.5);
    g.font = `700 15px "DejaVu Sans Mono", Menlo, Consolas, monospace`; g.letterSpacing = '0px'; g.fillStyle = P.backlight;
    g.fillText(LAYOUT.presetName || 'Blade Brass', dx + 10, dy + dh / 2 + 6);
    gr = g.createLinearGradient(0, dy, 0, dy + dh / 2);
    gr.addColorStop(0, 'rgba(255,255,255,0.08)'); gr.addColorStop(1, 'rgba(255,255,255,0)');
    rrect(dx, dy, dw, dh / 2, 3); g.fillStyle = gr; g.fill();
    const h = r.h;
    cap(r.x + 7 - 2 + 0, r.y + 7 - 2, 34 - 10 + 0, h - 10, false, '<');
    let x = r.x + r.w - 34 - 3 * 46;
    cap(x + 5, r.y + 5, 24, h - 10, false, '>'); x += 34;
    for (const t of ['SAVE', 'REN', 'DEL']) { cap(x + 7, r.y + 7, 32, h - 14, false, t); x += 46; }
  }

  // ---------------------------------------------------------------- scene
  const controls = [];
  for (const s of LAYOUT.sections) for (const c of s.controls) { c.perLayer = s.perLayer; c.section = s.title; controls.push(c); }

  function draw() {
    g.setTransform(S, 0, 0, S, 0, 0);
    drawBackground();
    presetBar(LAYOUT.presetBar);
    const lb = LAYOUT.learnButton; cap(lb.x, lb.y, lb.w, lb.h, state.learn, 'LEARN');
    voiceMeter(LAYOUT.voiceMeter, state.voices);
    const ml = LAYOUT.midiLamp; lamp(ml.x, ml.y, ml.w, ml.h, state.lamp);
    for (const c of controls) {
      if (c.type === 'layerSelect') { const k = c.knob; cap(k.x, k.y, k.w, k.h, c.layer === selectedLayer, c.layer === 0 ? 'I' : 'II', c.layer === 0 ? 'UPPER' : 'LOWER'); }
      else if (c.type === 'toggle') { const k = c.knob; cap(k.x, k.y, k.w, k.h, c.norm[0] > 0.5, c.label); }
      else drawKnobControl(c);
    }
  }

  // ---------------------------------------------------------------- interaction
  function hit(x, y) {
    for (const c of controls) { const b = c.bounds; if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return c; }
    return null;
  }
  function fmt(c, n) {
    if (c.choices.length) return c.choices[Math.round(n * (c.choices.length - 1))];
    const v = c.min + (c.max - c.min) * n;
    return (Math.abs(v) >= 100 ? v.toFixed(0) : v.toFixed(2));
  }
  canvas.addEventListener('mousemove', (e) => {
    const r = canvas.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
    if (drag) {
      const layer = drag.c.perLayer ? selectedLayer : 0;
      const n = Math.min(1, Math.max(0, drag.start - (y - drag.y) / (drag.c.type === 'selector' ? 60 : 220)));
      drag.c.norm[layer] = drag.c.type === 'selector' ? Math.round(n * (drag.c.choices.length - 1)) / (drag.c.choices.length - 1) : n;
      drag.c.value[layer] = fmt(drag.c, drag.c.norm[layer]);
      draw(); return;
    }
    const h = hit(x, y); if (h !== hover) { hover = h; draw(); }
  });
  canvas.addEventListener('mousedown', (e) => {
    const r = canvas.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
    const c = hit(x, y);
    const lb = LAYOUT.learnButton;
    if (x >= lb.x && x < lb.x + lb.w && y >= lb.y && y < lb.y + lb.h) { state.learn = !state.learn; draw(); return; }
    if (!c) return;
    if (c.type === 'layerSelect') { selectedLayer = c.layer; draw(); return; }
    if (c.type === 'toggle') { c.norm[0] = c.norm[0] > 0.5 ? 0 : 1; draw(); return; }
    drag = { c, y, start: c.norm[c.perLayer ? selectedLayer : 0] };
  });
  window.addEventListener('mouseup', () => { drag = null; draw(); });
  canvas.addEventListener('dblclick', () => {
    if (!hover || hover.min === undefined) return;
    const layer = hover.perLayer ? selectedLayer : 0;
    hover.norm[layer] = hover.defNorm ?? hover.norm[layer];
    draw();
  });

  draw();
  window.__drawn = true;
})();
