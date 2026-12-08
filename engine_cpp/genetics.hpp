#pragma once

#include "types.hpp"

namespace cosmogen {
namespace genetics {

inline float mutate_gene(float val, float lo, float hi, float mut_rate, float mut_scale, FastRng& rng) {
    if (rng.uniform01() < mut_rate) {
        float span = hi - lo;
        val += rng.normal(0.0f, mut_scale * span);
    }
    return clampf(val, lo, hi);
}

inline float inherit_gene(float a, float b, float lo, float hi, float mut_rate, float mut_scale, FastRng& rng) {
    // Continuous diploid-like blending + random allele dominance noise
    float w = clampf(rng.range(0.15f, 0.85f), 0.0f, 1.0f);
    float v = lerpf(a, b, w);
    return mutate_gene(v, lo, hi, mut_rate, mut_scale, rng);
}

inline Genome make_human_genome(FastRng& rng) {
    Genome g;
    g.adult_mass          = rng.range(56.0f, 74.0f);
    g.limb_length         = rng.range(0.84f, 0.98f);
    g.move_speed_gene     = rng.range(3.6f, 4.3f);
    g.jaw_force           = rng.range(0.28f, 0.40f);
    g.claw_sharpness      = rng.range(0.06f, 0.12f);
    g.fur_insulation      = rng.range(0.10f, 0.20f); // thin body hair -> feels cold!
    g.skin_melanin        = rng.range(0.35f, 0.75f);
    g.hand_dexterity      = rng.range(0.90f, 0.99f); // opposable fine manipulation

    g.basal_metabolic     = rng.range(0.92f, 1.08f);
    g.amylase_gut         = rng.range(0.72f, 0.88f);
    g.protease_gut        = rng.range(0.65f, 0.82f);
    g.cellulase_gut       = rng.range(0.12f, 0.24f);
    g.toxin_resistance    = rng.range(0.40f, 0.60f);
    g.cold_tolerance      = rng.range(0.42f, 0.58f);
    g.fat_storage_eff     = rng.range(0.62f, 0.78f);
    g.immune_strength     = rng.range(0.55f, 0.72f);

    g.vision_range        = rng.range(34.0f, 42.0f);
    g.vision_fov_cos      = -0.25f;
    g.motion_gain         = rng.range(0.55f, 0.70f);
    g.low_light_gain      = rng.range(0.28f, 0.42f);
    g.olfaction_gain      = rng.range(0.38f, 0.52f);
    g.hearing_gain        = rng.range(0.60f, 0.78f);

    g.cortex_capacity     = 64.0f;
    g.planning_horizon    = 4.0f;
    g.plasticity_rate     = rng.range(0.30f, 0.42f);
    g.imitation_gain      = rng.range(0.74f, 0.90f);
    g.vocal_bandwidth     = rng.range(0.90f, 1.00f);
    g.curiosity_drive     = rng.range(0.62f, 0.82f);
    g.cortisol_reactivity = rng.range(0.38f, 0.56f);
    g.oxytocin_gain       = rng.range(0.70f, 0.88f);
    g.dominance_bias      = rng.range(0.35f, 0.65f);
    g.norm_sensitivity    = rng.range(0.66f, 0.86f);
    return g;
}

inline Genome make_canid_genome(FastRng& rng) {
    Genome g;
    g.adult_mass          = rng.range(24.0f, 36.0f);
    g.limb_length         = rng.range(0.60f, 0.72f);
    g.move_speed_gene     = rng.range(5.2f, 6.2f);
    g.jaw_force           = rng.range(0.68f, 0.82f);
    g.claw_sharpness      = rng.range(0.32f, 0.45f);
    g.fur_insulation      = rng.range(0.60f, 0.76f);
    g.skin_melanin        = rng.range(0.45f, 0.75f);
    g.hand_dexterity      = rng.range(0.05f, 0.12f);

    g.basal_metabolic     = rng.range(0.95f, 1.12f);
    g.amylase_gut         = rng.range(0.25f, 0.40f);
    g.protease_gut        = rng.range(0.86f, 0.98f);
    g.cellulase_gut       = rng.range(0.05f, 0.12f);
    g.toxin_resistance    = rng.range(0.55f, 0.72f);
    g.cold_tolerance      = rng.range(0.70f, 0.86f);
    g.fat_storage_eff     = rng.range(0.55f, 0.70f);
    g.immune_strength     = rng.range(0.62f, 0.78f);

    g.vision_range        = rng.range(28.0f, 34.0f);
    g.vision_fov_cos      = -0.35f;
    g.motion_gain         = rng.range(0.75f, 0.90f);
    g.low_light_gain      = rng.range(0.65f, 0.80f);
    g.olfaction_gain      = rng.range(1.20f, 1.45f); // dominant olfactory world model
    g.hearing_gain        = rng.range(0.82f, 0.95f);

    g.cortex_capacity     = 32.0f;
    g.planning_horizon    = 2.0f;
    g.plasticity_rate     = rng.range(0.26f, 0.36f);
    g.imitation_gain      = rng.range(0.56f, 0.74f); // strong pack / cross-species social learning
    g.vocal_bandwidth     = rng.range(0.28f, 0.42f);
    g.curiosity_drive     = rng.range(0.48f, 0.65f);
    g.cortisol_reactivity = rng.range(0.40f, 0.58f);
    g.oxytocin_gain       = rng.range(0.74f, 0.90f); // strong social attachment potential
    g.dominance_bias      = rng.range(0.40f, 0.70f);
    g.norm_sensitivity    = rng.range(0.60f, 0.78f);
    return g;
}

inline Genome make_felid_genome(FastRng& rng) {
    Genome g;
    g.adult_mass          = rng.range(5.0f, 12.0f);
    g.limb_length         = rng.range(0.36f, 0.48f);
    g.move_speed_gene     = rng.range(5.5f, 6.6f);
    g.jaw_force           = rng.range(0.48f, 0.62f);
    g.claw_sharpness      = rng.range(0.62f, 0.78f);
    g.fur_insulation      = rng.range(0.48f, 0.64f);
    g.skin_melanin        = rng.range(0.35f, 0.85f);
    g.hand_dexterity      = rng.range(0.14f, 0.22f);

    g.basal_metabolic     = rng.range(0.88f, 1.05f);
    g.amylase_gut         = rng.range(0.12f, 0.22f);
    g.protease_gut        = rng.range(0.92f, 1.00f);
    g.cellulase_gut       = rng.range(0.02f, 0.08f);
    g.toxin_resistance    = rng.range(0.42f, 0.58f);
    g.cold_tolerance      = rng.range(0.50f, 0.66f);
    g.fat_storage_eff     = rng.range(0.50f, 0.64f);
    g.immune_strength     = rng.range(0.58f, 0.74f);

    g.vision_range        = rng.range(30.0f, 36.0f);
    g.vision_fov_cos      = -0.15f;
    g.motion_gain         = rng.range(1.20f, 1.45f); // acute motion-triggered hunter mind
    g.low_light_gain      = rng.range(0.85f, 0.98f);
    g.olfaction_gain      = rng.range(0.62f, 0.80f);
    g.hearing_gain        = rng.range(0.86f, 0.98f);

    g.cortex_capacity     = 32.0f;
    g.planning_horizon    = 2.0f;
    g.plasticity_rate     = rng.range(0.24f, 0.34f);
    g.imitation_gain      = rng.range(0.18f, 0.32f); // solitary/independent thinker
    g.vocal_bandwidth     = rng.range(0.22f, 0.34f);
    g.curiosity_drive     = rng.range(0.75f, 0.92f); // high object/motion curiosity
    g.cortisol_reactivity = rng.range(0.54f, 0.72f); // alert personal space sensitivity
    g.oxytocin_gain       = rng.range(0.36f, 0.54f); // selective bonding
    g.dominance_bias      = rng.range(0.48f, 0.68f);
    g.norm_sensitivity    = rng.range(0.18f, 0.32f); // low social conformity
    return g;
}

inline Genome make_herbivore_genome(FastRng& rng) {
    Genome g;
    g.adult_mass          = rng.range(48.0f, 75.0f);
    g.limb_length         = rng.range(0.82f, 1.00f);
    g.move_speed_gene     = rng.range(5.8f, 6.8f);
    g.jaw_force           = rng.range(0.22f, 0.32f);
    g.claw_sharpness      = rng.range(0.06f, 0.14f);
    g.fur_insulation      = rng.range(0.48f, 0.65f);
    g.skin_melanin        = rng.range(0.45f, 0.65f);
    g.hand_dexterity      = 0.04f;

    g.basal_metabolic     = rng.range(0.85f, 1.02f);
    g.amylase_gut         = rng.range(0.65f, 0.80f);
    g.protease_gut        = rng.range(0.10f, 0.20f);
    g.cellulase_gut       = rng.range(0.85f, 0.98f);
    g.toxin_resistance    = rng.range(0.60f, 0.78f);
    g.cold_tolerance      = rng.range(0.60f, 0.75f);
    g.fat_storage_eff     = rng.range(0.60f, 0.75f);
    g.immune_strength     = rng.range(0.55f, 0.70f);

    g.vision_range        = rng.range(36.0f, 44.0f);
    g.vision_fov_cos      = -0.68f; // wide panoramic prey vision
    g.motion_gain         = rng.range(0.95f, 1.15f);
    g.low_light_gain      = rng.range(0.50f, 0.65f);
    g.olfaction_gain      = rng.range(0.65f, 0.82f);
    g.hearing_gain        = rng.range(0.82f, 0.95f);

    g.cortex_capacity     = 16.0f;
    g.planning_horizon    = 1.0f;
    g.plasticity_rate     = rng.range(0.18f, 0.26f);
    g.imitation_gain      = rng.range(0.45f, 0.62f);
    g.vocal_bandwidth     = rng.range(0.12f, 0.22f);
    g.curiosity_drive     = rng.range(0.30f, 0.45f);
    g.cortisol_reactivity = rng.range(0.75f, 0.92f);
    g.oxytocin_gain       = rng.range(0.55f, 0.72f);
    g.dominance_bias      = rng.range(0.20f, 0.42f);
    g.norm_sensitivity    = rng.range(0.50f, 0.65f);
    return g;
}

inline Genome make_smallprey_genome(FastRng& rng) {
    Genome g = make_herbivore_genome(rng);
    g.adult_mass          = rng.range(2.5f, 4.5f);
    g.limb_length         = rng.range(0.24f, 0.34f);
    g.move_speed_gene     = rng.range(4.6f, 5.6f);
    g.jaw_force           = 0.12f;
    g.vision_range        = rng.range(24.0f, 30.0f);
    g.basal_metabolic     = rng.range(0.75f, 0.90f);
    return g;
}

inline Genome recombine_and_mutate(
    const Genome& a,
    const Genome& b,
    float mut_rate,
    float mut_scale,
    FastRng& rng
) {
    Genome g;
    g.adult_mass          = inherit_gene(a.adult_mass, b.adult_mass, 1.8f, 120.0f, mut_rate, mut_scale, rng);
    g.limb_length         = inherit_gene(a.limb_length, b.limb_length, 0.18f, 1.40f, mut_rate, mut_scale, rng);
    g.move_speed_gene     = inherit_gene(a.move_speed_gene, b.move_speed_gene, 1.5f, 8.5f, mut_rate, mut_scale, rng);
    g.jaw_force           = inherit_gene(a.jaw_force, b.jaw_force, 0.08f, 1.0f, mut_rate, mut_scale, rng);
    g.claw_sharpness      = inherit_gene(a.claw_sharpness, b.claw_sharpness, 0.02f, 0.95f, mut_rate, mut_scale, rng);
    g.fur_insulation      = inherit_gene(a.fur_insulation, b.fur_insulation, 0.02f, 0.95f, mut_rate, mut_scale, rng);
    g.skin_melanin        = inherit_gene(a.skin_melanin, b.skin_melanin, 0.05f, 0.98f, mut_rate, mut_scale, rng);
    g.hand_dexterity      = inherit_gene(a.hand_dexterity, b.hand_dexterity, 0.02f, 1.0f, mut_rate, mut_scale, rng);

    g.basal_metabolic     = inherit_gene(a.basal_metabolic, b.basal_metabolic, 0.55f, 1.5f, mut_rate, mut_scale, rng);
    g.amylase_gut         = inherit_gene(a.amylase_gut, b.amylase_gut, 0.05f, 1.0f, mut_rate, mut_scale, rng);
    g.protease_gut        = inherit_gene(a.protease_gut, b.protease_gut, 0.05f, 1.0f, mut_rate, mut_scale, rng);
    g.cellulase_gut       = inherit_gene(a.cellulase_gut, b.cellulase_gut, 0.01f, 1.0f, mut_rate, mut_scale, rng);
    g.toxin_resistance    = inherit_gene(a.toxin_resistance, b.toxin_resistance, 0.10f, 0.98f, mut_rate, mut_scale, rng);
    g.cold_tolerance      = inherit_gene(a.cold_tolerance, b.cold_tolerance, 0.10f, 0.98f, mut_rate, mut_scale, rng);
    g.fat_storage_eff     = inherit_gene(a.fat_storage_eff, b.fat_storage_eff, 0.20f, 0.98f, mut_rate, mut_scale, rng);
    g.immune_strength     = inherit_gene(a.immune_strength, b.immune_strength, 0.15f, 0.98f, mut_rate, mut_scale, rng);

    g.vision_range        = inherit_gene(a.vision_range, b.vision_range, 14.0f, 55.0f, mut_rate, mut_scale, rng);
    g.vision_fov_cos      = inherit_gene(a.vision_fov_cos, b.vision_fov_cos, -0.85f, 0.35f, mut_rate, mut_scale, rng);
    g.motion_gain         = inherit_gene(a.motion_gain, b.motion_gain, 0.20f, 1.60f, mut_rate, mut_scale, rng);
    g.low_light_gain      = inherit_gene(a.low_light_gain, b.low_light_gain, 0.10f, 1.0f, mut_rate, mut_scale, rng);
    g.olfaction_gain      = inherit_gene(a.olfaction_gain, b.olfaction_gain, 0.15f, 1.60f, mut_rate, mut_scale, rng);
    g.hearing_gain        = inherit_gene(a.hearing_gain, b.hearing_gain, 0.20f, 1.0f, mut_rate, mut_scale, rng);

    g.cortex_capacity     = std::round(inherit_gene(a.cortex_capacity, b.cortex_capacity, 12.0f, static_cast<float>(MAX_PROTOS), mut_rate, mut_scale, rng));
    g.planning_horizon    = std::round(inherit_gene(a.planning_horizon, b.planning_horizon, 1.0f, 5.0f, mut_rate, mut_scale * 0.5f, rng));
    g.plasticity_rate     = inherit_gene(a.plasticity_rate, b.plasticity_rate, 0.08f, 0.65f, mut_rate, mut_scale, rng);
    g.imitation_gain      = inherit_gene(a.imitation_gain, b.imitation_gain, 0.05f, 0.98f, mut_rate, mut_scale, rng);
    g.vocal_bandwidth     = inherit_gene(a.vocal_bandwidth, b.vocal_bandwidth, 0.05f, 1.0f, mut_rate, mut_scale, rng);
    g.curiosity_drive     = inherit_gene(a.curiosity_drive, b.curiosity_drive, 0.10f, 0.98f, mut_rate, mut_scale, rng);
    g.cortisol_reactivity = inherit_gene(a.cortisol_reactivity, b.cortisol_reactivity, 0.10f, 0.98f, mut_rate, mut_scale, rng);
    g.oxytocin_gain       = inherit_gene(a.oxytocin_gain, b.oxytocin_gain, 0.10f, 0.98f, mut_rate, mut_scale, rng);
    g.dominance_bias      = inherit_gene(a.dominance_bias, b.dominance_bias, 0.05f, 0.95f, mut_rate, mut_scale, rng);
    g.norm_sensitivity    = inherit_gene(a.norm_sensitivity, b.norm_sensitivity, 0.05f, 0.98f, mut_rate, mut_scale, rng);
    return g;
}

} // namespace genetics
} // namespace cosmogen
