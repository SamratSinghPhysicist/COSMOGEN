import * as THREE from "/static/vendor/three.module.min.js";
import { WorldScene3D, WORLD_SIZE } from "/static/scene_world.js";
import { createHumanRig, createQuadrupedRig, createBirdRig, animateCreatureRig } from "/static/rigs3d.js";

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

const canvas = document.getElementById("worldCanvas");
const labelsLayer = document.getElementById("labelsLayer");
const world3d = new WorldScene3D(canvas);

const chkFollow = document.getElementById("chkFollow");
const chkBubbles = document.getElementById("chkBubbles");

let latestFrame = null;
let selectedId = null;
let selectedMind = null;
let lastMindFetch = 0;
let lastLexFetch = 0;
let cachedLexicon = [];
let lightningMode = false;

// Smooth 3D Orbit + Pan + Zoom Camera State
const camCtrl = {
  targetX: 505,
  targetZ: 585,
  yaw: 0.78,      // 45-degree 3D isometric angle
  pitch: 0.48,    // ~28 deg above horizon
  dist: 17.5,     // close enough to see limbs & gestures clearly!
};

const smoothStates = new Map(); // id -> { x, z, heading }
const labelEls = new Map();     // id -> DOM element
const keysDown = new Set();

window.addEventListener("resize", () => world3d.resize());
window.addEventListener("keydown", (e) => keysDown.add(e.key.toLowerCase()));
window.addEventListener("keyup", (e) => keysDown.delete(e.key.toLowerCase()));

// Mouse 3D Camera Controls (Left-drag = Orbit, Right/Shift-drag = Pan, Click = Select, Wheel = Zoom)
let dragMode = null; // "orbit" | "pan"
let dragPrev = { x: 0, y: 0 };
let dragTotal = 0;

canvas.addEventListener("contextmenu", (e) => e.preventDefault());
canvas.addEventListener("mousedown", (e) => {
  dragPrev = { x: e.clientX, y: e.clientY };
  dragTotal = 0;
  dragMode = (e.button === 2 || e.shiftKey) ? "pan" : "orbit";
});

window.addEventListener("mousemove", (e) => {
  if (!dragMode) return;
  const dx = e.clientX - dragPrev.x;
  const dy = e.clientY - dragPrev.y;
  dragPrev = { x: e.clientX, y: e.clientY };
  dragTotal += Math.hypot(dx, dy);

  if (dragMode === "orbit") {
    camCtrl.yaw -= dx * 0.0065;
    camCtrl.pitch = Math.max(0.14, Math.min(1.42, camCtrl.pitch + dy * 0.0055));
  } else if (dragMode === "pan") {
    chkFollow.checked = false;
    const panScale = camCtrl.dist * 0.0022;
    const fwdX = -Math.sin(camCtrl.yaw);
    const fwdZ = -Math.cos(camCtrl.yaw);
    const rightX = Math.cos(camCtrl.yaw);
    const rightZ = -Math.sin(camCtrl.yaw);
    camCtrl.targetX = Math.max(10, Math.min(WORLD_SIZE - 10, camCtrl.targetX - dx * panScale * rightX + dy * panScale * fwdX));
    camCtrl.targetZ = Math.max(10, Math.min(WORLD_SIZE - 10, camCtrl.targetZ - dx * panScale * rightZ + dy * panScale * fwdZ));
  }
});

