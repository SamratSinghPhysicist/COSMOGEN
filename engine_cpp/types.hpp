#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace cosmogen {

constexpr float WORLD_SIZE = 1200.0f;      // 1200m x 1200m continuous space
constexpr int   GRID_N     = 128;          // 128 x 128 continuous environmental field
constexpr float CELL_SIZE  = WORLD_SIZE / static_cast<float>(GRID_N); // 9.375 m
constexpr float PI         = 3.14159265358979323846f;

constexpr int SENSORY_DIM     = 16;
constexpr int VOCAL_DIM       = 8;
constexpr int NUM_ACTIONS     = 12;
constexpr int OUTCOME_DIM     = 6;
constexpr int MAX_PROTOS      = 64;
constexpr int MAX_TRANSITIONS = 48;
constexpr int MAX_EPISODES    = 64;
constexpr int MAX_SOCIAL      = 48;
constexpr int NUM_GENES       = 32;

// Motor primitives (purely physical/embodied — no scripted cultural or crafting verbs)
enum ActionId : int {
    ACT_IDLE_REST    = 0,
    ACT_APPROACH     = 1,
    ACT_FLEE         = 2,
    ACT_EXPLORE      = 3,
    ACT_GRASP        = 4,
    ACT_DROP         = 5,
    ACT_INGEST       = 6,
    ACT_STRIKE       = 7,
    ACT_WORK_RUB     = 8,
    ACT_DRAPE        = 9,
    ACT_SOCIAL_GROOM = 10,
    ACT_MATE         = 11
};

// Outcome channels mapped to homeostatic & affective changes
enum OutcomeIdx : int {
    OUT_HYDRATION = 0,
    OUT_ENERGY    = 1,
    OUT_WARMTH    = 2,
    OUT_INTEGRITY = 3, // positive = relief/heal, negative = pain/toxin
    OUT_OXYTOCIN  = 4,
    OUT_AROUSAL   = 5
};

// Species archetype tag ONLY for initial seed anatomy & external UI rendering (never fed to Brain!)
enum SpeciesTag : uint8_t {
    SP_HUMAN     = 0,
    SP_CANID     = 1,
    SP_FELID     = 2,
    SP_HERBIVORE = 3,
    SP_SMALLPREY = 4
};

enum LifeStage : uint8_t {
    STAGE_INFANT   = 0,
    STAGE_JUVENILE = 1,
    STAGE_ADULT    = 2,
    STAGE_ELDER    = 3
};

// Optional observer-only origin tag (NEVER read by creature sensory or cognitive code)
enum MatterOriginTag : uint8_t {
    MAT_STONE_FLINT   = 0,
    MAT_STONE_RIVER   = 1,
    MAT_CLAY          = 2,
    MAT_ORE           = 3,
    MAT_WOOD_BRANCH   = 4,
    MAT_FIBER_VINE    = 5,
    MAT_FRUIT_BERRY   = 6,
    MAT_TUBER         = 7,
    MAT_NUT_SEED      = 8,
    MAT_FUNGUS_TOXIC  = 9,
    MAT_LEAF_BROAD    = 10,
    MAT_HERB_MEDICINE = 11,
    MAT_CARCASS       = 12,
    MAT_MEAT          = 13,
    MAT_HIDE_PELT     = 14,
    MAT_SINEW         = 15,
    MAT_BONE          = 16,
    MAT_ASH_CHARCOAL  = 17,
    MAT_COMPOSITE     = 18,
    MAT_CERAMIC       = 19,
    MAT_METAL         = 20
};

inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float sqrf(float x) { return x * x; }

// Fast deterministic xorshift64* PRNG
struct FastRng {
    uint64_t state;
    explicit FastRng(uint64_t seed = 0x9E3779B97F4A7C15ULL)
        : state(seed ? seed : 0x9E3779B97F4A7C15ULL) {}

    inline uint64_t next_u64() {
        uint64_t x = state;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        state = x;
        return x * 0x2545F4914F6CDD1DULL;
    }

    inline float uniform01() {
        return static_cast<float>(next_u64() >> 40) * (1.0f / 16777216.0f);
    }

    inline float range(float lo, float hi) {
        return lo + (hi - lo) * uniform01();
    }

    inline float normal(float mean = 0.0f, float stddev = 1.0f) {
        float u1 = std::max(1e-6f, uniform01());
        float u2 = uniform01();
        float z = std::sqrt(-2.0f * std::log(u1)) * std::cos(2.0f * PI * u2);
        return mean + stddev * z;
    }
};

