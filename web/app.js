(() => {
  const canvas = document.getElementById("worldCanvas");
  const ctx = canvas.getContext("2d", { alpha: false });

  const GRID_N = 128;
  const WORLD_SIZE = 1200.0;
  const CELL_SIZE = WORLD_SIZE / GRID_N;

  const HUMAN_NAMES = [
    "IVA", "KAI", "MIRA", "SOL", "TARA", "OREN", "LYA", "DAX",
    "NOA", "ZIA", "ARI", "LENA", "SORA", "FINN", "KORA", "ELIO"
  ];

  function getDisplayName(c) {
    if (c.species_tag === 0) {
      if (c.id >= 1 && c.id <= HUMAN_NAMES.length) return HUMAN_NAMES[c.id - 1];
      return `GEN${c.generation}-#${c.id}`;
    }
    if (c.species_tag === 1) return `Wolf #${c.id}`;
    if (c.species_tag === 2) return `Cat #${c.id}`;
    if (c.species_tag === 3) return `Deer #${c.id}`;
    return `Bird #${c.id}`;
  }

  let terrainData = null;
  let terrainCanvas = document.createElement("canvas");
  terrainCanvas.width = GRID_N;
  terrainCanvas.height = GRID_N;
  let terrainCtx = terrainCanvas.getContext("2d");

  let latestFrame = null;
  let selectedId = null;
  let selectedMind = null;
  let lastMindFetch = 0;
  let lastLexFetch = 0;
  let cachedLexicon = [];
  let lightningMode = false;

  // Start camera right in the fertile valley at ~20 px/m matching lush 2.5D character scale
  const cam = { x: 505, y: 585, zoom: 20.0 };
  let dragging = false;
  let dragStart = { x: 0, y: 0, cx: 0, cy: 0 };
  let dragMoved = false;

  const chkFollow = document.getElementById("chkFollow");
  const chkBubbles = document.getElementById("chkBubbles");

  function resizeCanvas() {
    canvas.width = Math.max(320, window.innerWidth);
    canvas.height = Math.max(240, window.innerHeight);
  }
  window.addEventListener("resize", resizeCanvas);
  resizeCanvas();

  function worldToScreen(wx, wy) {
    return [
      (wx - cam.x) * cam.zoom + canvas.width * 0.5,
      (wy - cam.y) * cam.zoom + canvas.height * 0.5,
    ];
  }

  function screenToWorld(sx, sy) {
    return [
      (sx - canvas.width * 0.5) / cam.zoom + cam.x,
      (sy - canvas.height * 0.5) / cam.zoom + cam.y,
    ];
  }

  function hash2(x, y) {
    let n = (x * 374761393 + y * 668265263) | 0;
    n = (n ^ (n >> 13)) * 1274126177;
    return ((n ^ (n >> 16)) >>> 0) / 4294967295;
  }

  function rebuildTerrainImage() {
    if (!terrainData) return;
    const img = terrainCtx.createImageData(GRID_N, GRID_N);
    const d = img.data;

    const isNearWater = (gx, gy) => {
      for (let dy = -1; dy <= 1; dy++) {
        for (let dx = -1; dx <= 1; dx++) {
          const nx = Math.max(0, Math.min(GRID_N - 1, gx + dx));
          const ny = Math.max(0, Math.min(GRID_N - 1, gy + dy));
          if (terrainData[ny * GRID_N + nx][1] > 0.08) return true;
        }
      }
      return false;
    };

    for (let gy = 0; gy < GRID_N; gy++) {
      for (let gx = 0; gx < GRID_N; gx++) {
        const i = gy * GRID_N + gx;
        const [elev, water, tempK, veg] = terrainData[i];
        let r, g, b;

        if (water > 0.06) {
          const depth = Math.min(1, water / 1.8);
          r = Math.round(62 - 22 * depth);
          g = Math.round(166 - 38 * depth);
          b = Math.round(220 - 20 * depth);
        } else if (isNearWater(gx, gy) && elev < 24) {
          // Warm sandy/loamy riverbank just like the illustrated shoreline
          r = 212; g = 166; b = 108;
        } else if (tempK < 274.5 && elev > 28) {
          r = 224; g = 234; b = 244;
        } else if (elev > 29) {
          r = 138; g = 128; b = 112;
        } else {
          // Lush illustrated meadow green gradient
          const v = Math.max(0, Math.min(1, veg));
          r = Math.round(112 - 24 * v);
          g = Math.round(168 + 20 * v);
          b = Math.round(78 + 8 * v);
        }

        const idx = i * 4;
        d[idx] = r; d[idx + 1] = g; d[idx + 2] = b; d[idx + 3] = 255;
      }
    }
    terrainCtx.putImageData(img, 0, 0);
  }

  // Pan / Zoom / Click inspection
  canvas.addEventListener("mousedown", (e) => {
    dragging = true;
    dragMoved = false;
    dragStart = { x: e.clientX, y: e.clientY, cx: cam.x, cy: cam.y };
  });

  window.addEventListener("mousemove", (e) => {
    if (!dragging) return;
    const dx = e.clientX - dragStart.x;
    const dy = e.clientY - dragStart.y;
    if (Math.hypot(dx, dy) > 4) dragMoved = true;
    cam.x = Math.max(0, Math.min(WORLD_SIZE, dragStart.cx - dx / cam.zoom));
    cam.y = Math.max(0, Math.min(WORLD_SIZE, dragStart.cy - dy / cam.zoom));
  });

  window.addEventListener("mouseup", async (e) => {
    if (!dragging) return;
    dragging = false;
    if (!dragMoved && e.target === canvas) {
      const rect = canvas.getBoundingClientRect();
      const [wx, wy] = screenToWorld(e.clientX - rect.left, e.clientY - rect.top);
      if (lightningMode) {
        lightningMode = false;
        document.getElementById("btnLightning").classList.remove("active");
        await postControl({ action: "lightning", x: wx, y: wy });
        return;
      }
      selectNearestCreature(wx, wy);
    }
  });

  canvas.addEventListener("wheel", (e) => {
    e.preventDefault();
    const factor = e.deltaY < 0 ? 1.15 : 0.87;
    cam.zoom = Math.max(0.5, Math.min(34.0, cam.zoom * factor));
  }, { passive: false });

  function selectNearestCreature(wx, wy) {
    if (!latestFrame) return;
    let best = null;
    let bestD = Math.max(3.5, 42.0 / cam.zoom);
    for (const c of latestFrame.creatures) {
      const d = Math.hypot(c.x - wx, c.y - wy);
      if (d < bestD) {
        bestD = d;
        best = c;
      }
    }
    if (best) {
      selectedId = best.id;
      document.getElementById("mindDrawer").classList.remove("collapsed");
      fetchSelectedMind(true);
    }
  }

  async function fetchSelectedMind(force = false) {
    if (!selectedId) return;
    const now = performance.now();
    if (!force && now - lastMindFetch < 320) return;
    lastMindFetch = now;
    try {
      const res = await fetch(`/api/creature/${selectedId}`);
      if (res.ok) {
        selectedMind = await res.json();
        renderInspector();
      } else {
        selectedMind = null;
      }
    } catch (_) {}
  }

  async function fetchLexicon() {
    const now = performance.now();
    if (now - lastLexFetch < 1200) return;
    lastLexFetch = now;
    try {
      const res = await fetch("/api/lexicon");
      if (res.ok) {
        const data = await res.json();
        cachedLexicon = data.words || [];
      }
    } catch (_) {}
  }

  // ---- Illustrated 2.5D Sprite Drawers (Zero GPU, pure Canvas 2D) ----

  function drawShadow(sx, sy, rx, ry) {
    ctx.fillStyle = "rgba(18, 36, 16, 0.22)";
    ctx.beginPath();
    ctx.ellipse(sx, sy, rx, ry, 0, 0, Math.PI * 2);
    ctx.fill();
  }

  function drawTree(sx, sy, z, seed) {
    const s = z * 0.95;
    drawShadow(sx, sy + s * 0.2, s * 1.6, s * 0.7);
    // Trunk
    ctx.fillStyle = "#6e472b";
    ctx.fillRect(sx - s * 0.28, sy - s * 1.4, s * 0.56, s * 1.5);
    // Layered lush canopies matching screenshot style
    const puffs = [
      [-0.75, -1.9, 1.05, "#2f7d44"],
      [0.75, -1.85, 1.00, "#2f7d44"],
      [0.0, -2.5, 1.25, "#3b9150"],
      [-0.45, -2.65, 0.85, "#48a65a"],
      [0.45, -2.55, 0.78, "#52b362"],
    ];
    for (const [ox, oy, rad, col] of puffs) {
      const jit = (seed - 0.5) * 0.12;
      ctx.fillStyle = col;
      ctx.beginPath();
      ctx.arc(sx + (ox + jit) * s, sy + oy * s, rad * s, 0, Math.PI * 2);
      ctx.fill();
    }
  }

  function drawHut(sx, sy, z) {
    const s = z * 1.1;
    drawShadow(sx, sy + s * 0.3, s * 2.2, s * 0.9);
    // Timber wall
    ctx.fillStyle = "#c49a6c";
    ctx.fillRect(sx - s * 1.6, sy - s * 1.8, s * 3.2, s * 1.9);
    ctx.strokeStyle = "#8a623c";
    ctx.lineWidth = Math.max(1, s * 0.07);
    for (let k = 1; k <= 4; k++) {
      const ly = sy - s * 1.8 + k * s * 0.38;
      ctx.beginPath(); ctx.moveTo(sx - s * 1.6, ly); ctx.lineTo(sx + s * 1.6, ly); ctx.stroke();
    }
    // Doorway
    ctx.fillStyle = "#4b382a";
    ctx.fillRect(sx - s * 0.45, sy - s * 1.25, s * 0.9, s * 1.35);
    // Pitched warm brown roof
    ctx.fillStyle = "#a35e3e";
    ctx.beginPath();
    ctx.moveTo(sx - s * 1.85, sy - s * 1.7);
    ctx.lineTo(sx, sy - s * 3.15);
    ctx.lineTo(sx + s * 1.85, sy - s * 1.7);
    ctx.closePath();
    ctx.fill();
    ctx.strokeStyle = "#6e3b24";
    ctx.stroke();
  }

  function drawFire(sx, sy, z, burnRate, tNow) {
    const s = Math.max(2.5, z * 0.48);
    // Warm glow on grass
    const grad = ctx.createRadialGradient(sx, sy, s * 0.2, sx, sy, s * 5.2);
    grad.addColorStop(0, "rgba(255, 190, 70, 0.55)");
    grad.addColorStop(0.5, "rgba(249, 115, 22, 0.22)");
    grad.addColorStop(1, "rgba(249, 115, 22, 0)");
    ctx.fillStyle = grad;
    ctx.beginPath(); ctx.arc(sx, sy, s * 5.2, 0, Math.PI * 2); ctx.fill();

    // Crossed firewood logs
    ctx.strokeStyle = "#5c3922";
    ctx.lineWidth = Math.max(2, s * 0.5);
    ctx.lineCap = "round";
    ctx.beginPath();
    ctx.moveTo(sx - s * 1.3, sy + s * 0.4); ctx.lineTo(sx + s * 1.3, sy - s * 0.3);
    ctx.moveTo(sx - s * 1.3, sy - s * 0.3); ctx.lineTo(sx + s * 1.3, sy + s * 0.4);
    ctx.stroke();

    // Layered flickering flames matching screenshot
    const flick = Math.sin(tNow * 0.012 + sx) * 0.22;
    ctx.fillStyle = "#f97316";
    ctx.beginPath();
    ctx.moveTo(sx - s * 1.0, sy);
    ctx.quadraticCurveTo(sx - s * 0.9, sy - s * (2.2 + flick), sx, sy - s * (2.8 + flick));
    ctx.quadraticCurveTo(sx + s * 0.9, sy - s * (2.0 - flick), sx + s * 1.0, sy);
    ctx.closePath();
    ctx.fill();

    ctx.fillStyle = "#fde047";
    ctx.beginPath();
    ctx.moveTo(sx - s * 0.55, sy);
    ctx.quadraticCurveTo(sx, sy - s * (1.9 - flick), sx + s * 0.55, sy);
    ctx.closePath();
    ctx.fill();
  }

  function drawMatter(m, sx, sy, z, tNow) {
    if (m.burn_rate > 0.05) {
      drawFire(sx, sy, z, m.burn_rate, tNow);
      return;
    }
    if (m.is_composite && m.part_count >= 3) {
      drawHut(sx, sy, z);
      return;
    }

    const s = Math.max(2.0, z * 0.38);
    const tag = m.origin_tag;

    if (tag === 6) {
      // Wild Berry Bush (green foliage + bright red berries)
      drawShadow(sx, sy + s * 0.3, s * 1.3, s * 0.55);
      ctx.fillStyle = "#2f8545";
      ctx.beginPath(); ctx.arc(sx, sy - s * 0.4, s * 1.05, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#3ca054";
      ctx.beginPath(); ctx.arc(sx - s * 0.35, sy - s * 0.65, s * 0.65, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#e11d48";
      const spots = [[-0.35, -0.5], [0.25, -0.7], [0.1, -0.2], [-0.1, -0.85]];
      for (const [bx, by] of spots) {
        ctx.beginPath(); ctx.arc(sx + bx * s, sy + by * s, s * 0.22, 0, Math.PI * 2); ctx.fill();
      }
    } else if (tag === 7) {
      // Starchy Tuber / Earth Furrow with Sprouts
      drawShadow(sx, sy + s * 0.2, s * 1.1, s * 0.4);
      ctx.fillStyle = "#8c5b32";
      ctx.beginPath(); ctx.ellipse(sx, sy, s * 1.15, s * 0.48, -0.2, 0, Math.PI * 2); ctx.fill();
      ctx.strokeStyle = "#4ade80";
      ctx.lineWidth = Math.max(1.3, s * 0.22);
      ctx.beginPath();
      ctx.moveTo(sx, sy - s * 0.1); ctx.lineTo(sx - s * 0.35, sy - s * 0.85);
      ctx.moveTo(sx, sy - s * 0.1); ctx.lineTo(sx + s * 0.35, sy - s * 0.8);
      ctx.stroke();
    } else if (tag === 9) {
      // Pale Toxic Fungus
      drawShadow(sx, sy + s * 0.15, s * 0.7, s * 0.3);
      ctx.fillStyle = "#d6d3c4";
      ctx.fillRect(sx - s * 0.16, sy - s * 0.6, s * 0.32, s * 0.65);
      ctx.fillStyle = "#f5efe0";
      ctx.beginPath(); ctx.arc(sx, sy - s * 0.65, s * 0.65, Math.PI, 0); ctx.fill();
      ctx.fillStyle = "#b45309";
      ctx.beginPath(); ctx.arc(sx - s * 0.22, sy - s * 0.88, s * 0.12, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(sx + s * 0.20, sy - s * 0.80, s * 0.10, 0, Math.PI * 2); ctx.fill();
    } else if (tag === 0 || tag === 1 || tag === 3 || tag === 2) {
      // Mineral Stone / Flint / Ore / Clay
      drawShadow(sx, sy + s * 0.2, s * 0.9, s * 0.38);
      ctx.fillStyle = `rgb(${Math.round(m.r * 255)},${Math.round(m.g * 255)},${Math.round(m.b * 255)})`;
      if (m.sharpness > 0.38) {
        // Gleaming chipped sharp flake!
        ctx.beginPath();
        ctx.moveTo(sx, sy - s * 1.15);
        ctx.lineTo(sx + s * 0.8, sy + s * 0.2);
        ctx.lineTo(sx - s * 0.75, sy + s * 0.25);
        ctx.closePath();
        ctx.fill();
        ctx.strokeStyle = "#f1f5f9"; ctx.lineWidth = 1; ctx.stroke();
      } else {
        ctx.beginPath();
        ctx.ellipse(sx, sy - s * 0.2, s * 0.85, s * 0.58, 0.1, 0, Math.PI * 2);
        ctx.fill();
      }
    } else if (tag === 4 || m.is_composite) {
      // Wood branch OR Hafted Composite Spear
      drawShadow(sx, sy + s * 0.15, s * 1.3, s * 0.35);
      ctx.strokeStyle = "#7c4d2b";
      ctx.lineWidth = Math.max(2, s * 0.34);
      ctx.lineCap = "round";
      ctx.beginPath();
      ctx.moveTo(sx - s * 1.2, sy + s * 0.2);
      ctx.lineTo(sx + s * 1.2, sy - s * 0.55);
      ctx.stroke();
      if (m.is_composite || m.sharpness > 0.4) {
        ctx.fillStyle = "#cbd5e1";
        ctx.beginPath();
        ctx.moveTo(sx + s * 1.55, sy - s * 0.68);
        ctx.lineTo(sx + s * 1.0, sy - s * 0.75);
        ctx.lineTo(sx + s * 1.1, sy - s * 0.30);
        ctx.closePath();
        ctx.fill();
      }
    } else if (tag === 12 || tag === 13 || tag === 14) {
      // Carcass / Meat / Pelt
      drawShadow(sx, sy + s * 0.2, s * 1.1, s * 0.45);
      ctx.fillStyle = `rgb(${Math.round(m.r * 255)},${Math.round(m.g * 255)},${Math.round(m.b * 255)})`;
      ctx.beginPath(); ctx.ellipse(sx, sy - s * 0.2, s * 0.95, s * 0.6, 0, 0, Math.PI * 2); ctx.fill();
      if (tag === 13) {
        ctx.fillStyle = "#fef2f2";
        ctx.beginPath(); ctx.arc(sx - s * 0.3, sy - s * 0.2, s * 0.22, 0, Math.PI * 2); ctx.fill();
      }
    } else {
      // Fiber / Broad Leaf / Medicinal Herb / Nut
      drawShadow(sx, sy + s * 0.15, s * 0.8, s * 0.32);
      ctx.fillStyle = `rgb(${Math.round(m.r * 255)},${Math.round(m.g * 255)},${Math.round(m.b * 255)})`;
      ctx.beginPath(); ctx.ellipse(sx, sy - s * 0.25, s * 0.75, s * 0.45, -0.35, 0, Math.PI * 2); ctx.fill();
    }
  }

  function getThoughtBadge(c) {
    if (c.is_vocalizing && c.vocal_word) return `🗣️ "${c.vocal_word}"`;
    if (c.hydration < 0.40) return "💧 Thirsty";
    if (c.glucose < 0.35) return "🍓 Hungry";
    if (c.core_temp_k < 306.5) return "🥶 Cold";
    const act = c.current_action_id;
    if (act === 4) return "✋ Picking up";
    if (act === 6) return "😋 Tasting";
    if (act === 7) return "🔨 Striking";
    if (act === 8) return "🔥 Working";
    if (act === 9) return "🧥 Wrapping";
    if (act === 10) return "❤️ Bonding";
    if (act === 11) return "💞 Mating";
    if (act === 2) return "⚡ Scared!";
    return "";
  }

  function drawHuman(c, sx, sy, z, tNow, matterMap) {
    const scale = (c.stage_id === 0 ? 0.58 : c.stage_id === 1 ? 0.80 : 1.0) * Math.max(0.35, z / 15.0);
    const speed = Math.hypot(c.vx, c.vy);
    const walk = speed > 0.2 ? Math.sin(tNow * 0.012 + c.id) * 4.5 * scale : 0;
    const crouch = (c.current_action_id === 6 || c.current_action_id === 8 || c.current_action_id === 4) ? 4 * scale : 0;
    const dir = Math.cos(c.heading) >= 0 ? 1 : -1;

    drawShadow(sx, sy + 2 * scale, 11 * scale, 4.5 * scale);

    // Selection ring
    if (c.id === selectedId) {
      ctx.strokeStyle = "#fde047";
      ctx.lineWidth = 2.5;
      ctx.beginPath(); ctx.ellipse(sx, sy + 2 * scale, 15 * scale, 6.5 * scale, 0, 0, Math.PI * 2); ctx.stroke();
    }

    // Real genetic skin color from skin_melanin!
    const mel = c.skin_melanin ?? 0.55;
    const skinR = Math.round(240 - mel * 120);
    const skinG = Math.round(196 - mel * 112);
    const skinB = Math.round(156 - mel * 102);
    const skinCol = `rgb(${skinR},${skinG},${skinB})`;

    // Animated bare legs
    ctx.strokeStyle = skinCol;
    ctx.lineWidth = Math.max(2, 4.2 * scale);
    ctx.lineCap = "round";
    ctx.beginPath();
    ctx.moveTo(sx - 3 * scale, sy - 11 * scale + crouch);
    ctx.lineTo(sx - 4 * scale + walk, sy);
    ctx.moveTo(sx + 3 * scale, sy - 11 * scale + crouch);
    ctx.lineTo(sx + 4 * scale - walk, sy);
    ctx.stroke();

    // Natural unclothed torso by default; draped hide/leaf wrap ONLY if creature actually chose to drape one!
    let torsoCol = skinCol;
    if (c.worn_cover_id >= 0) {
      const wm = matterMap.get(c.worn_cover_id);
      torsoCol = wm
        ? `rgb(${Math.round(wm.r * 255)},${Math.round(wm.g * 255)},${Math.round(wm.b * 255)})`
        : "#a16207";
    }
    ctx.fillStyle = torsoCol;
    ctx.beginPath();
    ctx.roundRect(sx - 6.5 * scale, sy - 25 * scale + crouch, 13 * scale, 15 * scale, 4 * scale);
    ctx.fill();

    // Pregnancy bump indicator (real gestation)
    if (c.is_pregnant) {
      ctx.fillStyle = "rgba(244, 114, 182, 0.85)";
      ctx.beginPath(); ctx.arc(sx + dir * 4 * scale, sy - 14 * scale + crouch, 3.2 * scale, 0, Math.PI * 2); ctx.fill();
    }

    // Arms & held physical tool/berry
    ctx.strokeStyle = skinCol;
    ctx.lineWidth = Math.max(1.8, 3.4 * scale);
    ctx.beginPath();
    ctx.moveTo(sx + dir * 4 * scale, sy - 22 * scale + crouch);
    ctx.lineTo(sx + dir * 10 * scale, sy - 14 * scale + crouch - walk * 0.4);
    ctx.stroke();

    if (c.held_left_id >= 0 || c.held_right_id >= 0) {
      const hm = matterMap.get(c.held_left_id >= 0 ? c.held_left_id : c.held_right_id);
      if (hm) {
        const hx = sx + dir * 11 * scale;
        const hy = sy - 14 * scale + crouch;
        if (hm.is_composite || hm.sharpness > 0.4) {
          ctx.strokeStyle = "#7c4d2b";
          ctx.lineWidth = Math.max(1.5, 2.2 * scale);
          ctx.beginPath(); ctx.moveTo(hx - dir * 4 * scale, hy + 4 * scale); ctx.lineTo(hx + dir * 11 * scale, hy - 10 * scale); ctx.stroke();
          ctx.fillStyle = "#e2e8f0";
          ctx.beginPath(); ctx.arc(hx + dir * 11 * scale, hy - 10 * scale, 2.6 * scale, 0, Math.PI * 2); ctx.fill();
        } else {
          ctx.fillStyle = `rgb(${Math.round(hm.r * 255)},${Math.round(hm.g * 255)},${Math.round(hm.b * 255)})`;
          ctx.beginPath(); ctx.arc(hx, hy, 3.5 * scale, 0, Math.PI * 2); ctx.fill();
        }
      }
    }

    // Head
    const headY = sy - 33 * scale + crouch;
    ctx.fillStyle = skinCol;
    ctx.beginPath(); ctx.arc(sx, headY, 8 * scale, 0, Math.PI * 2); ctx.fill();

    // Hair & expressive eyes
    ctx.fillStyle = "#1f1b18";
    ctx.beginPath();
    ctx.arc(sx - dir * 1.2 * scale, headY - 2.2 * scale, 8.2 * scale, Math.PI * 0.9, Math.PI * 2.15);
    ctx.fill();
    if (c.is_female) {
      // Hair braid behind head (like IVA in reference!)
      ctx.beginPath();
      ctx.ellipse(sx - dir * 7.5 * scale, headY + 3.5 * scale, 3 * scale, 6 * scale, dir * 0.3, 0, Math.PI * 2);
      ctx.fill();
    }
    ctx.fillStyle = "#111827";
    ctx.beginPath(); ctx.arc(sx + dir * 3.5 * scale, headY - 0.5 * scale, 1.3 * scale, 0, Math.PI * 2); ctx.fill();

    // Floating Name Tag Pill (like "IVA" in the screenshot)
    if (z >= 4.5) {
      const name = getDisplayName(c);
      ctx.font = "700 11px sans-serif";
      const tw = ctx.measureText(name).width + 12;
      const py = headY - 19 * scale;
      ctx.fillStyle = c.id === selectedId ? "#16a34a" : "rgba(56, 86, 62, 0.90)";
      ctx.beginPath();
      ctx.roundRect(sx - tw * 0.5, py - 9, tw, 17, 5);
      ctx.fill();
      ctx.fillStyle = "#f8fafc";
      ctx.textAlign = "center";
      ctx.fillText(name, sx, py + 3);

      // Clear plain-English Thought / Action Bubble above name
      if (chkBubbles.checked) {
        const thought = getThoughtBadge(c);
        if (thought) {
          ctx.font = "600 10.5px sans-serif";
          const bw = ctx.measureText(thought).width + 12;
          const by = py - 24;
          ctx.fillStyle = "rgba(255, 255, 255, 0.92)";
          ctx.beginPath();
          ctx.roundRect(sx - bw * 0.5, by - 9, bw, 17, 7);
          ctx.fill();
          ctx.fillStyle = "#0f172a";
          ctx.fillText(thought, sx, by + 3);
        }
      }
    }
  }

  function drawDeer(c, sx, sy, z, tNow) {
    const scale = (c.stage_id === 0 ? 0.6 : 1.0) * Math.max(0.32, z / 15.0);
    const speed = Math.hypot(c.vx, c.vy);
    const walk = speed > 0.2 ? Math.sin(tNow * 0.015 + c.id) * 4 * scale : 0;
    const dir = Math.cos(c.heading) >= 0 ? 1 : -1;

    drawShadow(sx, sy + 2 * scale, 12 * scale, 4.5 * scale);
    if (c.id === selectedId) {
      ctx.strokeStyle = "#fde047"; ctx.lineWidth = 2;
      ctx.beginPath(); ctx.ellipse(sx, sy + 2 * scale, 15 * scale, 6 * scale, 0, 0, Math.PI * 2); ctx.stroke();
    }

    // 4 slender legs
    ctx.strokeStyle = "#8a4b22";
    ctx.lineWidth = Math.max(1.5, 2.5 * scale);
    const legs = [[-6, walk], [-3, -walk], [4, -walk], [7, walk]];
    for (const [lx, lw] of legs) {
      ctx.beginPath();
      ctx.moveTo(sx + lx * scale, sy - 8 * scale);
      ctx.lineTo(sx + (lx + lw * 0.4) * scale, sy);
      ctx.stroke();
    }

    // Warm russet body + cream belly
    ctx.fillStyle = "#bd733b";
    ctx.beginPath(); ctx.ellipse(sx, sy - 11 * scale, 10 * scale, 5.5 * scale, 0, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#f3e5d0";
    ctx.beginPath(); ctx.ellipse(sx - dir * 8 * scale, sy - 12 * scale, 3 * scale, 2.5 * scale, 0, 0, Math.PI * 2); ctx.fill();

    // Neck & Head
    const hx = sx + dir * 9 * scale;
    const hy = sy - 20 * scale;
    ctx.strokeStyle = "#bd733b";
    ctx.lineWidth = Math.max(3, 5 * scale);
    ctx.beginPath(); ctx.moveTo(sx + dir * 6 * scale, sy - 12 * scale); ctx.lineTo(hx, hy); ctx.stroke();

    ctx.fillStyle = "#bd733b";
    ctx.beginPath(); ctx.ellipse(hx + dir * 2 * scale, hy, 5.2 * scale, 3.6 * scale, 0, 0, Math.PI * 2); ctx.fill();

    // Antlers (males) or ears
    ctx.strokeStyle = "#452714";
    ctx.lineWidth = Math.max(1.2, 1.5 * scale);
    ctx.beginPath();
    ctx.moveTo(hx, hy - 2 * scale); ctx.lineTo(hx - dir * 2 * scale, hy - 8 * scale);
    if (!c.is_female && c.stage_id >= 2) {
      ctx.moveTo(hx - dir * 1 * scale, hy - 5 * scale); ctx.lineTo(hx + dir * 3 * scale, hy - 9 * scale);
    }
    ctx.stroke();
  }

  function drawCanid(c, sx, sy, z, tNow) {
    const scale = (c.stage_id === 0 ? 0.6 : 1.0) * Math.max(0.32, z / 15.0);
    const speed = Math.hypot(c.vx, c.vy);
    const walk = speed > 0.2 ? Math.sin(tNow * 0.015 + c.id) * 4 * scale : 0;
    const dir = Math.cos(c.heading) >= 0 ? 1 : -1;

    drawShadow(sx, sy + 2 * scale, 11 * scale, 4 * scale);
    if (c.id === selectedId) {
      ctx.strokeStyle = "#fde047"; ctx.lineWidth = 2;
      ctx.beginPath(); ctx.ellipse(sx, sy + 2 * scale, 14 * scale, 5.5 * scale, 0, 0, Math.PI * 2); ctx.stroke();
    }

    ctx.strokeStyle = "#57534e";
    ctx.lineWidth = Math.max(1.5, 2.5 * scale);
    for (const [lx, lw] of [[-5, walk], [-2, -walk], [3, -walk], [6, walk]]) {
      ctx.beginPath(); ctx.moveTo(sx + lx * scale, sy - 6 * scale); ctx.lineTo(sx + (lx + lw * 0.4) * scale, sy); ctx.stroke();
    }
    // Tail
    ctx.lineWidth = Math.max(2, 3 * scale);
    ctx.beginPath(); ctx.moveTo(sx - dir * 8 * scale, sy - 9 * scale); ctx.lineTo(sx - dir * 13 * scale, sy - 13 * scale); ctx.stroke();

    ctx.fillStyle = "#78716c";
    ctx.beginPath(); ctx.ellipse(sx, sy - 9 * scale, 9 * scale, 4.8 * scale, 0, 0, Math.PI * 2); ctx.fill();
    // Head + pointed ears + snout
    const hx = sx + dir * 8 * scale, hy = sy - 14 * scale;
    ctx.beginPath(); ctx.arc(hx, hy, 4.5 * scale, 0, Math.PI * 2); ctx.fill();
    ctx.beginPath(); ctx.ellipse(hx + dir * 4 * scale, hy + 1 * scale, 3 * scale, 2 * scale, 0, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#44403c";
    ctx.beginPath();
    ctx.moveTo(hx - 2 * scale, hy - 3 * scale); ctx.lineTo(hx, hy - 8 * scale); ctx.lineTo(hx + 2 * scale, hy - 3 * scale);
    ctx.fill();
  }

  function drawFelid(c, sx, sy, z, tNow) {
    const scale = 0.82 * Math.max(0.30, z / 15.0);
    const dir = Math.cos(c.heading) >= 0 ? 1 : -1;
    drawShadow(sx, sy + 1.5 * scale, 8 * scale, 3 * scale);
    if (c.id === selectedId) {
      ctx.strokeStyle = "#fde047"; ctx.lineWidth = 2;
      ctx.beginPath(); ctx.ellipse(sx, sy + 2 * scale, 11 * scale, 4.5 * scale, 0, 0, Math.PI * 2); ctx.stroke();
    }
    ctx.strokeStyle = "#d97706";
    ctx.lineWidth = Math.max(1.5, 2.2 * scale);
    // Curved upright tail
    ctx.beginPath();
    ctx.moveTo(sx - dir * 6 * scale, sy - 6 * scale);
    ctx.quadraticCurveTo(sx - dir * 11 * scale, sy - 13 * scale, sx - dir * 8 * scale, sy - 16 * scale);
    ctx.stroke();

    ctx.fillStyle = "#ea8c2c";
    ctx.beginPath(); ctx.ellipse(sx, sy - 6.5 * scale, 7 * scale, 3.8 * scale, 0, 0, Math.PI * 2); ctx.fill();
    const hx = sx + dir * 6.5 * scale, hy = sy - 10.5 * scale;
    ctx.beginPath(); ctx.arc(hx, hy, 3.8 * scale, 0, Math.PI * 2); ctx.fill();
    ctx.beginPath();
    ctx.moveTo(hx - 2.5 * scale, hy - 2 * scale); ctx.lineTo(hx - 2 * scale, hy - 6.5 * scale); ctx.lineTo(hx, hy - 3 * scale);
    ctx.moveTo(hx + 0.5 * scale, hy - 3 * scale); ctx.lineTo(hx + 2 * scale, hy - 6.5 * scale); ctx.lineTo(hx + 2.8 * scale, hy - 2 * scale);
    ctx.fill();
  }

  function drawBird(c, sx, sy, z, tNow) {
    const scale = Math.max(0.28, z / 15.0);
    const hop = Math.abs(Math.sin(tNow * 0.008 + c.id)) * 2.5 * scale;
    const dir = Math.cos(c.heading) >= 0 ? 1 : -1;
    drawShadow(sx, sy + 1 * scale, 5 * scale, 2 * scale);
    ctx.fillStyle = "#60a5fa";
    ctx.beginPath(); ctx.ellipse(sx, sy - 4 * scale - hop, 5 * scale, 3.5 * scale, 0, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#fde047";
    ctx.beginPath(); ctx.arc(sx + dir * 4 * scale, sy - 6 * scale - hop, 2.8 * scale, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#f97316";
    ctx.beginPath();
    ctx.moveTo(sx + dir * 6.5 * scale, sy - 6 * scale - hop);
    ctx.lineTo(sx + dir * 9 * scale, sy - 5.2 * scale - hop);
    ctx.lineTo(sx + dir * 6.5 * scale, sy - 4.5 * scale - hop);
    ctx.fill();
  }

  function renderWorld(tNow) {
    ctx.fillStyle = "#65b852";
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    if (!latestFrame) return;

    if (chkFollow.checked && selectedId) {
      const target = latestFrame.creatures.find((c) => c.id === selectedId);
      if (target) {
        const drawerOpen = !document.getElementById("mindDrawer").classList.contains("collapsed");
        const offsetMeters = drawerOpen ? (170 / cam.zoom) : 0;
        cam.x = target.x + offsetMeters;
        cam.y = target.y;
      }
    }

    // 1. Terrain Surface (Full-map bitmap when zoomed out; razor-sharp vector contours when zoomed in!)
    const [wxMin, wyMin] = screenToWorld(0, 0);
    const [wxMax, wyMax] = screenToWorld(canvas.width, canvas.height);
    const gx0 = Math.max(0, Math.floor(wxMin / CELL_SIZE) - 1);
    const gy0 = Math.max(0, Math.floor(wyMin / CELL_SIZE) - 1);
    const gx1 = Math.min(GRID_N - 1, Math.ceil(wxMax / CELL_SIZE) + 1);
    const gy1 = Math.min(GRID_N - 1, Math.ceil(wyMax / CELL_SIZE) + 1);

    if (terrainData && cam.zoom < 4.0) {
      const [sx0, sy0] = worldToScreen(0, 0);
      const sizePx = WORLD_SIZE * cam.zoom;
      ctx.imageSmoothingEnabled = true;
      ctx.drawImage(terrainCanvas, sx0, sy0, sizePx, sizePx);
    } else if (terrainData) {
      const cellPx = CELL_SIZE * cam.zoom;
      // Pass A: Rocky highlands & snow peaks only (keep meadow grass completely smooth!)
      for (let gy = gy0; gy <= gy1; gy++) {
        for (let gx = gx0; gx <= gx1; gx++) {
          const [elev, water, tempK] = terrainData[gy * GRID_N + gx];
          if (water > 0.06) continue;
          const cx = (gx + 0.5) * CELL_SIZE;
          const cy = (gy + 0.5) * CELL_SIZE;
          const [sx, sy] = worldToScreen(cx, cy);
          if (tempK < 274.5 && elev > 28) {
            ctx.fillStyle = "#e2edf6";
            ctx.beginPath(); ctx.arc(sx, sy, cellPx * 0.85, 0, Math.PI * 2); ctx.fill();
          } else if (elev > 29) {
            ctx.fillStyle = "#91836f";
            ctx.beginPath(); ctx.arc(sx, sy, cellPx * 0.85, 0, Math.PI * 2); ctx.fill();
          }
        }
      }
      // Pass B: Crisp warm sandy riverbanks around water cells
      ctx.fillStyle = "#d9a96f";
      for (let gy = gy0; gy <= gy1; gy++) {
        for (let gx = gx0; gx <= gx1; gx++) {
          const [, water] = terrainData[gy * GRID_N + gx];
          if (water <= 0.06) continue;
          const cx = (gx + 0.5) * CELL_SIZE;
          const cy = (gy + 0.5) * CELL_SIZE;
          const [sx, sy] = worldToScreen(cx, cy);
          ctx.beginPath(); ctx.arc(sx, sy, cellPx * 1.15, 0, Math.PI * 2); ctx.fill();
        }
      }
      // Pass C: Crisp cerulean river & lake water inside sandy banks
      ctx.fillStyle = "#3fa2df";
      for (let gy = gy0; gy <= gy1; gy++) {
        for (let gx = gx0; gx <= gx1; gx++) {
          const [, water] = terrainData[gy * GRID_N + gx];
          if (water <= 0.06) continue;
          const cx = (gx + 0.5) * CELL_SIZE;
          const cy = (gy + 0.5) * CELL_SIZE;
          const [sx, sy] = worldToScreen(cx, cy);
          ctx.beginPath(); ctx.arc(sx, sy, cellPx * 0.74, 0, Math.PI * 2); ctx.fill();
        }
      }
    }

    // 2. Crisp procedural grass tufts, wildflowers, pebbles, and water ripples inside viewport
    const drawList = [];

    if (terrainData && cam.zoom >= 4.0) {
      for (let gy = gy0; gy <= gy1; gy++) {
        for (let gx = gx0; gx <= gx1; gx++) {
          const cell = terrainData[gy * GRID_N + gx];
          const [elev, water, , veg] = cell;
          const cx = (gx + 0.5) * CELL_SIZE;
          const cy = (gy + 0.5) * CELL_SIZE;

          if (water > 0.08) {
            // Animated water ripple
            const h = hash2(gx, gy);
            if (h > 0.45) {
              const [rx, ry] = worldToScreen(cx + (h - 0.5) * 5, cy + (hash2(gy, gx) - 0.5) * 5);
              const wave = Math.sin(tNow * 0.003 + gx + gy) * 2;
              ctx.strokeStyle = "rgba(255, 255, 255, 0.28)";
              ctx.lineWidth = 1.4;
              ctx.beginPath(); ctx.moveTo(rx - 6 + wave, ry); ctx.lineTo(rx + 6 + wave, ry); ctx.stroke();
            }
          } else if (veg > 0.26 && elev < 28) {
            // Grass tufts, wildflowers & tiny pebbles
            for (let k = 0; k < 3; k++) {
              const hx = hash2(gx * 7 + k, gy * 13);
              const hy = hash2(gx * 17, gy * 11 + k);
              const tx = gx * CELL_SIZE + hx * CELL_SIZE;
              const ty = gy * CELL_SIZE + hy * CELL_SIZE;
              const [sx, sy] = worldToScreen(tx, ty);
              ctx.strokeStyle = "#3e8234";
              ctx.lineWidth = 1.6;
              ctx.beginPath();
              ctx.moveTo(sx - 3, sy - 3); ctx.lineTo(sx, sy); ctx.lineTo(sx + 3, sy - 3);
              ctx.stroke();
              if (hx > 0.78) {
                ctx.fillStyle = hy > 0.5 ? "#fef08a" : "#ffffff";
                ctx.beginPath(); ctx.arc(sx + 4, sy - 2, 1.8, 0, Math.PI * 2); ctx.fill();
              } else if (hx < 0.14) {
                ctx.fillStyle = "#64748b";
                ctx.beginPath(); ctx.ellipse(sx - 4, sy + 2, 2.8, 1.8, 0, 0, Math.PI * 2); ctx.fill();
              }
            }
            // Lush trees in fertile woods/meadows
            const hTree = hash2(gx * 31, gy * 29);
            const distValley = Math.hypot(cx - 505, cy - 585);
            if (veg > 0.45 && hTree > 0.66 && distValley > 14) {
              drawList.push({ y: cy, kind: "tree", x: cx, seed: hTree });
            }
          }
        }
      }
    }

    // 3. Collect all Matter & Creatures inside viewport into Y-sorted 2.5D painter's list
    const matterMap = new Map();
    for (const m of latestFrame.matters) {
      matterMap.set(m.id, m);
      if (m.held_by_id >= 0 || m.worn_by_id >= 0) continue;
      if (m.x < wxMin - 20 || m.x > wxMax + 20 || m.y < wyMin - 20 || m.y > wyMax + 20) continue;
      drawList.push({ y: m.y, kind: "matter", data: m });
    }

    for (const c of latestFrame.creatures) {
      if (c.x < wxMin - 25 || c.x > wxMax + 25 || c.y < wyMin - 25 || c.y > wyMax + 25) continue;
      drawList.push({ y: c.y, kind: "creature", data: c });
    }

    drawList.sort((a, b) => a.y - b.y);

    for (const item of drawList) {
      if (item.kind === "tree") {
        const [sx, sy] = worldToScreen(item.x, item.y);
        drawTree(sx, sy, cam.zoom, item.seed);
      } else if (item.kind === "matter") {
        const m = item.data;
        const [sx, sy] = worldToScreen(m.x, m.y);
        drawMatter(m, sx, sy, cam.zoom, tNow);
      } else {
        const c = item.data;
        const [sx, sy] = worldToScreen(c.x, c.y);
        if (c.species_tag === 0) drawHuman(c, sx, sy, cam.zoom, tNow, matterMap);
        else if (c.species_tag === 3) drawDeer(c, sx, sy, cam.zoom, tNow);
        else if (c.species_tag === 1) drawCanid(c, sx, sy, cam.zoom, tNow);
        else if (c.species_tag === 2) drawFelid(c, sx, sy, cam.zoom, tNow);
        else drawBird(c, sx, sy, cam.zoom, tNow);
      }
    }

    // Subtle dusk/night ambient tint (keeps colors lush and readable)
    const solar = latestFrame.summary.global_solar;
    const nightAlpha = Math.max(0, Math.min(0.24, (0.42 - solar) * 0.42));
    if (nightAlpha > 0.02) {
      ctx.fillStyle = `rgba(10, 18, 42, ${nightAlpha.toFixed(3)})`;
      ctx.fillRect(0, 0, canvas.width, canvas.height);
    }
  }

  // ---- Plain-English Mind & World Translation ----

  function describeMood(nc, ph) {
    if (ph.integrity < 0.55 || ph.toxin_load > 0.25) return "In Pain / Unwell 🤕";
    if (nc.cortisol > 0.55) return "Anxious / Alert ⚠️";
    if (ph.hydration < 0.35) return "Very Thirsty 💧";
    if (ph.glucose < 0.30) return "Hungry 🍓";
    if (nc.oxytocin > 0.60) return "Warm & Bonded ❤️";
    if (nc.dopamine > 0.62) return "Excited & Curious ✨";
    if (nc.serotonin > 0.58) return "Calm & Content 😊";
    return "Watchful 🙂";
  }

  function describeThought(m) {
    const name = getDisplayName({ id: m.id, species_tag: m.species.startsWith("Human") ? 0 : 1, generation: m.generation });
    const ph = m.physiology;
    const act = m.current_action;

    const urge = ph.hydration < 0.45
      ? "Feels thirsty and is looking for moisture."
      : ph.glucose < 0.38
      ? "Feels hungry and is searching for nourishment."
      : ph.core_temp_c < 35.5
      ? "Feels cold and seeks warmth or insulation."
      : "Physically comfortable and curious about the world.";

    let doing = "";
    if (act.includes("Ingest")) doing = "Testing or consuming something nearby to see how it affects the body.";
    else if (act.includes("Work")) doing = "Rubbing or pressing physical objects together — friction heat or tool binding can result.";
    else if (act.includes("Strike")) doing = "Striking hard against a target (fracturing stone, hunting, or defending).";
    else if (act.includes("Grasp")) doing = "Picking up a nearby object to carry or work with.";
    else if (act.includes("Drape")) doing = "Wrapping or adjusting a flexible material around the body.";
    else if (act.includes("Groom")) doing = "Approaching gently to bond, groom, or share food.";
    else if (act.includes("Mate")) doing = "Seeking a trusted partner to reproduce.";
    else if (act.includes("Flee")) doing = "Running away from something perceived as dangerous!";
    else if (act.includes("Idle")) doing = "Resting to recover stamina and heal.";
    else doing = "Exploring the surroundings for water, food, or new discoveries.";

    const planNote = m.plan_depth >= 2 ? ` (Planning ${m.plan_depth} steps ahead from learned experience!)` : "";
    return `${urge} ${doing}${planNote}`;
  }

  function describeProtoPlain(p) {
    let what = "Unfamiliar Object";
    const [r, g, b] = p.rgb;
    if (p.fluidity > 0.6) what = "Blue Liquid Water";
    else if (p.apparent_temp > 0.45) what = "Hot Flame / Warmth";
    else if (p.sharpness > 0.42) what = "Sharp Chipped Edge";
    else if (r > 0.55 && g < 0.32) what = "Red Berry / Raw Meat";
    else if (r > 0.65 && g > 0.60 && b > 0.45) what = "Pale Fungus / Bone";
    else if (g > r + 0.12) what = "Green Plant / Leaf";
    else if (p.hardness > 0.6) what = "Hard Rock / Mineral";
    else if (p.scent_sweet > 0.3) what = "Sweet Root / Fruit";

    const eo = p.expected_outcomes;
    const effects = [];
    if (eo.hydration > 0.08) effects.push("Quenches thirst 💧");
    if (eo.energy > 0.08) effects.push("Nourishing food 🍓");
    if (eo.warmth > 0.06) {
      effects.push(p.best_action.includes("Work") ? "Heats by friction 🔥" : "Provides warmth 🔥");
    }
    if (eo.integrity < -0.08) effects.push("Painful / Toxic! ⚠️");
    if (eo.oxytocin > 0.08) effects.push("Social comfort ❤️");
    if (effects.length === 0) effects.push(`Tried "${p.best_action}"`);

    return { what, effect: effects.join(" • ") };
  }

  function makeNeedBar(label, val, maxVal, color, text) {
    const pct = Math.max(0, Math.min(100, (val / maxVal) * 100));
    return `
      <div class="need-row">
        <span>${label}</span>
        <div class="need-track"><div class="need-fill" style="width:${pct.toFixed(0)}%;background:${color}"></div></div>
        <span style="text-align:right;color:#e2e8f0">${text || Math.round(pct) + "%"}</span>
      </div>`;
  }

  function renderInspector() {
    if (selectedMind) {
      const m = selectedMind;
      const ph = m.physiology;
      const nc = m.neurochemistry;
      const ms = m.mindset;
      const spTag = m.species.startsWith("Human") ? 0 : m.species.startsWith("Canid") ? 1 : m.species.startsWith("Felid") ? 2 : 3;
      const icon = spTag === 0 ? "🧑" : spTag === 1 ? "🐺" : spTag === 2 ? "🐱" : "🦌";
      const dName = getDisplayName({ id: m.id, species_tag: spTag, generation: m.generation });

      // Personality pills from dynamic mindset
      const traits = [];
      if (ms.curiosity > 0.62) traits.push("Very Curious ✨");
      if (ms.prosociality > 0.62) traits.push("Gentle & Caring ❤️");
      if (ms.caution > 0.62) traits.push("Cautious 🛡️");
      if (ms.aggression > 0.55) traits.push("Fierce ⚔️");
      else if (ms.aggression < 0.25) traits.push("Peaceful 🕊️");
      if (ms.dominance > 0.62) traits.push("Confident Leader");
      if (traits.length === 0) traits.push("Balanced Temperament");

      // Learned world knowledge cards
      const learned = [...m.protos]
        .filter((p) => p.best_confidence > 0.08)
        .sort((a, b) => b.usage_score - a.usage_score)
        .slice(0, 7);

      let learnedHtml = "";
      for (const p of learned) {
        const desc = describeProtoPlain(p);
        const rgb = `rgb(${Math.round(p.rgb[0] * 255)},${Math.round(p.rgb[1] * 255)},${Math.round(p.rgb[2] * 255)})`;
        const w = p.vocal_word ? `<span class="word-pill">"${p.vocal_word}"</span>` : "";
        learnedHtml += `
          <div class="belief-row">
            <div class="swatch" style="background:${rgb}"></div>
            <div style="flex:1">
              <div><b>${desc.what}</b> ${w}</div>
              <div style="color:#94a3b8;font-size:11px">${desc.effect}</div>
            </div>
          </div>`;
      }

      let socHtml = "";
      for (const se of m.social.slice(0, 6)) {
        const rel = se.fear > 0.35 ? "Fears ⚠️" : se.affection > 0.35 ? "Loves ❤️" : se.trust > 0.15 ? "Trusts 🤝" : "Knows";
        socHtml += `<div class="kv-mini"><span>Creature #${se.target_id}</span><span>${rel}</span></div>`;
      }

      document.getElementById("characterCard").innerHTML = `
        <div class="char-header">
          <div class="avatar-badge">${icon}</div>
          <div>
            <div class="char-name">${dName}</div>
            <div class="char-sub">${m.is_female ? "Female" : "Male"} • ${m.stage} • Gen ${m.generation} • ${Math.round(m.age_sec)}s old</div>
          </div>
        </div>

        <div class="thought-callout">
          <b>Thinking right now:</b><br/>${describeThought(m)}
        </div>

        <div class="card-box">
          <h4><span>Mood & Body Needs</span><span>${describeMood(nc, ph)}</span></h4>
          ${makeNeedBar("Water", ph.hydration, 1, "#38bdf8")}
          ${makeNeedBar("Energy", (ph.glucose * 0.65 + ph.adipose_fat * 0.35), 1, "#fbbf24")}
          ${makeNeedBar("Warmth", Math.max(0, ph.core_temp_c - 28), 14, ph.core_temp_c < 35 ? "#60a5fa" : "#4ade80", ph.core_temp_c.toFixed(1) + "°C")}
          ${makeNeedBar("Health", ph.integrity, 1, "#34d399")}
          <div class="kv-mini"><span class="k">Covering</span><span>${m.worn_cover_id >= 0 ? "Wearing natural cover" : "Bare-bodied (unclothed)"}</span></div>
          ${m.is_pregnant ? `<div class="kv-mini"><span class="k">Pregnancy</span><span style="color:#f472b6">${Math.round(m.gestation_progress * 100)}% grown</span></div>` : ""}
        </div>

        <div class="card-box">
          <h4><span>Evolved Personality</span></h4>
          <div class="pill-wrap">${traits.map((t) => `<span class="trait-pill">${t}</span>`).join("")}</div>
        </div>

        <div class="card-box">
          <h4><span>Learned On Their Own (${learned.length})</span><span>Zero Scripts</span></h4>
          ${learnedHtml || '<div style="color:#94a3b8;font-size:11.5px">Just started exploring — hasn\'t tested anything yet.</div>'}
        </div>

        <div class="card-box">
          <h4><span>Relationships (${m.social.length})</span></h4>
          ${socHtml || '<div style="color:#94a3b8;font-size:11.5px">No close bonds formed yet.</div>'}
        </div>
      `;

      // Science / Raw Neural & DNA Tab
      let geneRows = "";
      for (const [k, v] of Object.entries(m.genes)) {
        geneRows += `<div class="kv-mini"><span class="k">${k}</span><span>${v}</span></div>`;
      }
      let trRows = "";
      for (const t of m.transitions.slice(0, 8)) {
        trRows += `<div class="kv-mini"><span>P#${t.src_proto} --[${t.action}]--&gt; P#${t.dst_proto}</span><span>${Math.round(t.confidence * 100)}%</span></div>`;
      }
      document.getElementById("scienceCard").innerHTML = `
        <div class="card-box">
          <h4><span>Causal Planning Chains (${m.transitions.length})</span><span>Depth ${m.plan_depth}</span></h4>
          ${trRows || '<div style="color:#94a3b8;font-size:11px">None learned yet.</div>'}
        </div>
        <div class="card-box">
          <h4><span>Raw Neurochemistry</span></h4>
          ${makeNeedBar("Dopamine", nc.dopamine, 1, "#f59e0b")}
          ${makeNeedBar("Serotonin", nc.serotonin, 1, "#34d399")}
          ${makeNeedBar("Cortisol", nc.cortisol, 1, "#f87171")}
          ${makeNeedBar("Oxytocin", nc.oxytocin, 1, "#f472b6")}
        </div>
        <div class="card-box">
          <h4><span>32-Gene Evolvable DNA</span></h4>
          ${geneRows}
        </div>
      `;
    }

    // World Progress Tab + Bottom-Left Story Ticker
    if (latestFrame) {
      const s = latestFrame.summary;
      const creatureById = new Map();
      for (const c of latestFrame.creatures) creatureById.set(c.id, c);
      const formatLogText = (txt) => txt.replace(/Creature #(\d+)/g, (_, idStr) => {
        const cid = parseInt(idStr, 10);
        const found = creatureById.get(cid);
        if (found) return getDisplayName(found);
        return cid <= HUMAN_NAMES.length ? HUMAN_NAMES[cid - 1] : `Creature #${cid}`;
      });
      const ticker = document.getElementById("storyTicker");
      ticker.innerHTML = latestFrame.logs.slice(0, 4).map((lg) =>
        `<div class="story-pill cat-${lg.category}"><span class="t">[${lg.time_sec}s]</span>${formatLogText(lg.text)}</div>`
      ).join("");

      const lexHtml = cachedLexicon.slice(0, 10).map((w) => {
        const rgb = `rgb(${Math.round(w.rgb[0] * 255)},${Math.round(w.rgb[1] * 255)},${Math.round(w.rgb[2] * 255)})`;
        return `<div class="kv-mini"><span style="display:flex;align-items:center;gap:6px"><span class="swatch" style="width:12px;height:12px;background:${rgb}"></span><b>"${w.word}"</b></span><span>${w.best_action}</span></div>`;
      }).join("");

      document.getElementById("worldProgressCard").innerHTML = `
        <div class="card-box">
          <h4><span>Emergent Milestones</span><span>Day ${s.day_number.toFixed(1)}</span></h4>
          <div class="kv-mini"><span class="k">Births / Max Gen</span><span>${s.total_births} births • Gen ${s.max_generation}</span></div>
          <div class="kv-mini"><span class="k">Water Discovered</span><span>${s.water_discoveries}×</span></div>
          <div class="kv-mini"><span class="k">Foods Discovered</span><span>${s.nutrition_discoveries}×</span></div>
          <div class="kv-mini"><span class="k">Toxic Avoided</span><span>${s.toxin_aversions}×</span></div>
          <div class="kv-mini"><span class="k">Stones Chipped Sharp</span><span>${s.stone_fractures}×</span></div>
          <div class="kv-mini"><span class="k">Tools / Shelters Bound</span><span>${s.composite_bindings}×</span></div>
          <div class="kv-mini"><span class="k">Fires Ignited</span><span>${s.fires_ignited}×</span></div>
          <div class="kv-mini"><span class="k">Meals Cooked</span><span>${s.cooked_ingestions}×</span></div>
          <div class="kv-mini"><span class="k">Coverings Draped</span><span>${s.coverings_draped}×</span></div>
          <div class="kv-mini"><span class="k">Food Shared</span><span>${s.social_sharings}×</span></div>
          <div class="kv-mini"><span class="k">Cross-Species Bonds</span><span>${s.cross_species_bonds}×</span></div>
          <div class="kv-mini"><span class="k">Vocal Imitations</span><span>${s.vocal_imitations}×</span></div>
        </div>
        <div class="card-box">
          <h4><span>Emergent Tribal Language</span><span>${cachedLexicon.length} words</span></h4>
          ${lexHtml || '<div style="color:#94a3b8;font-size:11.5px">No shared vocal words converged yet.</div>'}
        </div>
      `;
    }
  }

  function updateHeader(s) {
    const tod = s.time_of_day;
    const phase = tod < 0.22 || tod > 0.80 ? "Night" : tod < 0.40 ? "Morning" : tod < 0.65 ? "Day" : "Dusk";
    const tempC = (s.avg_temp_k - 273.15).toFixed(1);
    document.getElementById("statDay").textContent = `Day ${s.day_number.toFixed(1)} • ${phase} • ${tempC}°C${s.rain_intensity > 0.1 ? " 🌧️" : ""}`;
    document.getElementById("statHumans").textContent = s.humans_count;
    document.getElementById("statCanids").textContent = s.canids_count;
    document.getElementById("statFelids").textContent = s.felids_count;
    document.getElementById("statFauna").textContent = s.herbivores_count + s.smallprey_count;
    document.getElementById("statFires").textContent = s.active_fires;
    document.getElementById("statGen").textContent = s.max_generation;
  }

  async function postControl(body) {
    try {
      await fetch("/api/control", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body),
      });
    } catch (_) {}
  }

  document.getElementById("btnPause").addEventListener("click", async () => {
    const res = await fetch("/api/control", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "toggle" }),
    });
    const d = await res.json();
    document.getElementById("btnPause").textContent = d.paused ? "Resume" : "Pause";
  });

  document.querySelectorAll(".speed-btn").forEach((btn) => {
    btn.addEventListener("click", async () => {
      document.querySelectorAll(".speed-btn").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      document.getElementById("btnPause").textContent = "Pause";
      await postControl({ action: "speed", speed: parseFloat(btn.dataset.speed) });
    });
  });

  document.getElementById("btnLightning").addEventListener("click", () => {
    lightningMode = !lightningMode;
    document.getElementById("btnLightning").classList.toggle("active", lightningMode);
  });

  document.getElementById("btnToggleCard").addEventListener("click", () => {
    document.getElementById("mindDrawer").classList.toggle("collapsed");
  });

  document.getElementById("btnReset").addEventListener("click", async () => {
    selectedId = null;
    selectedMind = null;
    await postControl({ action: "reset" });
    const t = await (await fetch("/api/terrain")).json();
    terrainData = t.cells;
    rebuildTerrainImage();
  });

  const climateSlider = document.getElementById("climateSlider");
  climateSlider.addEventListener("input", () => {
    document.getElementById("climateLabel").textContent = `${climateSlider.value}°C`;
  });
  climateSlider.addEventListener("change", () => {
    postControl({ action: "climate", temp_bias_k: parseFloat(climateSlider.value) });
  });

  document.getElementById("btnCenterValley").addEventListener("click", () => {
    cam.x = 505; cam.y = 585; cam.zoom = 20.0;
  });
  document.getElementById("btnResetCam").addEventListener("click", () => {
    cam.x = 600; cam.y = 600;
    cam.zoom = Math.min(canvas.width, canvas.height) / WORLD_SIZE * 0.92;
  });

  document.querySelectorAll(".dtab").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll(".dtab").forEach((b) => b.classList.remove("active"));
      document.querySelectorAll(".dpanel").forEach((c) => c.classList.remove("active"));
      btn.classList.add("active");
      document.getElementById(`dtab-${btn.dataset.dtab}`).classList.add("active");
    });
  });

  function connectWS() {
    const proto = location.protocol === "https:" ? "wss" : "ws";
    const ws = new WebSocket(`${proto}://${location.host}/ws`);
    ws.onmessage = (ev) => {
      const msg = JSON.parse(ev.data);
      latestFrame = msg;
      if (msg.terrain) {
        terrainData = msg.terrain;
        rebuildTerrainImage();
      }
      updateHeader(msg.summary);
      if (selectedId) {
        fetchSelectedMind(false);
      } else if (msg.creatures.length > 0 && !selectedMind) {
        const firstHuman = msg.creatures.find((c) => c.species_tag === 0) || msg.creatures[0];
        if (firstHuman) {
          selectedId = firstHuman.id;
          fetchSelectedMind(true);
        }
      }
      if (document.getElementById("dtab-world").classList.contains("active")) {
        fetchLexicon();
      }
      renderInspector();
    };
    ws.onclose = () => setTimeout(connectWS, 1200);
  }

  // Smooth 60fps animation loop for flickering flames, walking legs, ripples
  function animLoop(tNow) {
    renderWorld(tNow);
    requestAnimationFrame(animLoop);
  }

  connectWS();
  requestAnimationFrame(animLoop);
})();