window.addEventListener("mouseup", async (e) => {
  if (!dragMode) return;
  const wasClick = dragTotal < 6 && e.target === canvas;
  dragMode = null;
  if (!wasClick) return;

  const rect = canvas.getBoundingClientRect();
  const ndc = new THREE.Vector2(
    ((e.clientX - rect.left) / rect.width) * 2 - 1,
    -((e.clientY - rect.top) / rect.height) * 2 + 1
  );
  const ray = new THREE.Raycaster();
  ray.setFromCamera(ndc, world3d.camera);

  if (lightningMode && world3d.terrainMesh) {
    lightningMode = false;
    document.getElementById("btnLightning").classList.remove("active");
    const hits = ray.intersectObject(world3d.terrainMesh);
    if (hits.length > 0) {
      await postControl({ action: "lightning", x: hits[0].point.x, y: hits[0].point.z });
    }
    return;
  }

  // Pick closest projected creature near click coordinate
  if (!latestFrame) return;
  const clickX = e.clientX - rect.left;
  const clickY = e.clientY - rect.top;
  let best = null;
  let bestPx = 46;
  const proj = new THREE.Vector3();

  for (const c of latestFrame.creatures) {
    const rig = world3d.creatureRigs.get(c.id);
    if (!rig) continue;
    proj.copy(rig.root.position);
    proj.y += 0.8;
    proj.project(world3d.camera);
    if (proj.z > 1) continue;
    const sx = (proj.x * 0.5 + 0.5) * rect.width;
    const sy = (-proj.y * 0.5 + 0.5) * rect.height;
    const d = Math.hypot(sx - clickX, sy - clickY);
    if (d < bestPx) {
      bestPx = d;
      best = c;
    }
  }

  if (best) {
    selectedId = best.id;
    document.getElementById("mindDrawer").classList.remove("collapsed");
    fetchSelectedMind(true);
  }
});

canvas.addEventListener("wheel", (e) => {
  e.preventDefault();
  const factor = e.deltaY > 0 ? 1.14 : 0.87;
  camCtrl.dist = Math.max(4.5, Math.min(180.0, camCtrl.dist * factor));
}, { passive: false });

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

function getThoughtBadge(c) {
  if (c.is_vocalizing && c.vocal_word) return `🗣️ "${c.vocal_word}"`;
  const act = c.current_action_id;
  if (act === 6 && c.in_contact) {
    if (c.contact_subkind === 1) return "💧 Drinking water";
    if (c.contact_subkind === 3) return "🍼 Nursing";
    return "🍓 Eating";
  }
  if (act === 11 && c.in_contact) return "💞 Intimate";
  if (act === 10 && c.in_contact) return "❤️ Bonding";
  if (act === 8 && c.in_contact) return "🔥 Working wood/tools";
  if (act === 7 && c.in_contact) return "🔨 Striking";
  if (act === 9 && c.in_contact) return "🧥 Wrapping cover";
  if (c.hydration < 0.38) return "💧 Thirsty";
  if (c.glucose < 0.34) return "🍓 Hungry";
  if (c.core_temp_k < 306.5) return "🥶 Cold";
  if (act === 4) return "✋ Picking up";
  if (act === 2) return "⚡ Fleeing!";
  if (act === 0) return "💤 Resting";
  return "";
}

