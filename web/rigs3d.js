import * as THREE from "/static/vendor/three.module.min.js";

// Shared low-poly stylized geometries to keep memory tiny on 8GB CPU-only systems
const GEO_SPHERE = new THREE.SphereGeometry(1, 10, 8);
const GEO_BOX = new THREE.BoxGeometry(1, 1, 1);
const GEO_CYL = new THREE.CylinderGeometry(1, 1, 1, 8);
const GEO_CONE = new THREE.ConeGeometry(1, 1, 7);
const GEO_SHADOW = new THREE.CircleGeometry(1, 14);
GEO_SHADOW.rotateX(-Math.PI / 2);

const MAT_SHADOW = new THREE.MeshBasicMaterial({
  color: 0x0b1a09,
  transparent: true,
  opacity: 0.28,
  depthWrite: false,
});

const MAT_HAIR_DARK = new THREE.MeshLambertMaterial({ color: 0x1c1816, flatShading: true });
const MAT_EYE = new THREE.MeshBasicMaterial({ color: 0x111827 });

function makeMat(hex, extra = {}) {
  return new THREE.MeshLambertMaterial({ color: hex, flatShading: true, ...extra });
}

export function createHumanRig(c) {
  const root = new THREE.Group();

  const mel = c.skin_melanin ?? 0.55;
  const r = (244 - mel * 95) / 255;
  const g = (196 - mel * 98) / 255;
  const b = (158 - mel * 95) / 255;
  const skinMat = new THREE.MeshLambertMaterial({
    color: new THREE.Color(r, g, b),
    flatShading: true,
  });

  const shadow = new THREE.Mesh(GEO_SHADOW, MAT_SHADOW);
  shadow.scale.set(0.42, 1, 0.42);
  shadow.position.y = 0.03;
  root.add(shadow);

  const pelvis = new THREE.Group();
  pelvis.position.y = 0.78;
  root.add(pelvis);

  // Pelvis / hips
  const hipMesh = new THREE.Mesh(GEO_SPHERE, skinMat);
  hipMesh.scale.set(0.16, 0.12, 0.20);
  pelvis.add(hipMesh);

  // Torso (spine pivot at pelvis)
  const torso = new THREE.Group();
  torso.position.y = 0.05;
  pelvis.add(torso);

  const chestMesh = new THREE.Mesh(GEO_CYL, skinMat);
  chestMesh.scale.set(0.18, 0.52, 0.22);
  chestMesh.position.y = 0.27;
  torso.add(chestMesh);

  // Draped covering mesh (ONLY visible when creature actually wears a hide/leaf cover!)
  const coverMat = makeMat(0x9a6532);
  const coverMesh = new THREE.Mesh(GEO_CYL, coverMat);
  coverMesh.scale.set(0.21, 0.56, 0.25);
  coverMesh.position.y = 0.26;
  coverMesh.visible = false;
  torso.add(coverMesh);

  // Subtle natural pregnancy belly indicator
  const pregMesh = new THREE.Mesh(GEO_SPHERE, skinMat);
  pregMesh.scale.set(0.16, 0.16, 0.16);
  pregMesh.position.set(0.11, 0.12, 0);
  pregMesh.visible = false;
  torso.add(pregMesh);

  // Neck & Head
  const headGroup = new THREE.Group();
  headGroup.position.y = 0.56;
  torso.add(headGroup);

  const neck = new THREE.Mesh(GEO_CYL, skinMat);
  neck.scale.set(0.065, 0.12, 0.065);
  neck.position.y = 0.04;
  headGroup.add(neck);

  const head = new THREE.Mesh(GEO_SPHERE, skinMat);
  head.scale.set(0.17, 0.19, 0.17);
  head.position.y = 0.22;
  headGroup.add(head);

  // Hair cap + optional female braid
  const hair = new THREE.Mesh(GEO_SPHERE, MAT_HAIR_DARK);
  hair.scale.set(0.18, 0.16, 0.18);
  hair.position.set(-0.02, 0.27, 0);
  headGroup.add(hair);

  if (c.is_female) {
    const braid = new THREE.Mesh(GEO_CONE, MAT_HAIR_DARK);
    braid.scale.set(0.065, 0.34, 0.065);
    braid.position.set(-0.16, 0.12, 0);
    braid.rotation.z = -0.35;
    headGroup.add(braid);
  }

  // Expressive eyes (+X is forward)
  const eyeL = new THREE.Mesh(GEO_SPHERE, MAT_EYE);
  eyeL.scale.set(0.026, 0.026, 0.026);
  eyeL.position.set(0.15, 0.23, 0.065);
  headGroup.add(eyeL);

  const eyeR = new THREE.Mesh(GEO_SPHERE, MAT_EYE);
  eyeR.scale.set(0.026, 0.026, 0.026);
  eyeR.position.set(0.15, 0.23, -0.065);
  headGroup.add(eyeR);

  // Articulated Arms (Upper -> Elbow -> Forearm -> Hand)
  const makeArm = (sideZ) => {
    const shoulder = new THREE.Group();
    shoulder.position.set(0, 0.48, sideZ * 0.23);
    torso.add(shoulder);

    const upper = new THREE.Mesh(GEO_CYL, skinMat);
    upper.scale.set(0.055, 0.28, 0.055);
    upper.position.y = -0.14;
    shoulder.add(upper);

    const elbow = new THREE.Group();
    elbow.position.y = -0.27;
    shoulder.add(elbow);

    const fore = new THREE.Mesh(GEO_CYL, skinMat);
    fore.scale.set(0.048, 0.26, 0.048);
    fore.position.y = -0.13;
    elbow.add(fore);

    const hand = new THREE.Mesh(GEO_SPHERE, skinMat);
    hand.scale.set(0.055, 0.055, 0.055);
    hand.position.y = -0.27;
    elbow.add(hand);

    return { shoulder, elbow, hand };
  };

  const armL = makeArm(1);
  const armR = makeArm(-1);

  // Held tool / food attachment inside right hand
  const heldGroup = new THREE.Group();
  heldGroup.position.set(0.03, -0.27, 0);
  armR.elbow.add(heldGroup);
  const heldStick = new THREE.Mesh(GEO_CYL, makeMat(0x7c4d2b));
  heldStick.scale.set(0.03, 0.85, 0.03);
  heldStick.rotation.z = Math.PI * 0.45;
  heldStick.position.x = 0.28;
  const heldTip = new THREE.Mesh(GEO_CONE, makeMat(0xdbe2ea));
  heldTip.scale.set(0.06, 0.18, 0.06);
  heldTip.rotation.z = -Math.PI * 0.5;
  heldTip.position.set(0.72, 0.05, 0);
  const heldOrb = new THREE.Mesh(GEO_SPHERE, makeMat(0xe11d48));
  heldOrb.scale.set(0.09, 0.09, 0.09);
  heldGroup.add(heldStick, heldTip, heldOrb);
  heldGroup.visible = false;

  // Articulated Legs (Hip -> Thigh -> Knee -> Shin)
  const makeLeg = (sideZ) => {
    const hip = new THREE.Group();
    hip.position.set(0, -0.02, sideZ * 0.11);
    pelvis.add(hip);

    const thigh = new THREE.Mesh(GEO_CYL, skinMat);
    thigh.scale.set(0.068, 0.38, 0.068);
    thigh.position.y = -0.19;
    hip.add(thigh);

    const knee = new THREE.Group();
    knee.position.y = -0.38;
    hip.add(knee);

    const shin = new THREE.Mesh(GEO_CYL, skinMat);
    shin.scale.set(0.055, 0.38, 0.055);
    shin.position.y = -0.19;
    knee.add(shin);

    const foot = new THREE.Mesh(GEO_BOX, skinMat);
    foot.scale.set(0.15, 0.06, 0.09);
    foot.position.set(0.04, -0.38, 0);
    knee.add(foot);

    return { hip, knee };
  };

  const legL = makeLeg(1);
  const legR = makeLeg(-1);

  // Selection Halo ring on ground
  const haloMat = new THREE.MeshBasicMaterial({ color: 0xfde047, side: THREE.DoubleSide });
  const halo = new THREE.Mesh(new THREE.RingGeometry(0.45, 0.56, 20), haloMat);
  halo.rotation.x = -Math.PI / 2;
  halo.position.y = 0.05;
  halo.visible = false;
  root.add(halo);

  return {
    root, kind: "human",
    pelvis, torso, headGroup, armL, armR, legL, legR,
    coverMesh, coverMat, pregMesh, heldGroup, heldStick, heldTip, heldOrb, halo,
  };
}