// Continuous Terrain & Microclimate Grid Cell
struct WorldCell {
    float elevation       = 10.0f;  // meters above sea datum (0..100m)
    float water_depth     = 0.0f;   // surface liquid water depth (m)
    float water_flow      = 0.0f;   // flow speed (reduces pathogens)
    float soil_moisture   = 0.3f;   // 0..1
    float temperature_k   = 293.15f;// ambient temperature in Kelvin
    float sunlight        = 1.0f;   // 0..1 local solar intensity
    float nutrients       = 0.5f;   // 0..1 organic soil fertility
    float vegetation      = 0.5f;   // 0..1 grass/groundcover biomass
    float water_pathogen  = 0.05f;  // 0..1 microbial contamination of standing water
    // 4-channel diffusing chemical scent field
    float scent[4]        = {0.0f, 0.0f, 0.0f, 0.0f};
};

// Chemical composition vector (fractions ~ 0..1, continuous matter chemistry)
struct ChemicalComp {
    float water          = 0.0f;
    float cellulose      = 0.0f;
    float carbohydrate   = 0.0f;
    float protein        = 0.0f;
    float lipid          = 0.0f;
    float silicate       = 0.0f;
    float metal          = 0.0f;
    float alkaloid_toxin = 0.0f;
    float medicinal      = 0.0f;
    float pathogen_load  = 0.0f;
};

// Unified Physical Matter Entity (no hardcoded crafting recipes or semantic brain tags)
struct Matter {
    uint32_t id              = 0;
    bool     alive           = true;
    float    x               = 0.0f;
    float    y               = 0.0f;
    float    vx              = 0.0f;
    float    vy              = 0.0f;
    float    mass            = 1.0f;    // kg
    float    radius          = 0.3f;    // meters
    float    temperature_k   = 293.15f; // Kelvin

    // Continuous mechanical & thermal properties
    float    hardness        = 0.2f;    // 0..1
    float    brittleness     = 0.1f;    // 0..1 (fracture tendency -> sharp edges)
    float    sharpness       = 0.05f;   // 0..1 (edge acuity -> puncture pressure)
    float    length_reach    = 0.25f;   // meters (lever length)
    float    flexibility     = 0.1f;    // 0..1 (binding/cordage/draping)
    float    insulation      = 0.1f;    // 0..1 (thermal barrier)
    float    moisture        = 0.2f;    // 0..1
    float    fuel_energy     = 0.0f;    // kJ remaining combustible energy
    float    burn_rate       = 0.0f;    // 0..1 active oxidation intensity
    float    ignition_temp_k = 520.0f;  // Kelvin
    float    integrity       = 1.0f;    // 0..1 structural soundness
    float    decay           = 0.0f;    // 0..1 biological spoilage
    float    cooked_fraction = 0.0f;    // 0..1 thermal denaturation progress
    float    nutrition_left  = 1.0f;    // 0..1 remaining consumable fraction

    // Visual appearance (raw reflectance RGB + luminescence)
    float    color_r         = 0.5f;
    float    color_g         = 0.5f;
    float    color_b         = 0.5f;
    float    glow            = 0.0f;

    // Ownership/containment state (-1 = free on ground)
    int32_t  held_by_id      = -1;
    int32_t  worn_by_id      = -1;
    bool     is_composite    = false;
    uint16_t part_count      = 1;
    float    age_sec         = 0.0f;

    ChemicalComp chem;

    // Observer-only telemetry origin (STRICTLY unused by Creature Brain)
    MatterOriginTag origin_tag = MAT_STONE_RIVER;
};

// 32-gene continuous evolvable diploid-recombined Genome
struct Genome {
    // Morphology (0..7)
    float adult_mass          = 65.0f;  // kg
    float limb_length         = 0.9f;   // m (stride/reach factor)
    float move_speed_gene     = 3.8f;   // m/s peak sprint factor
    float jaw_force           = 0.35f;  // bite strength
    float claw_sharpness      = 0.10f;  // natural weapon sharpness
    float fur_insulation      = 0.15f;  // body hair/fur thermal barrier
    float skin_melanin        = 0.55f;  // UV/heat vs vitamin synthesis
    float hand_dexterity      = 0.95f;  // fine manipulation / binding capability

    // Metabolism & Gut Enzymes (8..15)
    float basal_metabolic     = 1.0f;   // multiplier
    float amylase_gut         = 0.7f;   // carbohydrate/tuber digestion efficiency
    float protease_gut        = 0.65f;  // protein/meat digestion efficiency
    float cellulase_gut       = 0.15f;  // raw fiber/leaf digestion efficiency
    float toxin_resistance    = 0.45f;  // liver detoxification rate
    float cold_tolerance      = 0.50f;  // metabolic thermogenesis efficiency
    float fat_storage_eff     = 0.65f;  // adipose efficiency
    float immune_strength     = 0.60f;  // pathogen clearance