// ---- Plain-English Mind Card Translations ----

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
  const ph = m.physiology;
  const act = m.current_action;
  const urge = ph.hydration < 0.45
    ? "Feels thirsty and seeks moisture."
    : ph.glucose < 0.38
    ? "Feels hungry and looks for food."
    : ph.core_temp_c < 35.5
    ? "Feels cold and seeks warmth or covering."
    : "Physically comfortable and attentive to the world.";

  let doing = "";
  if (act.includes("Ingest")) doing = "Drinking or eating to nourish the body.";
  else if (act.includes("Work")) doing = "Kneeling to rub or bind materials together (friction fire or tools).";
  else if (act.includes("Strike")) doing = "Delivering a forceful strike against a target.";
  else if (act.includes("Grasp")) doing = "Reaching down to pick up an object.";
  else if (act.includes("Drape")) doing = "Wrapping flexible hide or leaves around the torso.";
  else if (act.includes("Groom")) doing = "Touching gently to bond, comfort, or share food.";
  else if (act.includes("Mate")) doing = "Sharing close physical intimacy with a chosen partner.";
  else if (act.includes("Flee")) doing = "Running away from perceived danger!";
  else if (act.includes("Idle")) doing = "Sitting or resting quietly to recover energy.";
  else doing = "Exploring the 3D terrain for water, food, or new discoveries.";

  const planNote = m.plan_depth >= 2 ? ` (Planning ${m.plan_depth} steps ahead!)` : "";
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

    const traits = [];
    if (ms.curiosity > 0.62) traits.push("Very Curious ✨");
    if (ms.prosociality > 0.62) traits.push("Gentle & Caring ❤️");
    if (ms.caution > 0.62) traits.push("Cautious 🛡️");
    if (ms.aggression > 0.55) traits.push("Fierce ⚔️");
    else if (ms.aggression < 0.25) traits.push("Peaceful 🕊️");
    if (ms.dominance > 0.62) traits.push("Confident Leader");
    if (traits.length === 0) traits.push("Balanced Temperament");

    const learned = [...m.protos]
      .filter((p) => p.best_confidence > 0.08)
      .sort((a, b) => b.usage_score - a.usage_score)
      .slice(0, 7);

    const learnedHtml = learned.map((p) => {
      const desc = describeProtoPlain(p);
      const rgb = `rgb(${Math.round(p.rgb[0] * 255)},${Math.round(p.rgb[1] * 255)},${Math.round(p.rgb[2] * 255)})`;
      const w = p.vocal_word ? `<span class="word-pill">"${p.vocal_word}"</span>` : "";
      return `
        <div class="belief-row">
          <div class="swatch" style="background:${rgb}"></div>
          <div style="flex:1">
            <div><b>${desc.what}</b> ${w}</div>
            <div style="color:#94a3b8;font-size:11px">${desc.effect}</div>
          </div>
        </div>`;
    }).join("");

    const socHtml = m.social.slice(0, 6).map((se) => {
      const rel = se.fear > 0.35 ? "Fears ⚠️" : se.affection > 0.35 ? "Loves ❤️" : se.trust > 0.15 ? "Trusts 🤝" : "Knows";
      return `<div class="kv-mini"><span>Creature #${se.target_id}</span><span>${rel}</span></div>`;
    }).join("");

    document.getElementById("characterCard").innerHTML = `
      <div class="char-header">
        <div class="avatar-badge">${icon}</div>
        <div>
          <div class="char-name">${dName}</div>
          <div class="char-sub">${m.is_female ? "Female" : "Male"} • ${m.stage} • Gen ${m.generation} • ${Math.round(m.age_sec)}s old</div>
        </div>
      </div>
      <div class="thought-callout"><b>Thinking right now:</b><br/>${describeThought(m)}</div>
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

    const geneRows = Object.entries(m.genes).map(([k, v]) => `<div class="kv-mini"><span class="k">${k}</span><span>${v}</span></div>`).join("");
    const trRows = m.transitions.slice(0, 8).map((t) => `<div class="kv-mini"><span>P#${t.src_proto} --[${t.action}]--&gt; P#${t.dst_proto}</span><span>${Math.round(t.confidence * 100)}%</span></div>`).join("");
    document.getElementById("scienceCard").innerHTML = `
      <div class="card-box"><h4><span>Causal Planning Chains (${m.transitions.length})</span><span>Depth ${m.plan_depth}</span></h4>${trRows || '<div style="color:#94a3b8;font-size:11px">None learned yet.</div>'}</div>
      <div class="card-box"><h4><span>Raw Neurochemistry</span></h4>
        ${makeNeedBar("Dopamine", nc.dopamine, 1, "#f59e0b")}
        ${makeNeedBar("Serotonin", nc.serotonin, 1, "#34d399")}
        ${makeNeedBar("Cortisol", nc.cortisol, 1, "#f87171")}
        ${makeNeedBar("Oxytocin", nc.oxytocin, 1, "#f472b6")}
      </div>
      <div class="card-box"><h4><span>32-Gene Evolvable DNA</span></h4>${geneRows}</div>
    `;
  }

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
    document.getElementById("storyTicker").innerHTML = latestFrame.logs.slice(0, 4).map((lg) =>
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
      <div class="card-box"><h4><span>Emergent Tribal Language</span><span>${cachedLexicon.length} words</span></h4>${lexHtml || '<div style="color:#94a3b8;font-size:11.5px">No shared vocal words converged yet.</div>'}</div>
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
  smoothStates.clear();
  await postControl({ action: "reset" });
  const t = await (await fetch("/api/terrain")).json();
  world3d.updateTerrain(t.cells);
});

