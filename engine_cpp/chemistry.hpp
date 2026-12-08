#pragma once

#include "types.hpp"
#include "terrain.hpp"
#include <vector>

namespace cosmogen {

struct IngestionResult {
    float hydration_gain  = 0.0f;
    float glucose_gain    = 0.0f;
    float fat_gain        = 0.0f;
    float protein_gain    = 0.0f;
    float toxin_added     = 0.0f;
    float pathogen_added  = 0.0f;
    float medicinal_heal  = 0.0f;
    float warmth_delta    = 0.0f;
    float discomfort_pain = 0.0f;
    bool  was_cooked      = false;
};

namespace chem {

inline Matter make_matter_base(uint32_t id, float x, float y, FastRng& rng) {
    Matter m;
    m.id = id;
    m.x = clampf(x, 2.0f, WORLD_SIZE - 2.0f);
    m.y = clampf(y, 2.0f, WORLD_SIZE - 2.0f);
    m.temperature_k = 290.0f + rng.range(-2.0f, 2.0f);
    return m;
}

inline Matter make_flint(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_STONE_FLINT;
    m.mass = rng.range(0.6f, 2.2f);
    m.radius = 0.25f;
    m.hardness = 0.88f;
    m.brittleness = 0.84f;
    m.sharpness = rng.range(0.14f, 0.28f);
    m.length_reach = 0.22f;
    m.flexibility = 0.02f;
    m.insulation = 0.05f;
    m.moisture = 0.02f;
    m.chem.silicate = 0.95f;
    m.color_r = 0.32f; m.color_g = 0.34f; m.color_b = 0.38f;
    return m;
}

inline Matter make_river_stone(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_STONE_RIVER;
    m.mass = rng.range(0.8f, 3.0f);
    m.radius = 0.28f;
    m.hardness = 0.84f;
    m.brittleness = 0.32f;
    m.sharpness = 0.08f;
    m.length_reach = 0.24f;
    m.flexibility = 0.01f;
    m.insulation = 0.06f;
    m.moisture = 0.03f;
    m.chem.silicate = 0.96f;
    m.color_r = 0.48f; m.color_g = 0.47f; m.color_b = 0.45f;
    return m;
}

inline Matter make_clay(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_CLAY;
    m.mass = rng.range(1.0f, 2.5f);
    m.radius = 0.28f;
    m.hardness = 0.15f;
    m.brittleness = 0.05f;
    m.sharpness = 0.02f;
    m.flexibility = 0.68f;
    m.insulation = 0.25f;
    m.moisture = 0.42f;
    m.chem.silicate = 0.58f;
    m.chem.water = 0.40f;
    m.color_r = 0.56f; m.color_g = 0.40f; m.color_b = 0.30f;
    return m;
}

inline Matter make_ore(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_ORE;
    m.mass = rng.range(1.5f, 3.5f);
    m.radius = 0.27f;
    m.hardness = 0.86f;
    m.brittleness = 0.28f;
    m.sharpness = 0.10f;
    m.length_reach = 0.22f;
    m.flexibility = 0.01f;
    m.moisture = 0.02f;
    m.chem.silicate = 0.42f;
    m.chem.metal = 0.58f;
    m.color_r = 0.46f; m.color_g = 0.28f; m.color_b = 0.22f;
    return m;
}

inline Matter make_branch(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_WOOD_BRANCH;
    m.mass = rng.range(0.7f, 2.0f);
    m.radius = 0.32f;
    m.hardness = 0.56f;
    m.brittleness = 0.18f;
    m.sharpness = 0.12f;
    m.length_reach = rng.range(1.05f, 1.55f);
    m.flexibility = 0.18f;
    m.insulation = 0.32f;
    m.moisture = rng.range(0.08f, 0.26f);
    m.fuel_energy = 160.0f * m.mass;
    m.ignition_temp_k = 505.0f;
    m.chem.cellulose = 0.84f;
    m.chem.water = m.moisture;
    m.color_r = 0.45f; m.color_g = 0.30f; m.color_b = 0.18f;
    return m;
}

inline Matter make_fiber(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_FIBER_VINE;
    m.mass = rng.range(0.25f, 0.7f);
    m.radius = 0.24f;
    m.hardness = 0.14f;
    m.brittleness = 0.04f;
    m.sharpness = 0.02f;
    m.length_reach = 0.75f;
    m.flexibility = 0.88f;
    m.insulation = 0.44f;
    m.moisture = rng.range(0.10f, 0.25f);
    m.fuel_energy = 110.0f * m.mass;
    m.ignition_temp_k = 475.0f;
    m.chem.cellulose = 0.78f;
    m.chem.water = m.moisture;
    m.color_r = 0.54f; m.color_g = 0.56f; m.color_b = 0.28f;
    return m;
}

inline Matter make_berry(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_FRUIT_BERRY;
    m.mass = rng.range(0.25f, 0.55f);
    m.radius = 0.22f;
    m.hardness = 0.06f;
    m.brittleness = 0.02f;
    m.sharpness = 0.0f;
    m.length_reach = 0.15f;
    m.flexibility = 0.20f;
    m.moisture = 0.62f;
    m.chem.water = 0.58f;
    m.chem.carbohydrate = 0.36f;
    m.chem.protein = 0.04f;
    m.color_r = 0.86f; m.color_g = 0.16f; m.color_b = 0.24f;
    return m;
}

inline Matter make_tuber(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_TUBER;
    m.mass = rng.range(0.45f, 1.0f);
    m.radius = 0.24f;
    m.hardness = 0.32f;
    m.brittleness = 0.12f;
    m.sharpness = 0.02f;
    m.length_reach = 0.20f;
    m.moisture = 0.38f;
    m.chem.water = 0.36f;
    m.chem.carbohydrate = 0.50f;
    m.chem.protein = 0.08f;
    m.chem.alkaloid_toxin = 0.12f; // mild raw toxin, neutralized by cooking
    m.color_r = 0.62f; m.color_g = 0.44f; m.color_b = 0.26f;
    return m;
}

inline Matter make_nut(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_NUT_SEED;
    m.mass = rng.range(0.20f, 0.45f);
    m.radius = 0.18f;
    m.hardness = 0.66f; // hard shell until cracked!
    m.brittleness = 0.60f;
    m.sharpness = 0.04f;
    m.moisture = 0.08f;
    m.fuel_energy = 70.0f * m.mass;
    m.chem.lipid = 0.44f;
    m.chem.protein = 0.24f;
    m.chem.carbohydrate = 0.20f;
    m.chem.cellulose = 0.10f;
    m.color_r = 0.50f; m.color_g = 0.34f; m.color_b = 0.16f;
    return m;
}

inline Matter make_toxic_fungus(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_FUNGUS_TOXIC;
    m.mass = rng.range(0.15f, 0.35f);
    m.radius = 0.20f;
    m.hardness = 0.08f;
    m.moisture = 0.55f;
    m.chem.water = 0.50f;
    m.chem.carbohydrate = 0.10f;
    m.chem.alkaloid_toxin = 0.72f;
    m.color_r = 0.88f; m.color_g = 0.84f; m.color_b = 0.68f; // distinct pale cream cap
    return m;
}

inline Matter make_broad_leaf(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_LEAF_BROAD;
    m.mass = rng.range(0.25f, 0.6f);
    m.radius = 0.30f;
    m.hardness = 0.08f;
    m.flexibility = 0.80f;
    m.insulation = 0.54f;
    m.moisture = 0.30f;
    m.fuel_energy = 80.0f * m.mass;
    m.ignition_temp_k = 470.0f;
    m.chem.cellulose = 0.64f;
    m.chem.water = 0.28f;
    m.chem.carbohydrate = 0.06f;
    m.color_r = 0.20f; m.color_g = 0.60f; m.color_b = 0.22f;
    return m;
}

inline Matter make_medicinal_herb(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_HERB_MEDICINE;
    m.mass = rng.range(0.15f, 0.35f);
    m.radius = 0.20f;
    m.hardness = 0.08f;
    m.flexibility = 0.60f;
    m.moisture = 0.35f;
    m.chem.cellulose = 0.44f;
    m.chem.carbohydrate = 0.12f;
    m.chem.medicinal = 0.78f;
    m.color_r = 0.26f; m.color_g = 0.72f; m.color_b = 0.56f; // distinct mint-teal leaf
    return m;
}

inline Matter make_carcass(uint32_t id, float x, float y, float body_mass, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_CARCASS;
    m.mass = std::max(2.0f, body_mass * 0.75f);
    m.radius = clampf(0.28f + 0.005f * m.mass, 0.28f, 0.65f);
    m.hardness = 0.22f;
    m.flexibility = 0.45f;
    m.insulation = 0.65f;
    m.moisture = 0.58f;
    m.chem.water = 0.52f;
    m.chem.protein = 0.28f;
    m.chem.lipid = 0.16f;
    m.chem.pathogen_load = 0.14f;
    m.color_r = 0.64f; m.color_g = 0.22f; m.color_b = 0.20f;
    return m;
}

inline Matter make_meat(uint32_t id, float x, float y, float mass_kg, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_MEAT;
    m.mass = clampf(mass_kg, 0.4f, 4.0f);
    m.radius = 0.24f;
    m.hardness = 0.12f;
    m.flexibility = 0.35f;
    m.moisture = 0.60f;
    m.fuel_energy = 25.0f;
    m.chem.water = 0.54f;
    m.chem.protein = 0.30f;
    m.chem.lipid = 0.14f;
    m.chem.pathogen_load = 0.12f;
    m.color_r = 0.78f; m.color_g = 0.22f; m.color_b = 0.22f;
    return m;
}

inline Matter make_hide_pelt(uint32_t id, float x, float y, float mass_kg, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_HIDE_PELT;
    m.mass = clampf(mass_kg, 0.6f, 3.0f);
    m.radius = 0.32f;
    m.hardness = 0.20f;
    m.flexibility = 0.88f;
    m.insulation = 0.90f; // high real-world thermal insulation
    m.moisture = 0.20f;
    m.fuel_energy = 70.0f;
    m.chem.protein = 0.35f;
    m.chem.cellulose = 0.45f;
    m.color_r = 0.58f; m.color_g = 0.42f; m.color_b = 0.26f;
    return m;
}

inline Matter make_sinew(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_SINEW;
    m.mass = 0.25f;
    m.radius = 0.20f;
    m.hardness = 0.18f;
    m.flexibility = 0.94f;
    m.length_reach = 0.65f;
    m.insulation = 0.25f;
    m.moisture = 0.15f;
    m.chem.protein = 0.60f;
    m.chem.cellulose = 0.20f;
    m.color_r = 0.82f; m.color_g = 0.74f; m.color_b = 0.60f;
    return m;
}

inline Matter make_bone(uint32_t id, float x, float y, FastRng& rng) {
    Matter m = make_matter_base(id, x, y, rng);
    m.origin_tag = MAT_BONE;
    m.mass = rng.range(0.4f, 1.2f);
    m.radius = 0.24f;
    m.hardness = 0.72f;
    m.brittleness = 0.28f;
    m.sharpness = 0.22f;
    m.length_reach = 0.62f;
    m.flexibility = 0.05f;
    m.moisture = 0.05f;
    m.chem.silicate = 0.58f;
    m.chem.protein = 0.32f;
    m.color_r = 0.88f; m.color_g = 0.85f; m.color_b = 0.76f;
    return m;
}

// Compute digestive biochemical effect based strictly on Matter chemistry + Consumer gut enzymes
inline IngestionResult evaluate_ingestion(const Matter& m, const Genome& g, float bite_frac) {
    IngestionResult res;
    const ChemicalComp& c = m.chem;
    float edible_frac = clampf(m.nutrition_left, 0.0f, 1.0f) * bite_frac;

    // Hard shells (e.g. uncracked nuts) severely block extraction until physically cracked!
    float shell_barrier = (m.hardness > 0.45f) ? clampf(1.0f - (m.hardness - 0.45f) * 1.7f, 0.10f, 1.0f) : 1.0f;

    // Cooking thermally denatures starches/proteins -> higher digestive bioavailability
    float cook_bioavail = 1.0f + 0.65f * m.cooked_fraction;

    res.hydration_gain = c.water * edible_frac * 0.42f * shell_barrier;
    res.glucose_gain   = (c.carbohydrate * g.amylase_gut + c.cellulose * g.cellulase_gut * 0.5f)
                       * edible_frac * 0.55f * cook_bioavail * shell_barrier;
    res.fat_gain       = c.lipid * (0.4f + 0.6f * g.protease_gut) * edible_frac * 0.62f * shell_barrier;
    res.protein_gain   = c.protein * g.protease_gut * edible_frac * 0.45f * cook_bioavail * shell_barrier;

    // Spoilage & toxins
    float decay_pathogens = m.decay * 0.45f;
    float eff_toxin = c.alkaloid_toxin * (1.0f - 0.75f * m.cooked_fraction) * (1.0f - 0.45f * g.toxin_resistance);
    float eff_path  = (c.pathogen_load + decay_pathogens) * (1.0f - 0.90f * m.cooked_fraction);

    res.toxin_added    = std::max(0.0f, eff_toxin) * bite_frac * 0.65f;
    res.pathogen_added = std::max(0.0f, eff_path)  * bite_frac * 0.55f;
    res.medicinal_heal = c.medicinal * edible_frac * 0.45f;

    // Warm food slightly warms core; burning hot food scalds!
    if (m.temperature_k > 345.0f) {
        res.discomfort_pain += (m.temperature_k - 345.0f) * 0.008f;
    } else if (m.temperature_k > 305.0f) {
        res.warmth_delta = 0.12f;
    }

    // Eating pure silicate/metal stones or rigid wood causes physical mouth/gut discomfort
    float indigestible = c.silicate + c.metal;
    if (indigestible > 0.40f || (m.hardness > 0.72f && c.lipid < 0.1f)) {
        res.discomfort_pain += 0.18f * indigestible + 0.10f;
    }
    res.discomfort_pain += res.toxin_added * 0.75f + res.pathogen_added * 0.35f;
    res.was_cooked = (m.cooked_fraction > 0.35f);
    return res;
}

// Step physical thermodynamics, combustion, thermal chemistry, and decay
inline void step_matter_physics(
    Matter& m,
    EnvironmentField& env,
    float dt,
    FastRng& rng,
    EmergentEvents& events
) {
    if (!m.alive) return;
    (void)rng;
    m.age_sec += dt;

    // Friction damping on ground
    if (m.held_by_id < 0 && m.worn_by_id < 0) {
        m.x = clampf(m.x + m.vx * dt, 2.0f, WORLD_SIZE - 2.0f);
        m.y = clampf(m.y + m.vy * dt, 2.0f, WORLD_SIZE - 2.0f);
        float damp = std::exp(-5.0f * dt);
        m.vx *= damp;
        m.vy *= damp;
    }

    WorldCell& cell = env.cell_at(m.x, m.y);
    float ambient_k = cell.temperature_k;

    // Submerged in water: rapidly cools and quenches fire
    if (cell.water_depth > 0.18f && m.held_by_id < 0 && m.worn_by_id < 0) {
        m.moisture = std::min(1.0f, m.moisture + 0.25f * dt);
        m.burn_rate = 0.0f;
        m.temperature_k = lerpf(m.temperature_k, ambient_k, std::min(1.0f, 0.8f * dt));
    } else {
        // Evaporation dries wet materials when warm
        float dry_rate = std::max(0.0f, (m.temperature_k - 288.0f) / 100.0f) * 0.015f * dt;
        m.moisture = std::max(0.0f, m.moisture - dry_rate);
    }

    // Combustion state machine (purely thermodynamic)
    if (m.burn_rate > 0.01f) {
        if (m.fuel_energy <= 0.1f || m.moisture > 0.65f) {
            m.burn_rate = 0.0f;
            m.glow = 0.0f;
        } else {
            float consumed = (2.8f + 3.5f * m.burn_rate) * dt;
            m.fuel_energy = std::max(0.0f, m.fuel_energy - consumed);
            float target_flame_k = 860.0f + 180.0f * m.burn_rate;
            m.temperature_k = lerpf(m.temperature_k, target_flame_k, std::min(1.0f, 0.9f * dt));
            m.glow = clampf(0.65f + 0.35f * std::sin(m.age_sec * 12.0f), 0.35f, 1.0f);
            // Radiate heat & smoke into environment
            env.add_heat(m.x, m.y, 18.0f * m.burn_rate * dt);
            env.add_scent(m.x, m.y, 2, 0.85f * m.burn_rate * dt);
            // Gradually char appearance
            m.color_r = lerpf(m.color_r, 0.18f, 0.02f * dt);
            m.color_g = lerpf(m.color_g, 0.14f, 0.02f * dt);
            m.color_b = lerpf(m.color_b, 0.12f, 0.02f * dt);
            if (m.fuel_energy <= 0.1f) {
                m.origin_tag = MAT_ASH_CHARCOAL;
                m.burn_rate = 0.0f;
                m.glow = 0.0f;
                m.integrity *= 0.45f;
            }
        }
    } else {
        m.glow = clampf((m.temperature_k - 520.0f) / 400.0f, 0.0f, 0.7f);
        // Spontaneous ignition when above ignition temperature and dry enough
        if (m.fuel_energy > 8.0f && m.moisture < 0.35f && m.temperature_k >= m.ignition_temp_k) {
            m.burn_rate = 0.75f;
            events.fires_ignited++;
        }
        // Newton cooling / heating toward ambient cell temperature
        float cool_coeff = (0.04f + 0.03f * (1.0f - m.insulation)) / std::max(0.25f, m.mass);
        m.temperature_k = lerpf(m.temperature_k, ambient_k, std::min(0.8f, cool_coeff * dt));
    }

    // Thermal Chemical Transformations (Cooking, Ceramic Sintering, Metal Reduction)
    if (m.temperature_k > 338.0f) {
        float heat_excess = clampf((m.temperature_k - 338.0f) / 140.0f, 0.0f, 1.5f);
        if (m.chem.protein > 0.05f || m.chem.carbohydrate > 0.15f) {
            m.cooked_fraction = std::min(1.0f, m.cooked_fraction + 0.08f * heat_excess * dt);
            m.chem.pathogen_load = std::max(0.0f, m.chem.pathogen_load - 0.12f * heat_excess * dt);
            m.chem.alkaloid_toxin = std::max(0.0f, m.chem.alkaloid_toxin - 0.06f * heat_excess * dt);
            m.decay = std::max(0.0f, m.decay - 0.05f * heat_excess * dt);
            if (m.cooked_fraction > 0.3f) {
                // Slightly browned cooked appearance
                m.color_r = lerpf(m.color_r, 0.56f, 0.05f * dt);
                m.color_g = lerpf(m.color_g, 0.34f, 0.05f * dt);
                m.color_b = lerpf(m.color_b, 0.18f, 0.05f * dt);
            }
        }
        // Ceramic sintering of clay
        if (m.origin_tag == MAT_CLAY && m.temperature_k > 410.0f) {
            m.moisture = std::max(0.0f, m.moisture - 0.12f * dt);
            m.hardness = std::min(0.80f, m.hardness + 0.06f * dt);
            m.flexibility = std::max(0.02f, m.flexibility - 0.08f * dt);
            if (m.hardness > 0.65f) m.origin_tag = MAT_CERAMIC;
        }
        // Metal reduction from ore at extreme temperature
        if (m.chem.metal > 0.35f && m.temperature_k > 780.0f) {
            m.hardness = std::min(0.95f, m.hardness + 0.03f * dt);
            m.brittleness = std::max(0.06f, m.brittleness - 0.04f * dt);
            if (m.hardness > 0.90f) m.origin_tag = MAT_METAL;
        }
    }

    // Chemical scent emissions into local field
    if (m.chem.carbohydrate > 0.25f && m.decay < 0.5f && m.nutrition_left > 0.1f) {
        env.add_scent(m.x, m.y, 0, 0.26f * dt); // sweet plant scent
    }
    if ((m.chem.protein > 0.15f || m.decay > 0.15f) && m.origin_tag != MAT_HIDE_PELT) {
        env.add_scent(m.x, m.y, 1, (0.20f + 0.45f * m.decay) * dt); // protein / decay scent
    }

    // Organic Spoilage & Decomposition -> Soil Nutrients
    bool is_animal_flesh = (m.chem.protein > 0.12f && m.origin_tag != MAT_HIDE_PELT && m.origin_tag != MAT_BONE);
    bool is_moist_fruit  = (m.chem.carbohydrate > 0.20f && m.chem.water > 0.25f);
    if ((is_animal_flesh || is_moist_fruit) && m.held_by_id < 0 && m.worn_by_id < 0) {
        float temp_factor = clampf((m.temperature_k - 270.0f) / 30.0f, 0.1f, 2.0f);
        float cook_preserve = 1.0f - 0.65f * m.cooked_fraction;
        float spoil_base = is_animal_flesh ? 0.00028f : 0.00008f;
        float spoil_rate = spoil_base * temp_factor * cook_preserve * dt;
        m.decay = std::min(1.0f, m.decay + spoil_rate);
        m.chem.pathogen_load = std::min(1.0f, m.chem.pathogen_load + spoil_rate * 0.8f);
        if (m.decay >= 0.99f || m.nutrition_left <= 0.02f) {
            cell.nutrients = std::min(1.0f, cell.nutrients + 0.08f);
            m.alive = false;
        }
    }
}

// Physical mechanical strike between held striker (optional) and target Matter
inline void apply_matter_strike(
    Matter* striker,
    Matter& target,
    float impact_force,
    std::vector<Matter>& spawned_out,
    uint32_t& next_matter_id,
    FastRng& rng,
    EmergentEvents& events
) {
    float striker_hard = striker ? striker->hardness : 0.30f;
    float striker_sharp = striker ? striker->sharpness : 0.08f;
    float striker_mass = striker ? striker->mass : 1.0f;
    float striker_reach = striker ? striker->length_reach : 0.45f;
    float kinetic = impact_force * (0.6f + 0.4f * striker_mass) * (0.7f + 0.5f * striker_reach);

    // 1. Conchoidal brittle mineral fracture -> emergent sharp stone flake!
    if (target.brittleness > 0.42f && target.hardness > 0.52f && striker_hard > 0.55f && kinetic > 0.55f) {
        if (target.mass > 0.35f) {
            Matter flake = target;
            flake.id = next_matter_id++;
            flake.x = target.x + rng.range(-0.6f, 0.6f);
            flake.y = target.y + rng.range(-0.6f, 0.6f);
            flake.vx = rng.range(-1.8f, 1.8f);
            flake.vy = rng.range(-1.8f, 1.8f);
            flake.held_by_id = -1;
            flake.worn_by_id = -1;
            flake.mass = target.mass * 0.42f;
            flake.radius = std::max(0.14f, target.radius * 0.72f);
            flake.sharpness = clampf(target.sharpness + rng.range(0.35f, 0.62f), 0.2f, 0.96f);
            target.mass *= 0.58f;
            target.sharpness = clampf(target.sharpness + 0.18f, 0.1f, 0.85f);
            spawned_out.push_back(flake);
            events.stone_fractures++;

            // High-energy flint-on-ore/silicate impact creates a hot spark!
            if (striker && striker->chem.metal > 0.3f && target.chem.silicate > 0.6f) {
                target.temperature_k += 140.0f;
            }
            return;
        }
    }

    // 2. Cracking hard-shelled nuts/seeds
    if (target.origin_tag == MAT_NUT_SEED && target.hardness > 0.40f && kinetic > 0.45f) {
        target.hardness = 0.18f;
        target.brittleness = 0.10f;
        target.color_r = 0.78f; target.color_g = 0.68f; target.color_b = 0.44f;
        return;
    }

    // 3. Butchering carcass with sharp edge -> extracts meat, hide pelt, sinew, bone
    if (target.origin_tag == MAT_CARCASS && (striker_sharp > 0.35f || kinetic > 0.85f)) {
        float yield_mult = (striker_sharp > 0.35f) ? 1.0f : 0.55f;
        float cut_mass = std::min(target.mass, 2.2f);
        target.mass -= cut_mass;
        spawned_out.push_back(make_meat(next_matter_id++, target.x + rng.range(-0.6f, 0.6f), target.y + rng.range(-0.6f, 0.6f), cut_mass * 0.75f * yield_mult, rng));
        if (rng.uniform01() < 0.75f) {
            spawned_out.push_back(make_hide_pelt(next_matter_id++, target.x + rng.range(-0.6f, 0.6f), target.y + rng.range(-0.6f, 0.6f), 1.2f, rng));
        }
        if (rng.uniform01() < 0.65f) {
            spawned_out.push_back(make_sinew(next_matter_id++, target.x + rng.range(-0.6f, 0.6f), target.y + rng.range(-0.6f, 0.6f), rng));
        }
        if (target.mass <= 0.8f) {
            spawned_out.push_back(make_bone(next_matter_id++, target.x, target.y, rng));
            target.alive = false;
        }
        return;
    }

    // 4. General structural wear
    target.integrity = std::max(0.05f, target.integrity - 0.12f * kinetic);
    if (target.integrity <= 0.06f && target.mass < 0.5f) {
        target.alive = false;
    }
}

// Physical rub / work / bind interaction between two objects A and B
inline bool apply_work_together(
    Matter& a,
    Matter& b,
    float dexterity,
    float effort,
    bool has_nearby_fiber,
    Matter* nearby_fiber,
    EmergentEvents& events
) {
    // 1. Mechanical binding if flexible cordage is involved and worker has opposable dexterity
    bool a_flex = a.flexibility > 0.55f;
    bool b_flex = b.flexibility > 0.55f;
    if (dexterity > 0.62f && !a.is_composite && !b.is_composite && (a_flex || b_flex || has_nearby_fiber)) {
        // Combine rigid/useful properties into composite assembly A, consume B (and fiber if separate)
        if (!a_flex && !b_flex && nearby_fiber && nearby_fiber->alive) {
            nearby_fiber->alive = false;
        }
        a.mass = clampf(a.mass + b.mass * 0.85f, 0.3f, 8.0f);
        a.length_reach = clampf(std::max(a.length_reach, b.length_reach) + 0.35f * std::min(a.length_reach, b.length_reach), 0.25f, 2.25f);
        a.sharpness = std::max(a.sharpness, b.sharpness);
        a.hardness = std::max(a.hardness, b.hardness);
        a.insulation = clampf(std::max(a.insulation, b.insulation) + 0.15f, 0.0f, 0.96f);
        a.flexibility = std::min(a.flexibility, b.flexibility) + 0.1f;
        a.fuel_energy += b.fuel_energy;
        a.is_composite = true;
        a.part_count += b.part_count;
        a.origin_tag = MAT_COMPOSITE;
        // Blend color toward tip/dominant component
        a.color_r = lerpf(a.color_r, b.color_r, 0.4f);
        a.color_g = lerpf(a.color_g, b.color_g, 0.4f);
        a.color_b = lerpf(a.color_b, b.color_b, 0.4f);
        b.alive = false;
        events.composite_bindings++;
        return true;
    }

    // 2. Otherwise: mechanical friction heating (emergent friction fire!)
    float dry_factor = clampf(1.0f - 0.5f * (a.moisture + b.moisture), 0.1f, 1.0f);
    float friction_coeff = 0.5f * (a.hardness + b.hardness) + 0.35f;
    float delta_k = 24.0f * effort * friction_coeff * dry_factor * (0.6f + 0.6f * dexterity);
    a.temperature_k = std::min(620.0f, a.temperature_k + delta_k);
    b.temperature_k = std::min(620.0f, b.temperature_k + delta_k * 0.7f);
    a.moisture = std::max(0.0f, a.moisture - 0.04f * effort);
    b.moisture = std::max(0.0f, b.moisture - 0.04f * effort);
    if (a.fuel_energy > 8.0f && a.moisture < 0.35f && a.temperature_k >= a.ignition_temp_k) {
        a.burn_rate = 0.75f;
        events.fires_ignited++;
    }
    return false;
}

} // namespace chem
} // namespace cosmogen
