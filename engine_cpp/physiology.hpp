#pragma once

#include "types.hpp"

namespace cosmogen {
namespace physiology {

inline float life_stage_scale(const Physiology& p) {
    if (p.age_sec < p.maturation_age) {
        float t = clampf(p.age_sec / std::max(1.0f, p.maturation_age), 0.0f, 1.0f);
        return lerpf(0.18f, 1.0f, t);
    }
    if (p.age_sec > 0.80f * p.lifespan_sec) {
        float t = clampf((p.age_sec - 0.80f * p.lifespan_sec) / (0.25f * p.lifespan_sec), 0.0f, 1.0f);
        return lerpf(1.0f, 0.78f, t);
    }
    return 1.0f;
}

inline void init_newborn_physiology(Physiology& p, const Genome& g, bool is_female, SpeciesTag sp) {
    p = Physiology{};
    p.is_female = is_female;
    p.hydration = 0.88f;
    p.glucose   = 0.72f;
    p.adipose_fat = 0.45f;
    p.muscle_mass = 0.25f;
    p.core_temp_k = 310.15f;
    p.stamina   = 0.85f;
    p.integrity = 1.0f;
    p.blood_volume = 1.0f;
    p.age_sec   = 0.0f;
    p.stage     = STAGE_INFANT;
    p.repro_hormone = 0.0f;

    if (sp == SP_HUMAN) {
        p.maturation_age = 380.0f;
        p.gestation_duration = 180.0f;
        p.lifespan_sec = 8000.0f;
    } else if (sp == SP_CANID || sp == SP_FELID) {
        p.maturation_age = 240.0f;
        p.gestation_duration = 120.0f;
        p.lifespan_sec = 5200.0f;
    } else {
        p.maturation_age = 160.0f;
        p.gestation_duration = 95.0f;
        p.lifespan_sec = 4600.0f;
    }
    (void)g;
}

inline void init_founder_adult_physiology(Physiology& p, const Genome& g, bool is_female, SpeciesTag sp, FastRng& rng) {
    init_newborn_physiology(p, g, is_female, sp);
    p.age_sec = p.maturation_age * rng.range(1.1f, 1.8f);
    p.stage = STAGE_ADULT;
    p.muscle_mass = rng.range(0.68f, 0.82f);
    p.adipose_fat = rng.range(0.50f, 0.68f);
    p.glucose     = rng.range(0.72f, 0.86f);
    p.hydration   = rng.range(0.78f, 0.90f);
    // Start emotionally & hormonally calm/neutral; emotions & bonds grow strictly from lived experience
    p.oxytocin      = 0.25f;
    p.serotonin     = 0.45f;
    p.dopamine      = 0.36f;
    p.cortisol      = 0.12f;
    p.repro_hormone = 0.08f;
    (void)rng;
}

inline float effective_warmth_comfort(float core_temp_k) {
    // 1.0 at optimal 310.15K, drops symmetrically toward 0 when hypothermic (<304K) or hyperthermic (>315K)
    float dev = std::abs(core_temp_k - 310.15f);
    return clampf(1.0f - dev / 6.5f, 0.0f, 1.0f);
}

// Step continuous biological differential equations for one creature
// Returns true if live birth is triggered this step!
inline bool step_physiology(
    Creature& c,
    float ambient_temp_k,
    float fire_heat_bonus_k,
    float worn_insulation,
    float exertion_level, // 0 = rest, 0.3 = walk, 1.0 = sprint/fight
    bool is_resting,
    float dt
) {
    Physiology& p = c.phys;
    const Genome& g = c.genome;
    bool birth_ready = false;

    // 1. Aging & Developmental Stage
    p.age_sec += dt;
    float frac_mature = p.age_sec / std::max(1.0f, p.maturation_age);
    if (frac_mature < 0.35f) {
        p.stage = STAGE_INFANT;
    } else if (frac_mature < 1.0f) {
        p.stage = STAGE_JUVENILE;
    } else if (p.age_sec < 0.80f * p.lifespan_sec) {
        p.stage = STAGE_ADULT;
    } else {
        p.stage = STAGE_ELDER;
    }

    float scale = life_stage_scale(p);
    c.body_mass = g.adult_mass * scale * (0.65f + 0.25f * p.muscle_mass + 0.20f * p.adipose_fat);
    c.radius = clampf(0.20f + 0.28f * std::cbrt(c.body_mass / 60.0f), 0.18f, 0.65f);

    // 2. Thermoregulation (ambient + nearby fires - insulation)
    float env_k = ambient_temp_k + fire_heat_bonus_k;
    float total_insul = clampf(
        0.14f + 0.64f * g.fur_insulation + 0.72f * worn_insulation + 0.18f * p.adipose_fat,
        0.10f, 0.96f
    );
    float temp_diff = p.core_temp_k - env_k;
    // Metabolic thermogenesis (shivering when cold) + movement heat + panting/sweating when hot
    float shivering = (p.core_temp_k < 309.5f && p.glucose > 0.08f)
        ? clampf((309.5f - p.core_temp_k) * 0.35f * (0.6f + 0.6f * g.cold_tolerance), 0.0f, 1.8f)
        : 0.0f;
    float heat_gen = (0.78f * g.basal_metabolic + 0.65f * exertion_level + 1.45f * shivering) * 0.048f;
    float evap_cool = (p.core_temp_k > 310.6f && p.hydration > 0.10f)
        ? clampf((p.core_temp_k - 310.6f) * 0.40f, 0.0f, 1.6f) * 0.050f * (1.0f - 0.55f * worn_insulation)
        : 0.0f;
    float conduct_rate = (1.0f - total_insul) * 0.00125f * (0.70f + 0.30f * (1.0f / std::max(0.35f, scale)));
    p.core_temp_k += (heat_gen - evap_cool - temp_diff * conduct_rate) * dt;
    p.core_temp_k = clampf(p.core_temp_k, 290.0f, 322.0f);

    // 3. Hydration Balance (~2.5-3.5 world days survival without water at temperate temp)
    float sweat_loss = (p.core_temp_k > 310.8f) ? (p.core_temp_k - 310.8f) * 0.00050f : 0.0f;
    float lact_water = (p.lactation_reserve > 0.05f) ? 0.00022f : 0.0f;
    float water_loss = (0.00095f * g.basal_metabolic + 0.0012f * exertion_level + sweat_loss + lact_water) * dt;
    p.hydration = clampf(p.hydration - water_loss, 0.0f, 1.0f);

    // 4. Metabolic Energy Balance (Glucose -> Lipolysis -> Catabolism)
    float preg_burden = p.is_pregnant ? 0.30f : 0.0f;
    float lact_burden = (p.lactation_reserve > 0.05f) ? 0.18f : 0.0f;
    float infant_need = (p.stage == STAGE_INFANT) ? 0.25f : 0.0f; // rapid growth
    float energy_burn = (0.00058f * g.basal_metabolic * (1.0f + preg_burden + lact_burden + infant_need)
                       + 0.0011f * exertion_level
                       + 0.00060f * shivering) * dt;
    p.glucose -= energy_burn;

    // Lipolysis from adipose fat reserves when blood glucose dips
    if (p.glucose < 0.35f && p.adipose_fat > 0.02f) {
        float transfer = std::min(p.adipose_fat, (0.35f - p.glucose) * 0.30f * dt + 0.0012f * dt);
        p.adipose_fat -= transfer;
        p.glucose += transfer * 1.15f;
    }
    // Excess glucose converts to fat
    if (p.glucose > 0.85f) {
        float store = (p.glucose - 0.85f) * 0.25f * g.fat_storage_eff * dt;
        p.glucose -= store;
        p.adipose_fat = std::min(1.0f, p.adipose_fat + store * 0.85f);
    }
    // Muscle growth with good protein/glucose + activity, or catabolism under starvation
    if (p.glucose < 0.05f && p.adipose_fat <= 0.02f) {
        float catab = std::min(p.muscle_mass, 0.0018f * dt);
        p.muscle_mass -= catab;
        p.glucose += catab * 0.9f;
    } else if (p.glucose > 0.50f && p.stage != STAGE_ELDER) {
        float target_muscle = (p.stage == STAGE_INFANT) ? 0.35f : (p.stage == STAGE_JUVENILE ? 0.65f : 0.80f);
        if (p.muscle_mass < target_muscle) {
            p.muscle_mass = std::min(target_muscle, p.muscle_mass + 0.0006f * dt);
        }
    }
    p.glucose = clampf(p.glucose, 0.0f, 1.0f);

    // 5. Oxygen / Stamina
    if (exertion_level > 0.6f) {
        p.stamina = std::max(0.0f, p.stamina - 0.06f * (exertion_level - 0.4f) * dt);
    } else {
        float recov = (is_resting ? 0.08f : 0.035f) * (0.4f + 0.6f * p.glucose);
        p.stamina = std::min(1.0f, p.stamina + recov * dt);
    }

    // 6. Bleeding, Toxins, Pathogens & Tissue Integrity
    if (p.bleeding_rate > 0.001f) {
        p.blood_volume = std::max(0.0f, p.blood_volume - p.bleeding_rate * 0.025f * dt);
        float clot_rate = (is_resting ? 0.025f : 0.010f) * (0.5f + 0.5f * g.immune_strength);
        p.bleeding_rate = std::max(0.0f, p.bleeding_rate - clot_rate * dt);
    } else if (p.hydration > 0.3f && p.glucose > 0.25f) {
        p.blood_volume = std::min(1.0f, p.blood_volume + 0.004f * dt);
    }

    if (p.toxin_load > 0.001f) {
        float detox = (0.006f + 0.012f * g.toxin_resistance) * dt;
        p.toxin_load = std::max(0.0f, p.toxin_load - detox);
    }
    if (p.pathogen_load > 0.001f) {
        float immune_clear = (0.004f + 0.010f * g.immune_strength) * (0.4f + 0.6f * p.glucose) * dt;
        float path_grow = (p.glucose < 0.2f ? 0.004f : 0.0015f) * p.pathogen_load * dt;
        p.pathogen_load = clampf(p.pathogen_load + path_grow - immune_clear, 0.0f, 1.0f);
    }

    // Integrity damage from extreme deficits or trauma
    float damage = 0.0f;
    if (p.hydration <= 0.02f) damage += 0.015f;
    if (p.glucose <= 0.01f && p.adipose_fat <= 0.02f && p.muscle_mass <= 0.08f) damage += 0.015f;
    if (p.core_temp_k < 303.0f) damage += (303.0f - p.core_temp_k) * 0.0025f;
    if (p.core_temp_k > 315.5f) damage += (p.core_temp_k - 315.5f) * 0.0035f;
    if (p.blood_volume < 0.40f) damage += (0.40f - p.blood_volume) * 0.020f;
    if (p.toxin_load > 0.35f) damage += (p.toxin_load - 0.35f) * 0.012f;
    if (p.pathogen_load > 0.45f) damage += (p.pathogen_load - 0.45f) * 0.010f;
    // Senescence past natural lifespan
    if (p.age_sec > p.lifespan_sec) {
        damage += 0.0025f * ((p.age_sec - p.lifespan_sec) / 200.0f + 1.0f);
    }

    if (damage > 0.0f) {
        p.integrity = std::max(0.0f, p.integrity - damage * dt);
    } else if (p.hydration > 0.35f && p.glucose > 0.30f && p.integrity < 1.0f) {
        float heal = (is_resting ? 0.006f : 0.002f) * (0.5f + 0.5f * g.immune_strength);
        p.integrity = std::min(1.0f, p.integrity + heal * dt);
    }

    // 7. Gestation, Birth & Lactation
    if (p.stage == STAGE_ADULT) {
        float total_eng = p.glucose + 0.65f * p.adipose_fat;
        bool safe_nourished = (p.hydration > 0.45f && total_eng > 0.45f && p.integrity > 0.68f && p.cortisol < 0.42f);
        float repro_target = (p.is_pregnant || p.lactation_reserve > 0.25f)
            ? 0.04f
            : (safe_nourished ? (0.48f + 0.38f * p.oxytocin) : 0.06f);
        float rate = safe_nourished ? 0.0042f : 0.0025f; // builds organically after Day 1.5-2 in sustained safety
        p.repro_hormone = lerpf(p.repro_hormone, repro_target, rate * dt);
    } else {
        p.repro_hormone = 0.0f;
    }

    if (p.is_pregnant) {
        float gest_rate = (p.glucose > 0.25f && p.hydration > 0.30f) ? 1.0f : 0.2f;
        p.gestation_progress += (gest_rate * dt) / std::max(30.0f, p.gestation_duration);
        if (p.gestation_progress >= 1.0f) {
            p.is_pregnant = false;
            p.gestation_progress = 0.0f;
            p.lactation_reserve = 1.0f;
            birth_ready = true;
        }
    }
    if (p.lactation_reserve > 0.0f) {
        p.lactation_reserve = std::max(0.0f, p.lactation_reserve - 0.0015f * dt);
    }

    // 8. Endocrine / Neurochemical Baseline Homeostasis
    float distress = clampf(
        (1.0f - p.hydration) * 0.45f
      + (1.0f - p.glucose) * 0.35f
      + (1.0f - effective_warmth_comfort(p.core_temp_k)) * 0.40f
      + (1.0f - p.integrity) * 0.70f
      + p.toxin_load * 0.50f,
        0.0f, 1.0f
    );
    float target_cortisol = clampf(distress * (0.6f + 0.6f * g.cortisol_reactivity), 0.02f, 1.0f);
    float target_serotonin = clampf(0.20f + 0.30f * p.glucose + 0.22f * p.hydration + 0.16f * p.oxytocin - 0.42f * target_cortisol, 0.04f, 1.0f);
    float target_oxy = clampf(0.22f - 0.14f * target_cortisol, 0.06f, 0.32f);
    p.cortisol  = lerpf(p.cortisol, target_cortisol, 0.14f * dt);
    p.serotonin = lerpf(p.serotonin, target_serotonin, 0.07f * dt);
    p.dopamine  = lerpf(p.dopamine, 0.34f, 0.09f * dt); // returns calmly toward baseline unless actively rewarded
    p.oxytocin  = lerpf(p.oxytocin, target_oxy, 0.015f * dt); // slowly fades in isolation unless sustained by bonds

    if (p.integrity <= 0.01f) {
        c.alive = false;
    }
    return birth_ready;
}

} // namespace physiology
} // namespace cosmogen