const climateSlider = document.getElementById("climateSlider");
climateSlider.addEventListener("input", () => {
  document.getElementById("climateLabel").textContent = `${climateSlider.value}°C`;
});
climateSlider.addEventListener("change", () => {
  postControl({ action: "climate", temp_bias_k: parseFloat(climateSlider.value) });
});

document.getElementById("btnCloseUp").addEventListener("click", () => {
  camCtrl.dist = 8.0; camCtrl.pitch = 0.28;
});
document.getElementById("btnCenterValley").addEventListener("click", () => {
  camCtrl.dist = 18.0; camCtrl.pitch = 0.48;
  if (!chkFollow.checked) { camCtrl.targetX = 505; camCtrl.targetZ = 585; }
});
document.getElementById("btnResetCam").addEventListener("click", () => {
  chkFollow.checked = false;
  camCtrl.targetX = 600; camCtrl.targetZ = 600;
  camCtrl.dist = 115.0; camCtrl.pitch = 0.95;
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
      world3d.updateTerrain(msg.terrain);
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

// 60fps 3D Render, Animation, Camera & Projected Name-Tag Loop
let lastMs = performance.now();
const projVec = new THREE.Vector3();

function loop(nowMs) {
  const dt = Math.min(0.05, (nowMs - lastMs) * 0.001);
  lastMs = nowMs;
  const tSec = nowMs * 0.001;

  // Keyboard WASD/Arrow panning
  const moveSpd = camCtrl.dist * 0.85 * dt;
  const fwdX = -Math.sin(camCtrl.yaw), fwdZ = -Math.cos(camCtrl.yaw);
  const rightX = Math.cos(camCtrl.yaw), rightZ = -Math.sin(camCtrl.yaw);
  if (keysDown.has("w") || keysDown.has("arrowup")) { chkFollow.checked = false; camCtrl.targetX += fwdX * moveSpd; camCtrl.targetZ += fwdZ * moveSpd; }
  if (keysDown.has("s") || keysDown.has("arrowdown")) { chkFollow.checked = false; camCtrl.targetX -= fwdX * moveSpd; camCtrl.targetZ -= fwdZ * moveSpd; }
  if (keysDown.has("a") || keysDown.has("arrowleft")) { chkFollow.checked = false; camCtrl.targetX -= rightX * moveSpd; camCtrl.targetZ -= rightZ * moveSpd; }
  if (keysDown.has("d") || keysDown.has("arrowright")) { chkFollow.checked = false; camCtrl.targetX += rightX * moveSpd; camCtrl.targetZ += rightZ * moveSpd; }

  if (latestFrame) {
    world3d.updateAtmosphere(latestFrame.summary, tSec);

    const matterMap = new Map();
    for (const m of latestFrame.matters) matterMap.set(m.id, m);

    // Sync creatures & smooth 60fps interpolation
    const aliveC = new Set();
    for (const c of latestFrame.creatures) {
      aliveC.add(c.id);
      let sm = smoothStates.get(c.id);
      if (!sm) {
        sm = { x: c.x, z: c.y, heading: c.heading };
        smoothStates.set(c.id, sm);
      } else {
        const lerpF = Math.min(1, dt * 12);
        sm.x += (c.x - sm.x) * lerpF;
        sm.z += (c.y - sm.z) * lerpF;
        let dh = c.heading - sm.heading;
        while (dh > Math.PI) dh -= Math.PI * 2;
        while (dh < -Math.PI) dh += Math.PI * 2;
        sm.heading += dh * lerpF;
      }

      if (chkFollow.checked && c.id === selectedId) {
        camCtrl.targetX += (sm.x - camCtrl.targetX) * Math.min(1, dt * 8);
        camCtrl.targetZ += (sm.z - camCtrl.targetZ) * Math.min(1, dt * 8);
      }

      let rig = world3d.creatureRigs.get(c.id);
      if (!rig) {
        if (c.species_tag === 0) rig = createHumanRig(c);
        else if (c.species_tag === 4) rig = createBirdRig();
        else rig = createQuadrupedRig(c.species_tag);
        world3d.creatureGroup.add(rig.root);
        world3d.creatureRigs.set(c.id, rig);
      }

      const gy = world3d.sampleElevation(sm.x, sm.z);
      const cSmooth = { ...c, x: sm.x, y: sm.z, heading: sm.heading };
      animateCreatureRig(rig, cSmooth, tSec, gy, matterMap, c.id === selectedId, world3d.emitParticle);
    }

    // Remove dead creatures & labels
    for (const [id, rig] of world3d.creatureRigs.entries()) {
      if (!aliveC.has(id)) {
        world3d.creatureGroup.remove(rig.root);
        world3d.creatureRigs.delete(id);
        smoothStates.delete(id);
        const el = labelEls.get(id);
        if (el) { el.remove(); labelEls.delete(id); }
      }
    }

    world3d.syncMatters(latestFrame.matters, camCtrl.targetX, camCtrl.targetZ, tSec);
    world3d.stepParticles(dt);

    // Position 3D Orbit Camera around target ground elevation
    const groundTargetY = world3d.sampleElevation(camCtrl.targetX, camCtrl.targetZ) + 0.9;
    const horiz = Math.cos(camCtrl.pitch) * camCtrl.dist;
    const vert = Math.sin(camCtrl.pitch) * camCtrl.dist;
    world3d.camera.position.set(
      camCtrl.targetX + Math.sin(camCtrl.yaw) * horiz,
      groundTargetY + vert,
      camCtrl.targetZ + Math.cos(camCtrl.yaw) * horiz
    );
    world3d.camera.lookAt(camCtrl.targetX, groundTargetY, camCtrl.targetZ);

    // Update projected 3D -> 2D Name & Thought Bubbles for nearby Humans/Animals
    const w = window.innerWidth, h = window.innerHeight;
    for (const c of latestFrame.creatures) {
      const rig = world3d.creatureRigs.get(c.id);
      if (!rig) continue;
      const distCam = world3d.camera.position.distanceTo(rig.root.position);
      const showLabel = (c.species_tag === 0 && distCam < 55) || (c.id === selectedId && distCam < 85);

      let el = labelEls.get(c.id);
      if (!showLabel) {
        if (el) el.style.display = "none";
        continue;
      }

      projVec.copy(rig.root.position);
      projVec.y += (c.species_tag === 0 ? 1.85 : 1.25);
      projVec.project(world3d.camera);

      if (projVec.z > 1 || projVec.z < -1) {
        if (el) el.style.display = "none";
        continue;
      }
      const sx = (projVec.x * 0.5 + 0.5) * w;
      const sy = (-projVec.y * 0.5 + 0.5) * h;

      if (!el) {
        el = document.createElement("div");
        el.className = "label-3d";
        labelsLayer.appendChild(el);
        labelEls.set(c.id, el);
      }
      el.style.display = "flex";
      el.style.left = `${sx.toFixed(1)}px`;
      el.style.top = `${sy.toFixed(1)}px`;

      const thought = (chkBubbles.checked && (c.id === selectedId || distCam < 22)) ? getThoughtBadge(c) : "";
      const nameHtml = `<span class="name-pill-3d ${c.id === selectedId ? "selected" : ""}">${getDisplayName(c)}</span>`;
      const thoughtHtml = thought ? `<span class="thought-pill-3d">${thought}</span>` : "";
      const markup = thoughtHtml + nameHtml;
      if (el.dataset.lastMarkup !== markup) {
        el.innerHTML = markup;
        el.dataset.lastMarkup = markup;
      }
    }
  }

  world3d.render();
  requestAnimationFrame(loop);
}

connectWS();
requestAnimationFrame(loop);
