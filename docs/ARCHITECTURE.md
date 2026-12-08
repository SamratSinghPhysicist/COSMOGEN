# COSMOGEN — Foundational Architecture Specification

## 1. Core Scientific Mandate

**COSMOGEN** is a continuous-time, continuous-space artificial-life and real-world physical simulation built around one strict non-negotiable invariant:

> **No behavior, recipe, knowledge, morality, culture, or evolutionary milestone may be pre-programmed into creature minds.**

Every organism—whether an early human, wild canid (wolf/dog), wild felid (cat), or herbivore—perceives the world strictly through **raw physical and chemical sensory arrays** (visual RGB/luminance/motion/edge cues, 4-channel chemical scent spectra, directional acoustics, tactile hardness/sharpness/temperature, and internal homeostatic receptors). No semantic labels (`"water"`, `"berry"`, `"fire"`, `"spear"`, `"clothes"`, `"friend"`, `"forbidden"`) ever cross the sensory boundary into a brain.

---

## 2. Hardware & Runtime Budget

Target constraints: **CPU-only (no discrete GPU), ≤ 8 GB RAM, zero paid APIs ($0 cost)**.

| Component | Implementation | CPU / Memory Budget |
|---|---|---|
| Simulation Kernel | Native C++20 (`engine_cpp/`, MinGW-W64 `g++ -O3 -static`) compiled to `cosmogen_core.dll` | ~15–40 MB RAM, single-tick ~0.3–1.5 ms |
| Telemetry & Control Server | Python 3.13 + FastAPI + WebSocket (`cosmogen/server.py`) | ~40–60 MB RAM |
| Observatory Frontend | Pure HTML5 Canvas 2D + Vanilla JS (`web/`, zero frameworks, zero GPU shaders) | ~60–120 MB browser tab |

Because the physics, chemistry, biology, and neural learning loops execute in native compiled C++, COSMOGEN runs smoothly at **1× real-time** AND fast-forwards at **25×–500×** so multi-generational biological evolution and cultural divergence can be observed directly on a low-power CPU.

---

## 3. Six Coupled Simulation Layers

### Layer 1: Continuous Space, Time & Physical Environment (`terrain.hpp`)
- **Continuous World Coordinates:** $2000\,\text{m} \times 2000\,\text{m}$ continuous space wrapped softly at world bounds, underlain by a $128 \times 128$ continuous environmental field grid ($15.625\,\text{m}$ cell resolution, bilinearly sampled at any $(x,y)$).
- **Continuous Time:** Fixed physical integration step $\Delta t = 0.1\,\text{s}$ with configurable biological/diurnal cycle length (`day_length_sec`, default `180.0 s`) so locomotion occurs in real-time Newtonian seconds while seasons, pregnancy, growth, and evolution proceed on an observable scale via continuous differential equations.
- **Terrain & Hydrology:**
  - Multi-octave procedural elevation $H(x,y)$ forming cold alpine highlands, rocky mineral ridges, temperate woodlands, fertile river valleys, grassy savannas, and a central river flowing into a lowland basin lake.
  - Continuous shallow-water downhill flux ($\nabla(H + d_{\text{water}})$), evaporation driven by solar irradiance & temperature, humidity buildup, convective rainfall, and soil moisture retention.
  - Microclimate thermodynamics: solar angle (day/night + seasonal axial tilt), altitude lapse rate, wind chill, and ambient air temperature $T_{\text{air}}(x,y,t)$ in Kelvin.
- **4-Channel Chemical Plume Field:** Spatial diffusion + wind advection + exponential decay across four continuous volatile bands:
  1. `scent_plant_sweet` (ripe fruits, floral sugars, growing biomass)
  2. `scent_protein_decay` (blood, live musk, raw meat, rotting carcasses)
  3. `scent_smoke_mineral` (combustion plumes, hot ash, damp stone/water vapor)
  4. `scent_social_kin` (species/individual pheromone signatures)

### Layer 2: Unified Matter, Mechanics & Emergent Chemistry (`chemistry.hpp`)
Every physical object in the world is a single unified `Matter` entity—there are no item enums or crafting recipes.
- **Continuous Composition Vector:**
  - `water` ($\text{H}_2\text{O}$), `cellulose` (wood/fiber), `carbohydrate`, `protein`, `lipid`, `silicate` (stone/flint/clay), `metal` (iron-bearing mineral), `alkaloid_toxin`, `pathogen_load`.