export function createQuadrupedRig(speciesTag) {
  const root = new THREE.Group();
  const isDeer = speciesTag === 3;
  const isWolf = speciesTag === 1;

  const bodyCol = isDeer ? 0xbd733b : isWolf ? 0x7a736d : 0xe88b2a;
  const bellyCol = isDeer ? 0xf3e5d0 : isWolf ? 0xa8a29e : 0xfde68a;
  const matBody = makeMat(bodyCol);
  const matBelly = makeMat(bellyCol);

  const scaleBase = isDeer ? 0.92 : isWolf ? 0.72 : 0.45;
  const bodyGroup = new THREE.Group();
  bodyGroup.scale.setScalar(scaleBase);
  root.add(bodyGroup);

  const shadow = new THREE.Mesh(GEO_SHADOW, MAT_SHADOW);
  shadow.scale.set(0.65 * scaleBase, 1, 0.45 * scaleBase);
  shadow.position.y = 0.03;
  root.add(shadow);

  const torso = new THREE.Group();
  torso.position.y = 0.62;
  bodyGroup.add(torso);

  const trunk = new THREE.Mesh(GEO_CYL, matBody);
  trunk.rotation.z = Math.PI / 2;
  trunk.scale.set(0.24, 0.92, 0.22);
  torso.add(trunk);

  const rump = new THREE.Mesh(GEO_SPHERE, matBelly);
  rump.scale.set(0.16, 0.16, 0.16);
  rump.position.set(-0.44, 0.04, 0);
  torso.add(rump);

  // Neck & Head
  const neck = new THREE.Group();
  neck.position.set(0.38, 0.10, 0);
  torso.add(neck);

  const neckMesh = new THREE.Mesh(GEO_CYL, matBody);
  neckMesh.scale.set(0.11, isDeer ? 0.44 : 0.24, 0.11);
  neckMesh.position.set(0.08, isDeer ? 0.20 : 0.10, 0);
  neckMesh.rotation.z = -0.45;
  neck.add(neckMesh);

  const head = new THREE.Mesh(GEO_SPHERE, matBody);
  head.scale.set(0.20, 0.15, 0.14);
  head.position.set(0.22, isDeer ? 0.40 : 0.20, 0);
  neck.add(head);

  const snout = new THREE.Mesh(GEO_CYL, matBelly);
  snout.rotation.z = Math.PI / 2;
  snout.scale.set(0.075, 0.18, 0.075);
  snout.position.set(0.38, isDeer ? 0.37 : 0.18, 0);
  neck.add(snout);

  // Ears / Antlers
  const earMat = makeMat(isDeer ? 0x5c361a : bodyCol);
  for (const sz of [-1, 1]) {
    const ear = new THREE.Mesh(GEO_CONE, earMat);
    ear.scale.set(0.05, 0.14, 0.05);
    ear.position.set(0.16, (isDeer ? 0.54 : 0.34), sz * 0.10);
    ear.rotation.x = sz * 0.3;
    neck.add(ear);
  }
  const antlers = new THREE.Group();
  if (isDeer) {
    const antMat = makeMat(0x4a2e18);
    for (const sz of [-1, 1]) {
      const main = new THREE.Mesh(GEO_CYL, antMat);
      main.scale.set(0.02, 0.32, 0.02);
      main.position.set(0.18, 0.62, sz * 0.08);
      main.rotation.x = sz * 0.25;
      antlers.add(main);
    }
    neck.add(antlers);
  }

  // Tail
  const tail = new THREE.Group();
  tail.position.set(-0.46, 0.12, 0);
  torso.add(tail);
  const tailMesh = new THREE.Mesh(GEO_CYL, matBody);
  tailMesh.scale.set(0.045, isDeer ? 0.16 : 0.46, 0.045);
  tailMesh.position.set(-0.14, isWolf ? -0.10 : 0.14, 0);
  tailMesh.rotation.z = isWolf ? 0.8 : -0.6;
  tail.add(tailMesh);

  // 4 Legs
  const legs = [];
  const legPos = [[0.32, 0.13], [0.32, -0.13], [-0.32, 0.13], [-0.32, -0.13]];
  for (const [lx, lz] of legPos) {
    const leg = new THREE.Group();
    leg.position.set(lx, -0.12, lz);
    const lmesh = new THREE.Mesh(GEO_CYL, matBody);
    lmesh.scale.set(0.05, 0.50, 0.05);
    lmesh.position.y = -0.25;
    leg.add(lmesh);
    torso.add(leg);
    legs.push(leg);
  }

  const haloMat = new THREE.MeshBasicMaterial({ color: 0xfde047, side: THREE.DoubleSide });
  const halo = new THREE.Mesh(new THREE.RingGeometry(0.45, 0.56, 20), haloMat);
  halo.rotation.x = -Math.PI / 2;
  halo.position.y = 0.05;
  halo.visible = false;
  root.add(halo);

  return { root, kind: "quad", bodyGroup, torso, neck, tail, legs, antlers, halo };
}

