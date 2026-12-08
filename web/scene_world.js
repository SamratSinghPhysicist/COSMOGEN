import * as THREE from "/static/vendor/three.module.min.js";

export const GRID_N = 128;
export const WORLD_SIZE = 1200.0;
export const CELL_SIZE = WORLD_SIZE / GRID_N;
export const ELEV_SCALE = 0.55;

function hash2(x, y) {
  let n = (x * 374761393 + y * 668265263) | 0;
  n = (n ^ (n >> 13)) * 1274126177;
  return ((n ^ (n >> 16)) >>> 0) / 4294967295;
}

export class WorldScene3D {
  constructor(canvas) {
    this.canvas = canvas;
    this.scene = new THREE.Scene();
    this.scene.background = new THREE.Color(0x88c9f2);
    this.scene.fog = new THREE.FogExp2(0x88c9f2, 0.0022);

    this.camera = new THREE.PerspectiveCamera(48, window.innerWidth / window.innerHeight, 0.4, 900);

    // Optimized WebGL renderer for CPU/integrated-GPU laptops (low memory, smooth 60fps)
    this.renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: "low-power" });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 1.5));
    this.renderer.setSize(window.innerWidth, window.innerHeight);

    // Natural Sun + Hemisphere Sky/Ground Illumination
    this.hemiLight = new THREE.HemisphereLight(0xdff4ff, 0x3b6e34, 0.95);
    this.scene.add(this.hemiLight);

    this.sunLight = new THREE.DirectionalLight(0xfff7e6, 1.15);
    this.sunLight.position.set(120, 180, 90);
    this.scene.add(this.sunLight);

    // Terrain & Animated Sloped Water Meshes
    this.terrainData = null;
    this.terrainMesh = null;
    this.waterMesh = null;
    this.waterBaseY = new Float32Array(GRID_N * GRID_N);
    this.waterIsWet = new Uint8Array(GRID_N * GRID_N);

    // Instanced Trees & Grass Tufts (2-3 draw calls for hundreds of props!)
    this.treeGroup = new THREE.Group();
    this.scene.add(this.treeGroup);
    this.treesBuilt = false;

    // Pooled Fire Lights (max 4 active lights for iGPU efficiency)
    this.fireLights = [];
    for (let i = 0; i < 4; i++) {
      const pl = new THREE.PointLight(0xff8c2b, 0, 16, 1.6);
      this.scene.add(pl);
      this.fireLights.push(pl);
    }

    // Dynamic Matter Prop Meshes
    this.matterGroup = new THREE.Group();
    this.scene.add(this.matterGroup);
    this.matterMeshes = new Map();

    // Creature Rigs
    this.creatureGroup = new THREE.Group();
    this.scene.add(this.creatureGroup);
    this.creatureRigs = new Map();

    // Lightweight Particle Pool (Water drops, Food crumbs, Sparks, Smoke, Love orbs)
    this.particles = [];
    this.particleGeo = new THREE.SphereGeometry(0.08, 6, 5);
    this.particleMats = {
      water: new THREE.MeshBasicMaterial({ color: 0x38bdf8 }),
      crumb: new THREE.MeshBasicMaterial({ color: 0xfb7185 }),
      spark: new THREE.MeshBasicMaterial({ color: 0xfde047 }),
      smoke: new THREE.MeshBasicMaterial({ color: 0xcbd5e1, transparent: true, opacity: 0.55 }),
      love:  new THREE.MeshBasicMaterial({ color: 0xf472b6 }),
    };
  }

  resize() {
    this.camera.aspect = window.innerWidth / window.innerHeight;
    this.camera.updateProjectionMatrix();
    this.renderer.setSize(window.innerWidth, window.innerHeight);
  }

  sampleElevation(wx, wz) {
    if (!this.terrainData) return 6.0;
    const fx = Math.max(0, Math.min(GRID_N - 1, wx / CELL_SIZE));
    const fz = Math.max(0, Math.min(GRID_N - 1, wz / CELL_SIZE));
    const x0 = Math.floor(fx), z0 = Math.floor(fz);
    const x1 = Math.min(GRID_N - 1, x0 + 1), z1 = Math.min(GRID_N - 1, z0 + 1);
    const tx = fx - x0, tz = fz - z0;
    const e00 = this.terrainData[z0 * GRID_N + x0][0];
    const e10 = this.terrainData[z0 * GRID_N + x1][0];
    const e01 = this.terrainData[z1 * GRID_N + x0][0];
    const e11 = this.terrainData[z1 * GRID_N + x1][0];
    const a = e00 + (e10 - e00) * tx;
    const b = e01 + (e11 - e01) * tx;
    return (a + (b - a) * tz) * ELEV_SCALE;
  }

  updateTerrain(cells) {
    this.terrainData = cells;

    if (!this.terrainMesh) {
      const geo = new THREE.PlaneGeometry(WORLD_SIZE, WORLD_SIZE, GRID_N - 1, GRID_N - 1);
      geo.rotateX(-Math.PI / 2);
      geo.translate(WORLD_SIZE * 0.5, 0, WORLD_SIZE * 0.5);
      const count = geo.attributes.position.count;
      geo.setAttribute("color", new THREE.BufferAttribute(new Float32Array(count * 3), 3));
      const mat = new THREE.MeshLambertMaterial({ vertexColors: true, flatShading: true });
      this.terrainMesh = new THREE.Mesh(geo, mat);
      this.scene.add(this.terrainMesh);

      const wGeo = new THREE.PlaneGeometry(WORLD_SIZE, WORLD_SIZE, GRID_N - 1, GRID_N - 1);
      wGeo.rotateX(-Math.PI / 2);
      wGeo.translate(WORLD_SIZE * 0.5, 0, WORLD_SIZE * 0.5);
      const wMat = new THREE.MeshLambertMaterial({
        color: 0x3b9ee0,
        transparent: true,
        opacity: 0.78,
        flatShading: true,
      });
      this.waterMesh = new THREE.Mesh(wGeo, wMat);
      this.scene.add(this.waterMesh);
    }

    const pos = this.terrainMesh.geometry.attributes.position;
    const col = this.terrainMesh.geometry.attributes.color;
    const wPos = this.waterMesh.geometry.attributes.position;

    const isNearWater = (gx, gy) => {
      for (let dy = -1; dy <= 1; dy++) {
        for (let dx = -1; dx <= 1; dx++) {
          const nx = Math.max(0, Math.min(GRID_N - 1, gx + dx));
          const ny = Math.max(0, Math.min(GRID_N - 1, gy + dy));
          if (cells[ny * GRID_N + nx][1] > 0.06) return true;
        }
      }
      return false;
    };

    for (let gy = 0; gy < GRID_N; gy++) {
      for (let gx = 0; gx < GRID_N; gx++) {
        const i = gy * GRID_N + gx;
        const [elev, water, tempK, veg] = cells[i];
        const yGround = elev * ELEV_SCALE;
        pos.setY(i, yGround);

        // Water surface follows river slope seamlessly where wet, hides below terrain where dry
        if (water > 0.04 || isNearWater(gx, gy)) {
          const wy = (elev + Math.max(0.18, water * 0.85)) * ELEV_SCALE;
          this.waterBaseY[i] = wy;
          this.waterIsWet[i] = water > 0.03 ? 1 : 0;
          wPos.setY(i, water > 0.03 ? wy : yGround - 0.12);
        } else {
          this.waterBaseY[i] = yGround - 1.5;
          this.waterIsWet[i] = 0;
          wPos.setY(i, yGround - 1.5);
        }

        let r, g, b;
        if (water > 0.06) {
          r = 0.42; g = 0.36; b = 0.25; // riverbed sand
        } else if (isNearWater(gx, gy) && elev < 24) {
          r = 0.84; g = 0.66; b = 0.42; // warm sandy shoreline
        } else if (tempK < 274.5 && elev > 28) {
          r = 0.90; g = 0.94; b = 0.98; // alpine snow
        } else if (elev > 29) {
          r = 0.56; g = 0.50; b = 0.43; // rocky highland
        } else {
          const v = Math.max(0, Math.min(1, veg));
          r = 0.42 - 0.10 * v;
          g = 0.66 + 0.09 * v;
          b = 0.28 + 0.04 * v;
        }
        col.setXYZ(i, r, g, b);
      }
    }

    pos.needsUpdate = true;
    col.needsUpdate = true;
    wPos.needsUpdate = true;
    this.terrainMesh.geometry.computeVertexNormals();
    this.waterMesh.geometry.computeVertexNormals();

    if (!this.treesBuilt) {
      this.buildStaticBiomeProps(cells);
      this.treesBuilt = true;
    }
  }

  buildStaticBiomeProps(cells) {
    const treeCoords = [];
    const grassCoords = [];
    for (let gy = 2; gy < GRID_N - 2; gy++) {
      for (let gx = 2; gx < GRID_N - 2; gx++) {
        const [elev, water, , veg] = cells[gy * GRID_N + gx];
        if (water > 0.04 || elev > 27) continue;
        const wx = gx * CELL_SIZE;
        const wz = gy * CELL_SIZE;
        const h = hash2(gx * 31, gy * 29);
        const distValley = Math.hypot(wx - 505, wz - 585);
        if (veg > 0.46 && h > 0.72 && distValley > 18 && treeCoords.length < 450) {
          treeCoords.push([wx + (h - 0.5) * 4, wz + (hash2(gy, gx) - 0.5) * 4, 0.8 + h * 0.65]);
        }
        if (veg > 0.30 && grassCoords.length < 1100 && hash2(gx * 13, gy * 7) > 0.42) {
          grassCoords.push([wx + hash2(gx, gy) * CELL_SIZE, wz + hash2(gy * 3, gx * 5) * CELL_SIZE]);
        }
      }
    }

    // Instanced 3D Tree Trunks + Layered Canopies (just 3 draw calls total!)
    if (treeCoords.length > 0) {
      const trunkGeo = new THREE.CylinderGeometry(0.24, 0.36, 3.0, 6);
      const trunkMat = new THREE.MeshLambertMaterial({ color: 0x6b4423, flatShading: true });
      const trunks = new THREE.InstancedMesh(trunkGeo, trunkMat, treeCoords.length);

      const crownGeo = new THREE.IcosahedronGeometry(1.75, 1);
      const crownMat = new THREE.MeshLambertMaterial({ color: 0x3b914d, flatShading: true });
      const crowns = new THREE.InstancedMesh(crownGeo, crownMat, treeCoords.length * 2);

      const dummy = new THREE.Object3D();
      const tint = new THREE.Color();
      treeCoords.forEach(([x, z, sc], idx) => {
        const y = this.sampleElevation(x, z);
        dummy.position.set(x, y + 1.4 * sc, z);
        dummy.scale.set(sc, sc, sc);
        dummy.rotation.y = x;
        dummy.updateMatrix();
        trunks.setMatrixAt(idx, dummy.matrix);

        dummy.position.set(x, y + 3.2 * sc, z);
        dummy.scale.set(sc * 1.15, sc * 0.95, sc * 1.15);
        dummy.updateMatrix();
        crowns.setMatrixAt(idx * 2, dummy.matrix);
        tint.setHSL(0.34 + (idx % 5) * 0.012, 0.48, 0.36 + (idx % 3) * 0.04);
        crowns.setColorAt(idx * 2, tint);

        dummy.position.set(x + 0.5 * sc, y + 4.1 * sc, z - 0.3 * sc);
        dummy.scale.set(sc * 0.78, sc * 0.78, sc * 0.78);
        dummy.updateMatrix();
        crowns.setMatrixAt(idx * 2 + 1, dummy.matrix);
        tint.setHSL(0.35, 0.52, 0.44);
        crowns.setColorAt(idx * 2 + 1, tint);
      });
      this.treeGroup.add(trunks, crowns);
    }

    // Instanced 3D Grass Blades
    if (grassCoords.length > 0) {
      const gGeo = new THREE.ConeGeometry(0.14, 0.55, 4);
      const gMat = new THREE.MeshLambertMaterial({ color: 0x4ca640, flatShading: true });
      const grass = new THREE.InstancedMesh(gGeo, gMat, grassCoords.length);
      const dummy = new THREE.Object3D();
      grassCoords.forEach(([x, z], idx) => {
        const y = this.sampleElevation(x, z);
        dummy.position.set(x, y + 0.22, z);
        dummy.rotation.y = idx * 1.3;
        dummy.scale.setScalar(0.8 + (idx % 4) * 0.18);
        dummy.updateMatrix();
        grass.setMatrixAt(idx, dummy.matrix);
      });
      this.treeGroup.add(grass);
    }
  }

  createMatterMesh(m) {
    const grp = new THREE.Group();
    const tag = m.origin_tag;

    if (m.is_composite && m.part_count >= 3) {
      // 3D Wooden Shelter / Lean-To Hut
      const wall = new THREE.Mesh(new THREE.BoxGeometry(2.6, 1.8, 2.4), new THREE.MeshLambertMaterial({ color: 0xc49a6c, flatShading: true }));
      wall.position.y = 0.9;
      const door = new THREE.Mesh(new THREE.BoxGeometry(0.75, 1.2, 0.12), new THREE.MeshLambertMaterial({ color: 0x3b2a1e }));
      door.position.set(0, 0.6, 1.2);
      const roof = new THREE.Mesh(new THREE.ConeGeometry(2.2, 1.4, 4), new THREE.MeshLambertMaterial({ color: 0x9e593b, flatShading: true }));
      roof.position.y = 2.45;
      roof.rotation.y = Math.PI / 4;
      grp.add(wall, door, roof);
      grp.userData.kind = "hut";
      return grp;
    }

    if (tag === 6) {
      // 3D Berry Bush
      const bush = new THREE.Mesh(new THREE.IcosahedronGeometry(0.45, 1), new THREE.MeshLambertMaterial({ color: 0x2f8745, flatShading: true }));
      bush.position.y = 0.35;
      grp.add(bush);
      const bMat = new THREE.MeshLambertMaterial({ color: 0xe11d48 });
      for (const [bx, by, bz] of [[0.2, 0.55, 0.2], [-0.25, 0.45, 0.18], [0.1, 0.62, -0.22]]) {
        const b = new THREE.Mesh(new THREE.SphereGeometry(0.09, 6, 5), bMat);
        b.position.set(bx, by, bz);
        grp.add(b);
      }
    } else if (tag === 7) {
      // Tuber earth mound + green sprout
      const mound = new THREE.Mesh(new THREE.SphereGeometry(0.38, 7, 5), new THREE.MeshLambertMaterial({ color: 0x7c502b, flatShading: true }));
      mound.scale.set(1.2, 0.45, 0.9);
      mound.position.y = 0.12;
      const shoot = new THREE.Mesh(new THREE.ConeGeometry(0.14, 0.45, 5), new THREE.MeshLambertMaterial({ color: 0x4ade80, flatShading: true }));
      shoot.position.y = 0.36;
      grp.add(mound, shoot);
    } else if (tag === 9) {
      // Spotted Pale Mushroom
      const stem = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.08, 0.28, 6), new THREE.MeshLambertMaterial({ color: 0xe7e5d8 }));
      stem.position.y = 0.14;
      const cap = new THREE.Mesh(new THREE.ConeGeometry(0.24, 0.18, 8), new THREE.MeshLambertMaterial({ color: 0xf5f0df, flatShading: true }));
      cap.position.y = 0.30;
      grp.add(stem, cap);
    } else if (tag === 0 || tag === 1 || tag === 3 || tag === 2) {
      const mat = new THREE.MeshLambertMaterial({ color: new THREE.Color(m.r, m.g, m.b), flatShading: true });
      const rock = new THREE.Mesh(new THREE.DodecahedronGeometry(0.26, 0), mat);
      rock.scale.set(m.sharpness > 0.38 ? 1.5 : 1.1, m.sharpness > 0.38 ? 0.45 : 0.75, 0.95);
      rock.position.y = 0.15;
      grp.add(rock);
    } else if (tag === 4 || m.is_composite) {
      // Wood Log OR Hafted Spear + Flame Cones if burning!
      const log = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.07, 0.95, 6), new THREE.MeshLambertMaterial({ color: 0x7a4b29, flatShading: true }));
      log.rotation.z = Math.PI * 0.46;
      log.position.y = 0.08;
      grp.add(log);
      if (m.is_composite) {
        const tip = new THREE.Mesh(new THREE.ConeGeometry(0.08, 0.24, 5), new THREE.MeshLambertMaterial({ color: 0xdbe2ea }));
        tip.rotation.z = -Math.PI * 0.5;
        tip.position.set(0.55, 0.12, 0);
        grp.add(tip);
      }
      // Hidden flame group enabled dynamically when burn_rate > 0.05!
      const fireGrp = new THREE.Group();
      const f1 = new THREE.Mesh(new THREE.ConeGeometry(0.32, 0.95, 6), new THREE.MeshBasicMaterial({ color: 0xf97316 }));
      f1.position.y = 0.48;
      const f2 = new THREE.Mesh(new THREE.ConeGeometry(0.18, 0.65, 6), new THREE.MeshBasicMaterial({ color: 0xfde047 }));
      f2.position.y = 0.38;
      fireGrp.add(f1, f2);
      fireGrp.visible = false;
      grp.add(fireGrp);
      grp.userData.fireGrp = fireGrp;
    } else {
      const mat = new THREE.MeshLambertMaterial({ color: new THREE.Color(m.r, m.g, m.b), flatShading: true });
      const obj = new THREE.Mesh(new THREE.SphereGeometry(0.24, 7, 6), mat);
      obj.scale.set(1.2, 0.65, 1.0);
      obj.position.y = 0.14;
      grp.add(obj);
    }
    return grp;
  }

  emitParticle = (x, y, z, kind) => {
    if (this.particles.length >= 150) return;
    const mesh = new THREE.Mesh(this.particleGeo, this.particleMats[kind] || this.particleMats.water);
    mesh.position.set(x, y, z);
    const vy = kind === "water" ? 1.4 + Math.random() : kind === "love" || kind === "smoke" ? 0.9 + Math.random() * 0.6 : 1.1;
    const vx = (Math.random() - 0.5) * (kind === "spark" ? 2.8 : 0.8);
    const vz = (Math.random() - 0.5) * (kind === "spark" ? 2.8 : 0.8);
    this.scene.add(mesh);
    this.particles.push({ mesh, vx, vy, vz, life: kind === "love" || kind === "smoke" ? 1.1 : 0.55, kind });
  };

  stepParticles(dt) {
    for (let i = this.particles.length - 1; i >= 0; i--) {
      const p = this.particles[i];
      p.life -= dt;
      if (p.life <= 0) {
        this.scene.remove(p.mesh);
        this.particles.splice(i, 1);
        continue;
      }
      if (p.kind === "water" || p.kind === "crumb" || p.kind === "spark") {
        p.vy -= 4.8 * dt;
      }
      p.mesh.position.x += p.vx * dt;
      p.mesh.position.y += p.vy * dt;
      p.mesh.position.z += p.vz * dt;
      p.mesh.scale.setScalar(Math.max(0.2, p.life * 1.1));
    }
  }

  updateAtmosphere(summary, tNow) {
    // Smooth Diurnal Sky, Sun Orbit, & Fog Color
    const solar = summary.global_solar;
    const tod = summary.time_of_day;
    const sunAngle = (tod - 0.25) * Math.PI * 2;
    this.sunLight.position.set(Math.cos(sunAngle) * 180, Math.max(25, Math.sin(sunAngle) * 200), 90);
    this.sunLight.intensity = 0.25 + solar * 1.15;
    this.hemiLight.intensity = 0.42 + solar * 0.65;

    const skyDay = new THREE.Color(0x88c9f2);
    const skyDusk = new THREE.Color(0xe59872);
    const skyNight = new THREE.Color(0x14203b);
    const skyCol = solar > 0.35
      ? skyDusk.clone().lerp(skyDay, Math.min(1, (solar - 0.35) / 0.45))
      : skyNight.clone().lerp(skyDusk, Math.max(0, solar / 0.35));

    this.scene.background.copy(skyCol);
    this.scene.fog.color.copy(skyCol);

    // Subtle animated ripples on wet water vertices
    if (this.waterMesh) {
      const wPos = this.waterMesh.geometry.attributes.position;
      for (let i = 0; i < this.waterIsWet.length; i++) {
        if (this.waterIsWet[i]) {
          wPos.setY(i, this.waterBaseY[i] + Math.sin(tNow * 2.6 + i * 0.35) * 0.055);
        }
      }
      wPos.needsUpdate = true;
    }
  }

  syncMatters(matters, focusX, focusZ, tNow) {
    const aliveIds = new Set();
    let lightIdx = 0;

    for (const m of matters) {
      if (m.held_by_id >= 0 || m.worn_by_id >= 0) continue;
      // Render matter props within 150m of camera target for crisp 60fps iGPU speed
      if (Math.hypot(m.x - focusX, m.y - focusZ) > 155) continue;
      aliveIds.add(m.id);

      let mesh = this.matterMeshes.get(m.id);
      if (!mesh) {
        mesh = this.createMatterMesh(m);
        this.matterGroup.add(mesh);
        this.matterMeshes.set(m.id, mesh);
      }
      const gy = this.sampleElevation(m.x, m.y);
      mesh.position.set(m.x, gy, m.y);

      if (mesh.userData.fireGrp) {
        const burning = m.burn_rate > 0.05;
        mesh.userData.fireGrp.visible = burning;
        if (burning) {
          const flick = 0.85 + 0.28 * Math.sin(tNow * 14 + m.id);
          mesh.userData.fireGrp.scale.set(1, flick, 1);
          if (Math.random() < 0.18) this.emitParticle(m.x, gy + 0.85, m.y, "smoke");
          if (lightIdx < this.fireLights.length) {
            this.fireLights[lightIdx].position.set(m.x, gy + 1.1, m.y);
            this.fireLights[lightIdx].intensity = 2.4 * flick;
            lightIdx++;
          }
        }
      }
    }

    for (let i = lightIdx; i < this.fireLights.length; i++) {
      this.fireLights[i].intensity = 0;
    }

    for (const [id, mesh] of this.matterMeshes.entries()) {
      if (!aliveIds.has(id)) {
        this.matterGroup.remove(mesh);
        this.matterMeshes.delete(id);
      }
    }
  }

  render() {
    this.renderer.render(this.scene, this.camera);
  }
}