- **Morphological & Physical Properties:**
  - Mass $m$, radius $r$, temperature $T\,(\text{K})$, `hardness`, `brittleness`, `sharpness`, `length_reach`, `flexibility`, `insulation`, `moisture`, `fuel_energy`, `burn_rate`, `integrity`, `decay`, `cooked_fraction`.
- **Emergent Physical/Chemical Transitions:**
  1. **Conchoidal Fracture (Emergent Knapping):** Striking high-`hardness`, high-`brittleness` silicate matter with sufficient kinetic impulse fractures it into fragments with higher `sharpness` and smaller radius.
  2. **Mechanical Composite Binding (Emergent Compound Tools):** Applying the `WORK_RUB_TOGETHER` motor primitive when flexible fiber (`flexibility > 0.45`) is available near/held with two rigid objects binds them physically: composite `length_reach` sums/extends, `sharpness` inherits the sharpest component, `mass` combines. Combat/hunting puncture damage scales with $\frac{F \cdot \text{length\_reach} \cdot \text{sharpness}}{\text{area}}$, naturally turning a sharp stone bound to a long stick into a lethal levered weapon without any `"spear"` recipe.
  3. **Friction & Combustion Thermodynamics:** Rubbing two low-moisture woody/fibrous objects generates friction heat $\Delta Q = \mu F_n v \Delta t$. Crossing $T_{\text{ignition}} \approx 515\,\text{K}$ ignites exothermic oxidation (`burn_rate > 0`), radiating thermal energy $Q$, visible glow, and smoke scent while consuming fuel into ash.
  4. **Thermal Denaturation & Cooking:** Exposing organic matter to $T > 340\,\text{K}$ exponentially decays `pathogen_load` and heat-labile `alkaloid_toxin`, increases `cooked_fraction` (raising digestive nutrient extraction efficiency), and drives off `moisture`.
  5. **Ceramic Sintering & Metal Reduction:** Heating wet silicate clay drives off moisture and raises `hardness` + `integrity`; extreme sustained reducing fire on high-metal mineral raises malleability/hardness.
  6. **Carcass Extraction & Insulation:** Striking an organic carcass with high-`sharpness` matter detaches nutrient-dense meat chunks and fibrous high-`insulation` pelts/hides. Draping any high-`insulation` matter onto a body lowers convective heat loss in cold climates (and increases overheating risk in hot climates).

### Layer 3: Physiology, Endocrinology, Reproduction & Open-Ended Evolution (`physiology.hpp`, `genetics.hpp`)
- **Homeostatic Variables:** `hydration`, `glucose`, `adipose_fat`, `muscle_mass`, `core_temp_k` (target ~310.15 K), `oxygen_stamina`, `tissue_integrity`, `blood_volume`, `toxin_load`, `pathogen_load`.
- **Neuroendocrine Modulators:** `dopamine` (prediction error & novelty), `serotonin` (satiety & security), `cortisol` (pain, stress, threat, hypothermia/dehydration), `oxytocin` (bonding, grooming, nursing, warmth), `repro_hormone` (puberty, fertility cycles, libido).
- **Real Life Cycle & Reproduction:**
  - Biological sex (chromosomal `XX` / `XY`), sexual maturation from `Infant` $\to$ `Juvenile` $\to$ `Adult` $\to$ `Elder`.
  - Sexual reproduction produces a fertilized embryo inside the mother (`gestation_progress`), increasing maternal caloric/protein demand until live birth of a helpless `Infant` requiring nursing (`lactation`) or shared soft food, with high neural plasticity during early life.
- **Open-Ended Genome (32 Continuous Evolvable Genes):**
  - Morphology (`adult_mass`, `limb_length`, `jaw_force`, `claw_sharpness`, `fur_insulation`, `skin_melanin`), Metabolism (`basal_rate`, `amylase_gut`, `protease_gut`, `cellulase_gut`, `toxin_resistance`, `cold_tolerance`), Sensory Gains (`vision_range`, `motion_gain`, `olfaction_gain`, `hearing_gain`), Neuroanatomy (`cortex_capacity`, `planning_horizon`, `plasticity_rate`, `imitation_gain`, `vocal_bandwidth`, `curiosity_drive`, `cortisol_reactivity`, `oxytocin_gain`, `dominance_bias`, `norm_sensitivity`).
  - Offspring inherit sexually recombined diploid-averaged genes + small Gaussian mutations. No preset evolutionary tree exists: selection pressure comes strictly from survival and raising offspring to reproductive age in the live world.