export function createBirdRig() {
  const root = new THREE.Group();
  const shadow = new THREE.Mesh(GEO_SHADOW, MAT_SHADOW);
  shadow.scale.set(0.22, 1, 0.18);
  shadow.position.y = 0.03;
  root.add(shadow);

  const body = new THREE.Group();
  body.position.y = 0.22;
  root.add(body);

  const torso = new THREE.Mesh(GEO_SPHERE, makeMat(0x60a5fa));
  torso.scale.set(0.16, 0.12, 0.11);
  body.add(torso);

  const head = new THREE.Mesh(GEO_SPHERE, makeMat(0xfde047));
  head.scale.set(0.09, 0.09, 0.09);
  head.position.set(0.14, 0.08, 0);
  body.add(head);

  const beak = new THREE.Mesh(GEO_CONE, makeMat(0xf97316));
  beak.scale.set(0.03, 0.08, 0.03);
  beak.rotation.z = -Math.PI / 2;
  beak.position.set(0.24, 0.07, 0);
  body.add(beak);

  const wingL = new THREE.Mesh(GEO_BOX, makeMat(0x3b82f6));
  wingL.scale.set(0.12, 0.02, 0.18);
  wingL.position.set(0, 0.04, 0.12);
  body.add(wingL);

  const wingR = new THREE.Mesh(GEO_BOX, makeMat(0x3b82f6));
  wingR.scale.set(0.12, 0.02, 0.18);
  wingR.position.set(0, 0.04, -0.12);
  body.add(wingR);

  const halo = new THREE.Mesh(new THREE.RingGeometry(0.25, 0.33, 16), new THREE.MeshBasicMaterial({ color: 0xfde047, side: THREE.DoubleSide }));
  halo.rotation.x = -Math.PI / 2;
  halo.position.y = 0.04;
  halo.visible = false;
  root.add(halo);

  return { root, kind: "bird", body, wingL, wingR, halo };
}