    // Sensory Organs (16..21)
    float vision_range        = 34.0f;  // meters
    float vision_fov_cos      = -0.2f;  // cos(half_fov): -0.2 ~ 203 deg, -0.7 ~ 270 deg
    float motion_gain         = 0.6f;   // velocity salience (high in cats)
    float low_light_gain      = 0.35f;  // night vision (high in cats/dogs)
    float olfaction_gain      = 0.45f;  // scent cortex weight & range (huge in dogs)
    float hearing_gain        = 0.60f;  // audio & vocal reception

    // Neuroanatomy & Temperament Priors (22..31)
    float cortex_capacity     = 64.0f;  // active prototype slots (16..64)
    float planning_horizon    = 4.0f;   // mental simulation depth (1..4)
    float plasticity_rate     = 0.32f;  // learning rate
    float imitation_gain      = 0.78f;  // observational mirror-neuron learning weight
    float vocal_bandwidth     = 0.95f;  // protolanguage capacity (high in humans)
    float curiosity_drive     = 0.65f;  // intrinsic epistemic exploration
    float cortisol_reactivity = 0.45f;  // threat/stress sensitivity
    float oxytocin_gain       = 0.75f;  // bonding & prosociality sensitivity
    float dominance_bias      = 0.45f;  // assertiveness prior
    float norm_sensitivity    = 0.72f;  // sensitivity to peer approval/punishment
};

struct Physiology {
    float hydration       = 0.85f;   // 0..1 (0 = fatal dehydration)
    float glucose         = 0.75f;   // 0..1 immediate blood energy
    float adipose_fat     = 0.55f;   // 0..1 long-term energy reserve
    float muscle_mass     = 0.70f;   // 0..1 physical strength capacity
    float core_temp_k     = 310.15f; // ~37 C optimal homeothermic target
    float stamina         = 0.90f;   // 0..1 aerobic reserve
    float integrity       = 1.00f;   // 0..1 structural tissue integrity
    float blood_volume    = 1.00f;   // 0..1
    float bleeding_rate   = 0.00f;   // 0..1 active hemorrhage
    float toxin_load      = 0.00f;   // 0..1
    float pathogen_load   = 0.00f;   // 0..1

    // Endocrine / Neurochemical Modulators (0..1)
    float dopamine        = 0.50f;
    float serotonin       = 0.55f;
    float cortisol        = 0.15f;
    float oxytocin        = 0.40f;
    float repro_hormone   = 0.50f;

    // Reproduction & Life Cycle
    bool     is_female          = false;
    bool     is_pregnant        = false;
    float    gestation_progress = 0.0f; // 0..1
    float    gestation_duration = 540.0f; // simulated seconds (~3 world days)
    float    lactation_reserve  = 0.0f; // 0..1 milk supply after birth
    float    age_sec            = 0.0f;
    float    maturation_age     = 360.0f; // ~2 world days to adulthood
    float    lifespan_sec       = 3600.0f; // ~20 world days natural lifespan
    LifeStage stage             = STAGE_ADULT;
    uint32_t mate_father_id     = 0;
    Genome   embryo_genome;
    bool     has_embryo         = false;
};

struct SensoryProto {
    bool  active = false;
    float features[SENSORY_DIM] = {};
    float expected_delta[NUM_ACTIONS][OUTCOME_DIM] = {};
    float confidence[NUM_ACTIONS] = {};
    float social_approval[NUM_ACTIONS] = {};
    float vocal_symbol[VOCAL_DIM] = {};
    float vocal_strength = 0.0f;
    float usage_score = 0.0f;
    uint32_t last_seen_tick = 0;
};

struct CausalTransition {
    bool     active    = false;
    uint16_t src_proto = 0;
    uint8_t  action    = 0;
    uint16_t aux_proto = 0; // optional held/tool/partner prototype (0xFFFF = none)
    uint16_t dst_proto = 0;
    float    confidence = 0.0f;
};

struct EpisodicMemory {
    bool     valid       = false;
    float    time_sec    = 0.0f;
    float    x           = 0.0f;
    float    y           = 0.0f;
    uint16_t proto_idx   = 0;
    uint8_t  action      = 0;
    int32_t  other_id    = -1;
    float    valence     = 0.0f; // -1..+1 emotional sign
    float    salience    = 0.0f; // 0..1 importance
    float    outcome[OUTCOME_DIM] = {};
};

struct SocialEdge {
    bool     active     = false;
    uint32_t target_id  = 0;
    float    scent_sig[4] = {};
    float    trust      = 0.0f; // -1 (enemy/betrayer) .. +1 (deeply trusted)
    float    fear       = 0.0f; // 0..1
    float    affection  = 0.0f; // 0..1 bonding/attachment
    float    dominance  = 0.0f; // -1 (submissive to them) .. +1 (dominant over them)
    float    familiarity = 0.0f;
    uint32_t last_seen_tick = 0;
};