### Layer 4: Predictive-Affective World-Model Mind — PAWM (`brain.hpp`)
Every creature runs the **same unified neural/cognitive engine**, differentiated purely by genomic morphology and neuroanatomy:
1. **Label-Free 16D Sensory Encoding:** `[R, G, B, glow, size, motion, sharpness, hardness, scent_sweet, scent_protein, scent_smoke, scent_social, apparent_temp, fluidity, posture, rel_size]`.
2. **Adaptive Sensory Prototypes (up to 64 in humans, 32 in dogs/cats, 16 in herbivores):**
   - Online clustering via RBF/cosine distance + prediction-error-triggered prototype splitting (perceptual differentiation when two visually similar objects yield opposite biological outcomes, e.g., sweet red berry vs toxic red berry).
3. **Rescorla-Wagner / TD Causal World Model:**
   - Learns $\Delta \hat{\mathbf{h}}(p, a)$ across 6 outcome channels (`hydration`, `energy`, `warmth`, `integrity_pain`, `oxytocin`, `arousal`) plus epistemic uncertainty $1 - \text{conf}(p,a)$, AND learned **Causal Transformation Links** $(p_1, a, p_2) \to p_{\text{out}}$ (e.g., rubbing dry fiber produces warm ember; heating raw meat turns it into nutritious cooked meat).
4. **Affective Mindset & Episodic Memory:**
   - Lifetime personality mindset (`curiosity`, `prosociality`, `caution`, `aggression`, `dominance`, `norm_conformity`, `hoarding`) shifts plastically via endocrine history (chronic cortisol breeds caution/aggression/hoarding; abundant oxytocin & serotonin breed trust/prosociality).
   - Individual **Social Valence Map** stores learned trust, fear, affection, and dominance toward specific individual IDs (including cross-species! A wolf fed by a human develops oxytocin loyalty; an abused wolf develops targeted fear/aggression).
5. **Observational Mirror Learning & Emergent Social Norms:**
   - Observing actor $B$ perform $(p, a)$ and witnessing $B$'s outcome updates observer $A$'s causal model weighted by $A$'s trust/admiration toward $B$.
   - Witnessing peers emit affiliative vs hostile/punitive feedback toward $(p, a)$ builds `social_approval[p, a]`. Because nothing is hard-coded, societies can normalize clothing or nudity, peaceful sharing or raiding, strict pair-bonding or fluid mating, or extreme survival behaviors independently.
6. **Emergent Protolanguage (Human Prefrontal Cortex):**
   - High-dimensional continuous 8D vocal-acoustic vectors bind via Hebbian co-occurrence to active sensory prototypes and actions (`vocal_proto_map`), enabling tribes to converge on arbitrary shared spoken symbols for warnings, resources, individuals, and tool techniques.
7. **Multi-Step Mental Planning:**
   - Depth scales with `planning_horizon` (`1` for deer, `2` for dogs/cats, `4` for humans), chaining learned transformation links backward/forward from current homeostatic deficits without pre-programmed goal trees.

---

## 4. Initial Universe Configuration ("Starting Point A")

- **Human Starting Point A:** Small founder band of anatomically & cognitively capable early hominins (8 adults: 4 female, 4 male) placed in a temperate river valley with **zero cultural or world knowledge** (empty causal tables, zero language, no clothing, no tools).
- **Initial Environment ("Everything"):** Full multi-biome terrain (river valley, lake, woods, meadow, rocky flint ridge, cold northern slope), active hydrology & day/night weather, diverse edible & toxic flora, mineral deposits, plus co-evolving fauna: wild canid pack (wolves/protodogs), wild felids (cats), prey herbivores (deer/grazers), and small agile prey.
- **Time:** Continuous physical integration (`dt = 0.1 s`) with continuous ecological/diurnal/biological ODEs.