// ---- Procedural 3D Action Animations (Realistic Gestures for Every Action!) ----

export function animateCreatureRig(rig, c, tNow, groundY, matterMap, isSelected, emitParticle) {
  rig.root.position.set(c.x, groundY, c.y);
  rig.root.rotation.y = -c.heading;
  rig.halo.visible = isSelected;

  const speed = Math.hypot(c.vx, c.vy);
  const act = c.current_action_id;
  const inContact = c.in_contact;
  const sub = c.contact_subkind;
  const pulse = c.action_pulse || 0;

  if (rig.kind === "human") {
    const stageScale = c.stage_id === 0 ? 0.58 : c.stage_id === 1 ? 0.80 : 1.0;
    rig.root.scale.setScalar(stageScale);

    // Bare body by default; draped hide/leaf wrap ONLY if creature actually wears one
    if (c.worn_cover_id >= 0) {
      rig.coverMesh.visible = true;
      const wm = matterMap.get(c.worn_cover_id);
      if (wm) rig.coverMat.color.setRGB(wm.r, wm.g, wm.b);
    } else {
      rig.coverMesh.visible = false;
    }
    rig.pregMesh.visible = !!c.is_pregnant;

    // Held tool / food display
    const heldId = c.held_left_id >= 0 ? c.held_left_id : c.held_right_id;
    const hm = heldId >= 0 ? matterMap.get(heldId) : null;
    if (hm) {
      rig.heldGroup.visible = true;
      const isTool = hm.is_composite || hm.sharpness > 0.35 || hm.origin_tag === 4;
      rig.heldStick.visible = isTool;
      rig.heldTip.visible = hm.is_composite || hm.sharpness > 0.35;
      rig.heldOrb.visible = !isTool;
      if (!isTool) rig.heldOrb.material.color.setRGB(hm.r, hm.g, hm.b);
    } else {
      rig.heldGroup.visible = false;
    }

    // Reset default neutral pose before applying action animation
    rig.pelvis.position.set(0, 0.78, 0);
    rig.pelvis.rotation.set(0, 0, 0);
    rig.torso.rotation.set(0, 0, 0);
    rig.headGroup.rotation.set(0, 0, 0);
    rig.armL.shoulder.rotation.set(0, 0, 0);
    rig.armR.shoulder.rotation.set(0, 0, 0);
    rig.armL.elbow.rotation.set(0, 0, 0);
    rig.armR.elbow.rotation.set(0, 0, 0);
    rig.legL.hip.rotation.set(0, 0, 0);
    rig.legR.hip.rotation.set(0, 0, 0);
    rig.legL.knee.rotation.set(0, 0, 0);
    rig.legR.knee.rotation.set(0, 0, 0);

    if (!inContact && speed > 0.15) {
      // Natural Walk / Run cycle
      const freq = act === 2 ? 12.0 : 8.5;
      const amp = act === 2 ? 0.78 : 0.52;
      const ph = tNow * freq + c.id;
      const s = Math.sin(ph);
      rig.pelvis.position.y = 0.78 + Math.abs(Math.cos(ph)) * 0.04;
      rig.torso.rotation.z = act === 2 ? -0.22 : -0.08;
      rig.legL.hip.rotation.z = s * amp;
      rig.legR.hip.rotation.z = -s * amp;
      rig.legL.knee.rotation.z = Math.min(0, -s * 0.45 - 0.15);
      rig.legR.knee.rotation.z = Math.min(0, s * 0.45 - 0.15);
      rig.armL.shoulder.rotation.z = -s * amp * 0.75;
      rig.armR.shoulder.rotation.z = s * amp * 0.75;
      rig.armL.elbow.rotation.z = 0.35;
      rig.armR.elbow.rotation.z = 0.35;
    } else if (act === 6 && inContact && sub === 1) {
      // DRINKING WATER: Kneel down by riverbank, scoop water with cupped hands up to tilted mouth!
      const scoop = Math.sin(tNow * 5.2 + c.id);
      const lift = Math.max(0, scoop);
      rig.pelvis.position.y = 0.44;
      rig.legL.hip.rotation.z = 1.05;
      rig.legL.knee.rotation.z = -1.65;
      rig.legR.hip.rotation.z = 0.75;
      rig.legR.knee.rotation.z = -1.35;
      rig.torso.rotation.z = -0.58 + lift * 0.22;
      rig.headGroup.rotation.z = -0.20 + lift * 0.28;
      rig.armL.shoulder.rotation.z = 0.65 + lift * 0.95;
      rig.armR.shoulder.rotation.z = 0.65 + lift * 0.95;
      rig.armL.shoulder.rotation.x = -0.18;
      rig.armR.shoulder.rotation.x = 0.18;
      rig.armL.elbow.rotation.z = 0.5 + lift * 1.1;
      rig.armR.elbow.rotation.z = 0.5 + lift * 1.1;
      if (Math.random() < 0.25) emitParticle(c.x + Math.cos(c.heading) * 0.55, groundY + 0.35, c.y + Math.sin(c.heading) * 0.55, "water");
    } else if (act === 6 && inContact) {
      // EATING / TASTING / NURSING: Bring hand to mouth with rhythmic chewing nod
      const chew = Math.sin(tNow * 8.0 + c.id);
      rig.pelvis.position.y = sub === 3 ? 0.65 : 0.72;
      rig.torso.rotation.z = -0.15;
      rig.headGroup.rotation.z = -0.12 + chew * 0.12;
      rig.armR.shoulder.rotation.z = 0.85 + chew * 0.15;
      rig.armR.elbow.rotation.z = 1.45 + chew * 0.25;
      if (Math.random() < 0.14) emitParticle(c.x + Math.cos(c.heading) * 0.35, groundY + 1.25, c.y + Math.sin(c.heading) * 0.35, "crumb");
    } else if (act === 7 && inContact) {
      // STRIKING / KNAPPING / HUNTING: Full overhead windup chop
      const swing = Math.sin(pulse * Math.PI);
      rig.torso.rotation.z = -0.25 - swing * 0.35;
      rig.torso.rotation.y = (0.5 - swing) * 0.5;
      rig.armR.shoulder.rotation.z = 2.1 - swing * 2.2;
      rig.armR.elbow.rotation.z = 0.45;
      if (pulse > 0.7 && Math.random() < 0.45) {
        emitParticle(c.x + Math.cos(c.heading) * 0.7, groundY + 0.35, c.y + Math.sin(c.heading) * 0.7, "spark");
      }
    } else if (act === 8 && inContact) {
      // WORKING / FRICTION FIRE / BINDING: Kneel forward & rapidly rub objects together!
      const rub = Math.sin(tNow * 16.0 + c.id);
      rig.pelvis.position.y = 0.46;
      rig.legL.hip.rotation.z = 0.95;
      rig.legL.knee.rotation.z = -1.6;
      rig.legR.hip.rotation.z = 0.95;
      rig.legR.knee.rotation.z = -1.6;
      rig.torso.rotation.z = -0.68;
      rig.headGroup.rotation.z = -0.25;
      rig.armL.shoulder.rotation.z = 0.95 + rub * 0.28;
      rig.armR.shoulder.rotation.z = 0.95 - rub * 0.28;
      rig.armL.shoulder.rotation.x = -0.25;
      rig.armR.shoulder.rotation.x = 0.25;
      rig.armL.elbow.rotation.z = 0.9;
      rig.armR.elbow.rotation.z = 0.9;
      if (Math.random() < 0.28) emitParticle(c.x + Math.cos(c.heading) * 0.55, groundY + 0.3, c.y + Math.sin(c.heading) * 0.55, "smoke");
    } else if (act === 9 && inContact) {
      // DRAPING / WRAPPING COVER: Arms sweeping smoothly around chest & shoulders
      const wrap = Math.sin(tNow * 6.0);
      rig.armL.shoulder.rotation.z = 1.05;
      rig.armR.shoulder.rotation.z = 1.05;
      rig.armL.shoulder.rotation.x = 0.65 + wrap * 0.2;
      rig.armR.shoulder.rotation.x = -0.65 - wrap * 0.2;
      rig.armL.elbow.rotation.z = 1.25;
      rig.armR.elbow.rotation.z = 1.25;
    } else if (act === 10 && inContact) {
      // BONDING / GROOMING: Gentle affectionate reach & comforting nod
      const sway = Math.sin(tNow * 3.5 + c.id);
      rig.torso.rotation.z = -0.18;
      rig.headGroup.rotation.z = sway * 0.1;
      rig.armL.shoulder.rotation.z = 1.05 + sway * 0.14;
      rig.armR.shoulder.rotation.z = 1.05 - sway * 0.14;
      rig.armL.elbow.rotation.z = 0.45;
      rig.armR.elbow.rotation.z = 0.45;
      if (Math.random() < 0.14) emitParticle(c.x, groundY + 1.5, c.y, "love");
    } else if (act === 11 && inContact) {
      // INTIMACY / MATING: Tender seated/reclining close embrace without clipping
      const rhythm = Math.sin(tNow * 4.2);
      const breath = Math.cos(tNow * 4.2);
      rig.pelvis.position.y = 0.36;
      rig.pelvis.position.x = -0.10 + rhythm * 0.03;
      rig.legL.hip.rotation.z = 1.10;
      rig.legL.knee.rotation.z = -1.45;
      rig.legR.hip.rotation.z = 1.10;
      rig.legR.knee.rotation.z = -1.45;
      if (c.is_female) {
        rig.torso.rotation.z = 0.25 + breath * 0.06;
        rig.headGroup.rotation.z = -0.22 + rhythm * 0.07;
      } else {
        rig.torso.rotation.z = -0.32 + rhythm * 0.07;
        rig.headGroup.rotation.z = -0.12 + breath * 0.06;
      }
      rig.armL.shoulder.rotation.z = 1.25 + rhythm * 0.12;
      rig.armR.shoulder.rotation.z = 1.25 + rhythm * 0.12;
      rig.armL.shoulder.rotation.x = -0.35;
      rig.armR.shoulder.rotation.x = 0.35;
      rig.armL.elbow.rotation.z = 0.95;
      rig.armR.elbow.rotation.z = 0.95;
      if (Math.random() < 0.25) emitParticle(c.x, groundY + 0.95, c.y, "love");
    } else if (act === 0) {
      // RESTING / SLEEPING: Relaxed seated/curled posture with slow chest breathing
      const breath = Math.sin(tNow * 2.0 + c.id);
      rig.pelvis.position.y = 0.32;
      rig.legL.hip.rotation.z = 1.35;
      rig.legR.hip.rotation.z = 1.35;
      rig.legL.knee.rotation.z = -1.55;
      rig.legR.knee.rotation.z = -1.55;
      rig.torso.rotation.z = -0.15 + breath * 0.04;
      rig.headGroup.rotation.z = -0.15;
      rig.armL.shoulder.rotation.z = 0.35;
      rig.armR.shoulder.rotation.z = 0.35;
      rig.armL.elbow.rotation.z = 0.65;
      rig.armR.elbow.rotation.z = 0.65;
    } else {
      // Alert idle breathing
      const breath = Math.sin(tNow * 2.6 + c.id);
      rig.torso.rotation.z = breath * 0.03;
    }
  } else if (rig.kind === "quad") {
    const stageScale = c.stage_id === 0 ? 0.55 : c.stage_id === 1 ? 0.80 : 1.0;
    rig.root.scale.setScalar(stageScale);
    if (rig.antlers) rig.antlers.visible = !c.is_female && c.stage_id >= 2;

    rig.torso.position.y = 0.62;
    rig.torso.rotation.set(0, 0, 0);
    rig.neck.rotation.set(0, 0, 0);
    rig.tail.rotation.set(0, 0, 0);
    for (const l of rig.legs) l.rotation.set(0, 0, 0);

    if (!inContact && speed > 0.2) {
      const ph = tNow * 11.0 + c.id;
      const s = Math.sin(ph) * 0.55;
      rig.legs[0].rotation.z = s;
      rig.legs[1].rotation.z = -s;
      rig.legs[2].rotation.z = -s;
      rig.legs[3].rotation.z = s;
      rig.torso.position.y = 0.62 + Math.abs(Math.cos(ph)) * 0.04;
    } else if (act === 6 && inContact) {
      // Quadruped lowering head to drink water or graze grass!
      const dip = Math.sin(tNow * 4.5 + c.id) * 0.14;
      rig.neck.rotation.z = -1.05 + dip;
      if (sub === 1 && Math.random() < 0.15) emitParticle(c.x + Math.cos(c.heading) * 0.6, groundY + 0.15, c.y + Math.sin(c.heading) * 0.6, "water");
    } else if (act === 0) {
      // Lying down to rest
      rig.torso.position.y = 0.26;
      for (const l of rig.legs) l.rotation.z = 1.25;
    } else if ((act === 10 || act === 11) && inContact) {
      rig.neck.rotation.z = Math.sin(tNow * 4.0) * 0.18;
      rig.tail.rotation.y = Math.sin(tNow * 10.0) * 0.45;
      if (Math.random() < 0.18) emitParticle(c.x, groundY + 0.9, c.y, "love");
    }

    // Friendly wolf tail wag when high oxytocin!
    if (c.species_tag === 1 && c.oxytocin > 0.55) {
      rig.tail.rotation.y = Math.sin(tNow * 9.0 + c.id) * 0.45;
    }
  } else if (rig.kind === "bird") {
    const hop = speed > 0.15 ? Math.abs(Math.sin(tNow * 12.0 + c.id)) * 0.18 : 0;
    rig.body.position.y = 0.22 + hop;
    const flap = speed > 0.8 ? Math.sin(tNow * 20.0 + c.id) * 0.7 : Math.sin(tNow * 4.0 + c.id) * 0.1;
    rig.wingL.rotation.x = flap;
    rig.wingR.rotation.x = -flap;
  }
}