struct Mindset {
    float curiosity    = 0.55f;
    float prosociality = 0.55f;
    float caution      = 0.35f;
    float aggression   = 0.25f;
    float dominance    = 0.45f;
    float norm_respect = 0.55f;
    float hoarding     = 0.25f;
};

struct CognitiveState {
    int   num_active_protos = 0;
    int   episode_head      = 0;
    std::array<SensoryProto, MAX_PROTOS>       protos{};
    std::array<CausalTransition, MAX_TRANSITIONS> transitions{};
    std::array<EpisodicMemory, MAX_EPISODES>   episodes{};
    std::array<SocialEdge, MAX_SOCIAL>         social{};
    Mindset mindset{};

    // Active execution & motor state
    uint8_t  current_action    = ACT_EXPLORE;
    uint8_t  planned_action    = ACT_EXPLORE;
    uint8_t  plan_depth        = 0;
    uint16_t focus_proto       = 0;
    int32_t  focus_matter_id   = -1;
    int32_t  focus_creature_id = -1;
    float    focus_x           = 0.0f;
    float    focus_y           = 0.0f;
    float    action_timer      = 0.0f;
    float    decision_cooldown = 0.0f;
    bool     in_contact        = false;
    uint8_t  contact_subkind   = 0; // 0=default, 1=drinking_water, 2=eating_matter, 3=nursing
    float    action_pulse      = 0.0f;

    // Pending outcome attribution window (for Rescorla-Wagner credit assignment)
    bool     pending_outcome     = false;
    uint16_t pending_proto       = 0;
    uint8_t  pending_action      = 0;
    uint16_t pending_aux_proto   = 0xFFFF;
    int32_t  pending_other_id    = -1;
    float    pending_timer       = 0.0f;
    float    baseline_hydration  = 0.0f;
    float    baseline_energy     = 0.0f;
    float    baseline_warmth     = 0.0f;
    float    baseline_integrity  = 0.0f;
    float    baseline_oxytocin   = 0.0f;

    // Active vocalization output
    bool  is_vocalizing            = false;
    float vocal_timer              = 0.0f;
    float vocal_out[VOCAL_DIM]     = {};
    float vocal_intensity          = 0.0f;
    uint16_t vocal_topic_proto     = 0;
};

struct Creature {
    uint32_t id             = 0;
    bool     alive          = true;
    uint32_t parent_a_id    = 0;
    uint32_t parent_b_id    = 0;
    uint16_t generation     = 0;

    float x                 = 0.0f;
    float y                 = 0.0f;
    float vx                = 0.0f;
    float vy                = 0.0f;
    float heading           = 0.0f; // radians
    float radius            = 0.45f;
    float body_mass         = 65.0f;
    float social_pheromone[4] = {}; // unique volatile signature

    int32_t held_left_id    = -1;
    int32_t held_right_id   = -1; // only creatures with hand_dexterity > 0.65 can hold two
    int32_t worn_cover_id   = -1; // draped hide/leaf/cover

    // Stats / lifetime emergent tracking (observer telemetry)
    uint32_t offspring_count = 0;
    uint32_t discoveries_made = 0;
    float    last_pain_event  = 0.0f;
    float    last_reward_event = 0.0f;

    Genome         genome;
    Physiology     phys;
    CognitiveState brain;

    // Observer-only species tag (NEVER read inside Brain or Sensory extraction!)
    SpeciesTag species_tag = SP_HUMAN;
};

struct WorldConfig {
    uint64_t seed             = 42;
    float    day_length_sec   = 180.0f; // 3 min per full day/night cycle
    float    year_days        = 40.0f;  // 40 days per full seasonal cycle
    int      initial_humans   = 8;      // Starting point A: founder band
    int      initial_canids   = 8;
    int      initial_felids   = 6;
    int      initial_herbivores = 18;
    int      initial_smallprey  = 16;
    float    mutation_rate    = 0.12f;
    float    mutation_scale   = 0.07f;
    float    ambient_temp_bias_k = 0.0f; // allows testing cold vs tropical evolutionary pressures
};

struct EmergentEvents {
    uint32_t total_births             = 0;
    uint32_t total_deaths             = 0;
    uint32_t water_discoveries        = 0;
    uint32_t nutrition_discoveries    = 0;
    uint32_t toxin_aversions          = 0;
    uint32_t stone_fractures          = 0;
    uint32_t composite_bindings       = 0;
    uint32_t fires_ignited            = 0;
    uint32_t cooked_ingestions        = 0;
    uint32_t coverings_draped         = 0;
    uint32_t social_sharings          = 0;
    uint32_t violent_strikes          = 0;
    uint32_t vocal_imitations         = 0;
    uint32_t cross_species_bonds      = 0;
    uint32_t max_generation           = 0;
};

} // namespace cosmogen
