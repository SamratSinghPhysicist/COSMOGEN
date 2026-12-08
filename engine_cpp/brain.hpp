#pragma once

#include "types.hpp"
#include "physiology.hpp"
#include <vector>

namespace cosmogen {

struct PerceivedItem {
    bool     is_water_patch = false;
    bool     is_creature    = false;
    bool     is_held        = false;
    int32_t  matter_id      = -1;
    int32_t  creature_id    = -1;
    float    x              = 0.0f;
    float    y              = 0.0f;
    float    dist           = 0.0f;
    float    features[SENSORY_DIM] = {};
    uint16_t proto_idx      = 0;
    // Physical metadata observable directly from object geometry/motion (NO semantic labels)
    float    flexibility    = 0.0f;
    float    sharpness      = 0.0f;
    float    insulation     = 0.0f;
    float    mass           = 1.0f;
    float    temp_k         = 293.0f;
    float    burn_rate      = 0.0f;
    bool     is_adult_other = false;
    bool     other_diff_sex = false;
    bool     other_lactating = false;
};

namespace brain {

inline void init_blank_brain(Creature& c) {
    c.brain = CognitiveState{};
    // Mindset starts neutral and grows organically from lifetime experience (NOT pre-set!)
    c.brain.mindset.curiosity    = clampf(0.40f + 0.10f * c.genome.curiosity_drive, 0.35f, 0.52f);
    c.brain.mindset.prosociality = clampf(0.40f + 0.10f * c.genome.oxytocin_gain, 0.35f, 0.52f);
    c.brain.mindset.caution      = clampf(0.36f + 0.10f * c.genome.cortisol_reactivity, 0.30f, 0.50f);
    c.brain.mindset.aggression   = clampf(0.32f + 0.08f * c.genome.dominance_bias, 0.26f, 0.44f);
    c.brain.mindset.dominance    = clampf(0.38f + 0.10f * c.genome.dominance_bias, 0.32f, 0.50f);
    c.brain.mindset.norm_respect = clampf(0.40f + 0.10f * c.genome.norm_sensitivity, 0.32f, 0.50f);
    c.brain.mindset.hoarding     = 0.32f;
}

// Compute genomic sensory-weighted squared distance between stimulus vector and prototype
inline float sensory_distance_sq(const float* a, const float* b, const Genome& g) {
    float d2 = 0.0f;
    for (int i = 0; i < SENSORY_DIM; ++i) {
        float w = 1.0f;
        if (i == 5) w = 0.5f + 0.8f * g.motion_gain;          // motion salience
        else if (i >= 8 && i <= 11) w = 0.45f + 0.95f * g.olfaction_gain; // scent spectrum
        else if (i == 13) w = 1.35f;                         // fluidity (wetness cue)
        else if (i == 12) w = 1.15f;                         // thermal cue
        float diff = a[i] - b[i];
        d2 += w * diff * diff;
    }
    return d2 / static_cast<float>(SENSORY_DIM);
}

// Extract purely physical/chemical 16D sensory vector from a Matter object (NO labels!)
inline void extract_sensory_matter(
    const Matter& m,
    const Creature& self,
    float ambient_light,
    float* out_feat
) {
    float vis_clarity = clampf(ambient_light + 0.75f * self.genome.low_light_gain + m.glow, 0.20f, 1.0f);
    out_feat[0]  = m.color_r * vis_clarity;
    out_feat[1]  = m.color_g * vis_clarity;
    out_feat[2]  = m.color_b * vis_clarity;
    out_feat[3]  = clampf(m.glow + 0.15f * m.burn_rate, 0.0f, 1.0f);
    out_feat[4]  = clampf(m.radius * 1.4f, 0.0f, 1.0f);
    out_feat[5]  = clampf(std::hypot(m.vx, m.vy) * 0.25f, 0.0f, 1.0f);
    out_feat[6]  = clampf(m.sharpness, 0.0f, 1.0f);
    out_feat[7]  = clampf(m.hardness, 0.0f, 1.0f);
    // 4 chemical volatile cues (derived directly from composition)
    out_feat[8]  = clampf(m.chem.carbohydrate * 1.2f * (1.0f - 0.5f * m.decay) - m.chem.alkaloid_toxin * 0.8f, 0.0f, 1.0f);
    out_feat[9]  = clampf((m.chem.protein * 0.9f + m.decay * 0.8f) * (1.0f - 0.3f * m.cooked_fraction), 0.0f, 1.0f);
    out_feat[10] = clampf(m.burn_rate * 0.9f + (m.temperature_k > 360.0f ? 0.35f : 0.0f) + m.chem.alkaloid_toxin * 0.4f, 0.0f, 1.0f);
    out_feat[11] = clampf(m.chem.medicinal * 0.7f, 0.0f, 1.0f);
    out_feat[12] = clampf((m.temperature_k - 265.0f) / 250.0f, 0.0f, 1.0f);
    out_feat[13] = 0.0f; // solid matter fluidity = 0
    out_feat[14] = 0.0f; // inanimate posture
    out_feat[15] = clampf(m.mass / std::max(5.0f, self.body_mass), 0.0f, 1.0f);
}

inline void extract_sensory_water_patch(
    const WorldCell& cell,
    float ambient_light,
    float* out_feat
) {
    float vis_clarity = clampf(0.35f + 0.65f * ambient_light, 0.25f, 1.0f);
    out_feat[0]  = 0.14f * vis_clarity;
    out_feat[1]  = 0.52f * vis_clarity;
    out_feat[2]  = 0.84f * vis_clarity;
    out_feat[3]  = 0.20f * ambient_light;
    out_feat[4]  = 0.65f;
    out_feat[5]  = clampf(cell.water_flow * 0.5f, 0.0f, 1.0f);
    out_feat[6]  = 0.0f;
    out_feat[7]  = 0.0f;
    out_feat[8]  = 0.0f;
    out_feat[9]  = clampf(cell.water_pathogen * 0.9f, 0.0f, 1.0f);
    out_feat[10] = 0.25f; // damp mineral/water vapor scent
    out_feat[11] = 0.0f;
    out_feat[12] = clampf((cell.temperature_k - 265.0f) / 250.0f, 0.0f, 1.0f);
    out_feat[13] = 1.0f;  // physical liquid fluidity!
    out_feat[14] = 0.0f;
    out_feat[15] = 0.8f;
}

inline void extract_sensory_creature(
    const Creature& other,
    const Creature& self,
    float ambient_light,
    float held_sharpness,
    float* out_feat
) {
    float vis_clarity = clampf(ambient_light + 0.75f * self.genome.low_light_gain, 0.20f, 1.0f);
    // Physical body coloration derives strictly from melanin, fur density, and size (no species enum!)
    float fur = other.genome.fur_insulation;
    float mel = other.genome.skin_melanin;
    out_feat[0]  = lerpf(0.82f, 0.30f, mel) * (1.0f - 0.15f * fur) * vis_clarity;
    out_feat[1]  = lerpf(0.68f, 0.22f, mel) * (1.0f - 0.12f * fur) * vis_clarity;
    out_feat[2]  = lerpf(0.54f, 0.16f, mel) * (1.0f - 0.18f * fur) * vis_clarity;
    out_feat[3]  = 0.05f;
    out_feat[4]  = clampf(other.radius * 1.3f, 0.0f, 1.0f);
    out_feat[5]  = clampf(std::hypot(other.vx, other.vy) * 0.16f, 0.0f, 1.0f);
    out_feat[6]  = clampf(std::max(other.genome.claw_sharpness, held_sharpness), 0.0f, 1.0f);
    out_feat[7]  = clampf(0.25f + 0.45f * other.genome.jaw_force, 0.0f, 1.0f);

    // Pheromone / musk similarity cue
    float pher_sim = 0.0f;
    for (int i = 0; i < 4; ++i) {
        pher_sim += 1.0f - std::abs(other.social_pheromone[i] - self.social_pheromone[i]);
    }
    pher_sim *= 0.25f;

    out_feat[8]  = 0.05f;
    out_feat[9]  = 0.40f + 0.35f * other.genome.protease_gut; // carnivore musk vs herbivore musk
    out_feat[10] = 0.05f;
    out_feat[11] = clampf(pher_sim, 0.0f, 1.0f);
    out_feat[12] = clampf((other.phys.core_temp_k - 265.0f) / 250.0f, 0.0f, 1.0f);
    out_feat[13] = 0.0f;
    // Posture cue from observable action
    float posture = 0.0f;
    if (other.brain.current_action == ACT_STRIKE) posture = 0.9f;
    else if (other.brain.current_action == ACT_SOCIAL_GROOM || other.brain.current_action == ACT_IDLE_REST) posture = 0.2f;
    out_feat[14] = posture;
    out_feat[15] = clampf(other.body_mass / std::max(4.0f, self.body_mass + other.body_mass), 0.05f, 0.95f);
}

// Find closest prototype or allocate a new cortical prototype (Adaptive Resonance)
inline uint16_t match_or_create_proto(
    Creature& c,
    const float* features,
    uint32_t tick,
    bool allow_create = true
) {
    CognitiveState& br = c.brain;
    int max_cap = std::clamp(static_cast<int>(c.genome.cortex_capacity), 8, MAX_PROTOS);

    int best_idx = -1;
    float best_dist = 1e9f;
    for (int i = 0; i < MAX_PROTOS; ++i) {
        if (!br.protos[i].active) continue;
        float d2 = sensory_distance_sq(features, br.protos[i].features, c.genome);
        if (d2 < best_dist) {
            best_dist = d2;
            best_idx = i;
        }
    }

    constexpr float VIGILANCE_SQ = 0.036f; // ~0.19 RMS sensory tolerance
    if (best_idx >= 0 && best_dist < VIGILANCE_SQ) {
        SensoryProto& p = br.protos[best_idx];
        for (int k = 0; k < SENSORY_DIM; ++k) {
            p.features[k] = lerpf(p.features[k], features[k], 0.04f);
        }
        p.usage_score = std::min(100.0f, p.usage_score + 0.08f);
        p.last_seen_tick = tick;
        return static_cast<uint16_t>(best_idx);
    }

    if (!allow_create && best_idx >= 0) {
        return static_cast<uint16_t>(best_idx);
    }

    // Allocate free slot or evict least-used prototype if at capacity
    int target_slot = -1;
    if (br.num_active_protos < max_cap) {
        for (int i = 0; i < max_cap; ++i) {
            if (!br.protos[i].active) {
                target_slot = i;
                br.num_active_protos++;
                break;
            }
        }
    }
    if (target_slot < 0) {
        float lowest = 1e9f;
        for (int i = 0; i < max_cap; ++i) {
            float recency = 1.0f / (1.0f + 0.001f * static_cast<float>(tick - br.protos[i].last_seen_tick));
            float score = br.protos[i].usage_score * recency;
            if (score < lowest) {
                lowest = score;
                target_slot = i;
            }
        }
        if (target_slot < 0) target_slot = 0;
        // Clear stale transitions referencing evicted prototype
        for (auto& tr : br.transitions) {
            if (tr.active && (tr.src_proto == target_slot || tr.dst_proto == target_slot || tr.aux_proto == target_slot)) {
                tr.active = false;
            }
        }
    }

    SensoryProto& np = br.protos[target_slot];
    np = SensoryProto{};
    np.active = true;
    for (int k = 0; k < SENSORY_DIM; ++k) np.features[k] = features[k];
    np.usage_score = 1.0f;
    np.last_seen_tick = tick;
    return static_cast<uint16_t>(target_slot);
}

inline SocialEdge* find_or_create_social(Creature& c, uint32_t target_id, const float* scent_sig, uint32_t tick) {
    if (target_id == 0 || target_id == c.id) return nullptr;
    int free_slot = -1;
    int oldest_slot = 0;
    uint32_t oldest_tick = UINT32_MAX;

    for (int i = 0; i < MAX_SOCIAL; ++i) {
        SocialEdge& e = c.brain.social[i];
        if (e.active && e.target_id == target_id) {
            e.last_seen_tick = tick;
            return &e;
        }
        if (!e.active && free_slot < 0) free_slot = i;
        if (e.active && e.last_seen_tick < oldest_tick) {
            oldest_tick = e.last_seen_tick;
            oldest_slot = i;
        }
    }
    int slot = (free_slot >= 0) ? free_slot : oldest_slot;
    SocialEdge& ne = c.brain.social[slot];
    ne = SocialEdge{};
    ne.active = true;
    ne.target_id = target_id;
    if (scent_sig) {
        for (int k = 0; k < 4; ++k) ne.scent_sig[k] = scent_sig[k];
    }
    ne.last_seen_tick = tick;
    return &ne;
}

inline const SocialEdge* get_social(const Creature& c, uint32_t target_id) {
    for (int i = 0; i < MAX_SOCIAL; ++i) {
        if (c.brain.social[i].active && c.brain.social[i].target_id == target_id) {
            return &c.brain.social[i];
        }
    }
    return nullptr;
}

inline void record_episode(
    Creature& c,
    float time_sec,
    uint16_t proto_idx,
    uint8_t action,
    int32_t other_id,
    const float* outcome,
    float valence,
    float salience
) {
    int idx = c.brain.episode_head % MAX_EPISODES;
    c.brain.episode_head++;
    EpisodicMemory& ep = c.brain.episodes[idx];
    ep.valid = true;
    ep.time_sec = time_sec;
    ep.x = c.x;
    ep.y = c.y;
    ep.proto_idx = proto_idx;
    ep.action = action;
    ep.other_id = other_id;
    ep.valence = valence;
    ep.salience = salience;
    for (int i = 0; i < OUTCOME_DIM; ++i) ep.outcome[i] = outcome[i];
}

inline void record_causal_transition(
    Creature& c,
    uint16_t src_proto,
    uint8_t action,
    uint16_t aux_proto,
    uint16_t dst_proto
) {
    if (src_proto >= MAX_PROTOS || dst_proto >= MAX_PROTOS) return;
    int free_slot = -1;
    int weak_slot = 0;
    float weak_conf = 1e9f;
    for (int i = 0; i < MAX_TRANSITIONS; ++i) {
        CausalTransition& t = c.brain.transitions[i];
        if (t.active && t.src_proto == src_proto && t.action == action && t.dst_proto == dst_proto && t.aux_proto == aux_proto) {
            t.confidence = std::min(1.0f, t.confidence + 0.25f);
            return;
        }
        if (!t.active && free_slot < 0) free_slot = i;
        if (t.active && t.confidence < weak_conf) {
            weak_conf = t.confidence;
            weak_slot = i;
        }
    }
    int slot = (free_slot >= 0) ? free_slot : weak_slot;
    CausalTransition& nt = c.brain.transitions[slot];
    nt.active = true;
    nt.src_proto = src_proto;
    nt.action = action;
    nt.aux_proto = aux_proto;
    nt.dst_proto = dst_proto;
    nt.confidence = 0.45f;
}

// Compute current homeostatic need urgency vector w_need[6]
inline void compute_need_weights(const Creature& c, float* w_need, float& total_deficit) {
    const Physiology& p = c.phys;
    float hydration_def = clampf(1.0f - p.hydration, 0.0f, 1.0f);
    float energy_lvl    = clampf(0.65f * p.glucose + 0.35f * p.adipose_fat, 0.0f, 1.0f);
    float energy_def    = clampf(1.0f - energy_lvl, 0.0f, 1.0f);
    float warmth_def    = clampf(1.0f - physiology::effective_warmth_comfort(p.core_temp_k), 0.0f, 1.0f);
    float integrity_def = clampf(1.0f - p.integrity + p.toxin_load * 0.6f, 0.0f, 1.0f);
    float oxy_def       = clampf(1.0f - p.oxytocin, 0.0f, 1.0f);

    w_need[OUT_HYDRATION] = std::pow(hydration_def, 1.25f) * 5.2f + (p.hydration < 0.45f ? 1.8f : 0.0f);
    w_need[OUT_ENERGY]    = std::pow(energy_def, 1.20f) * 4.4f + (p.glucose < 0.35f ? 1.4f : 0.0f);
    w_need[OUT_WARMTH]    = std::pow(warmth_def, 1.15f) * 4.0f;
    w_need[OUT_INTEGRITY] = 0.85f + 2.6f * integrity_def + 1.8f * p.cortisol;
    w_need[OUT_OXYTOCIN]  = (0.35f + 1.75f * oxy_def) * c.genome.oxytocin_gain * c.brain.mindset.prosociality;
    w_need[OUT_AROUSAL]   = 0.32f * c.brain.mindset.curiosity * (1.0f - 0.55f * p.cortisol);

    total_deficit = clampf((hydration_def + energy_def + warmth_def + integrity_def) * 0.35f, 0.0f, 1.0f);
}

// Score a prototype under current physiological needs
inline float proto_best_utility(const Creature& c, uint16_t proto_idx, const float* w_need) {
    if (proto_idx >= MAX_PROTOS || !c.brain.protos[proto_idx].active) return 0.0f;
    const SensoryProto& p = c.brain.protos[proto_idx];
    float best = 0.0f;
    for (int a = 0; a < NUM_ACTIONS; ++a) {
        if (p.confidence[a] < 0.05f) continue;
        float u = 0.0f;
        for (int o = 0; o < OUTCOME_DIM; ++o) {
            u += w_need[o] * p.expected_delta[a][o];
        }
        u += c.genome.norm_sensitivity * c.brain.mindset.norm_respect * p.social_approval[a];
        if (u > best) best = u;
    }
    return best;
}

// Apply Rescorla-Wagner prediction error learning + mindset plasticity + vocal symbol binding
inline void learn_from_outcome(
    Creature& c,
    uint16_t proto_idx,
    uint8_t action,
    const float* actual_outcome,
    int32_t other_id,
    float sim_time_sec,
    FastRng& rng
) {
    if (proto_idx >= MAX_PROTOS || action >= NUM_ACTIONS) return;
    SensoryProto& p = c.brain.protos[proto_idx];
    if (!p.active) return;

    float age_plasticity = (c.phys.stage == STAGE_INFANT) ? 1.55f : (c.phys.stage == STAGE_JUVENILE ? 1.30f : 1.0f);
    float lr = clampf(c.genome.plasticity_rate * age_plasticity, 0.08f, 0.75f);

    float surprise_sum = 0.0f;
    float valence = 0.0f;
    for (int o = 0; o < OUTCOME_DIM; ++o) {
        float err = actual_outcome[o] - p.expected_delta[action][o];
        p.expected_delta[action][o] = clampf(p.expected_delta[action][o] + lr * err, -2.5f, 2.5f);
        surprise_sum += std::abs(err);
        if (o == OUT_HYDRATION || o == OUT_ENERGY || o == OUT_WARMTH || o == OUT_INTEGRITY || o == OUT_OXYTOCIN) {
            valence += actual_outcome[o];
        }
    }
    float old_conf = p.confidence[action];
    p.confidence[action] = clampf(p.confidence[action] + 0.28f * (1.0f - p.confidence[action]), 0.0f, 1.0f);

    if (old_conf < 0.15f && surprise_sum > 0.12f) {
        c.discoveries_made++;
    }

    // Dopamine prediction error & episodic trace
    float arousal_salience = clampf(surprise_sum * 0.65f + std::abs(valence) * 0.5f, 0.0f, 1.0f);
    if (valence > 0.05f) {
        c.phys.dopamine = clampf(c.phys.dopamine + 0.25f * valence, 0.0f, 1.0f);
        c.last_reward_event = sim_time_sec;
    } else if (valence < -0.05f) {
        c.phys.cortisol = clampf(c.phys.cortisol + 0.28f * (-valence), 0.0f, 1.0f);
        c.last_pain_event = sim_time_sec;
    }

    if (arousal_salience > 0.18f) {
        record_episode(c, sim_time_sec, proto_idx, action, other_id, actual_outcome, clampf(valence, -1.0f, 1.0f), arousal_salience);
    }

    // Plastic Mindset Drift from lifetime experience (bidirectional & organically earned!)
    Mindset& ms = c.brain.mindset;
    if (actual_outcome[OUT_OXYTOCIN] > 0.05f) {
        ms.prosociality = clampf(ms.prosociality + 0.014f * (0.6f + 0.4f * c.genome.oxytocin_gain), 0.05f, 0.98f);
        ms.caution      = clampf(ms.caution - 0.006f, 0.05f, 0.98f);
        ms.aggression   = clampf(ms.aggression - 0.008f, 0.03f, 0.95f);
    }
    if (actual_outcome[OUT_INTEGRITY] < -0.10f) {
        ms.caution      = clampf(ms.caution + 0.018f * (0.6f + 0.5f * c.genome.cortisol_reactivity), 0.05f, 0.98f);
        ms.hoarding     = clampf(ms.hoarding + 0.010f, 0.05f, 0.95f);
        if (action == ACT_STRIKE) {
            ms.aggression = clampf(ms.aggression - 0.008f, 0.03f, 0.95f);
        } else if (c.phys.cortisol > 0.45f) {
            ms.aggression = clampf(ms.aggression + 0.007f, 0.03f, 0.95f);
        }
    }
    if (c.phys.glucose < 0.28f && valence <= 0.02f) {
        // Chronic scarcity & failed foraging naturally harden hoarding/defensiveness
        ms.hoarding     = clampf(ms.hoarding + 0.008f, 0.05f, 0.95f);
        ms.aggression   = clampf(ms.aggression + 0.006f * (0.5f + 0.5f * c.genome.dominance_bias), 0.03f, 0.95f);
        ms.prosociality = clampf(ms.prosociality - 0.004f, 0.05f, 0.98f);
    }
    if (action == ACT_STRIKE && actual_outcome[OUT_ENERGY] > 0.05f) {
        // Successful predation/combat increases boldness & dominance
        ms.aggression = clampf(ms.aggression + 0.014f, 0.03f, 0.95f);
        ms.dominance  = clampf(ms.dominance + 0.012f, 0.05f, 0.98f);
    }
    if (old_conf < 0.20f && valence > 0.05f) {
        ms.curiosity = clampf(ms.curiosity + 0.014f * (0.6f + 0.5f * c.genome.curiosity_drive), 0.05f, 0.98f);
    }
    if (p.social_approval[action] > 0.15f && valence > 0.04f) {
        ms.norm_respect = clampf(ms.norm_respect + 0.008f * c.genome.norm_sensitivity, 0.05f, 0.98f);
    }

    // Emergent Protolanguage Symbol Grounding: if vocal_bandwidth is high & experience is salient,
    // coin or strengthen an acoustic vocal pattern bound to this prototype!
    if (c.genome.vocal_bandwidth > 0.55f && arousal_salience > 0.22f) {
        if (p.vocal_strength < 0.15f) {
            for (int v = 0; v < VOCAL_DIM; ++v) {
                p.vocal_symbol[v] = rng.range(-1.0f, 1.0f);
            }
            p.vocal_strength = 0.35f;
        } else {
            p.vocal_strength = std::min(1.0f, p.vocal_strength + 0.08f);
        }
        // Emit vocal signal for bystanders to hear & associate
        c.brain.is_vocalizing = true;
        c.brain.vocal_timer = 1.6f;
        c.brain.vocal_intensity = clampf(arousal_salience * c.genome.vocal_bandwidth, 0.2f, 1.0f);
        c.brain.vocal_topic_proto = proto_idx;
        for (int v = 0; v < VOCAL_DIM; ++v) {
            c.brain.vocal_out[v] = p.vocal_symbol[v];
        }
    }
}

// Observational mirror learning & vocal convergence when watching another creature act
inline void observe_peer_interaction(
    Creature& observer,
    const Creature& actor,
    const float* target_features,
    uint8_t observed_action,
    const float* observed_outcome,
    bool peer_punished,
    bool peer_rewarded,
    uint32_t tick,
    EmergentEvents& events
) {
    if (observer.id == actor.id || !observer.alive) return;
    uint16_t p_idx = match_or_create_proto(observer, target_features, tick, true);
    SensoryProto& p = observer.brain.protos[p_idx];

    const SocialEdge* edge = get_social(observer, actor.id);
    float trust = edge ? edge->trust : 0.0f;
    float trust_w = clampf(0.32f + 0.55f * trust, 0.05f, 0.95f) * observer.genome.imitation_gain;

    float obs_lr = observer.genome.plasticity_rate * trust_w * 0.55f;
    for (int o = 0; o < OUTCOME_DIM; ++o) {
        p.expected_delta[observed_action][o] = clampf(
            lerpf(p.expected_delta[observed_action][o], observed_outcome[o], obs_lr),
            -2.5f, 2.5f
        );
    }
    p.confidence[observed_action] = clampf(
        p.confidence[observed_action] + 0.14f * trust_w * (1.0f - p.confidence[observed_action]),
        0.0f, 0.85f
    );

    // Emergent Social Norm / Taboo Conditioning (zero hardcoded moral rules!)
    if (peer_punished) {
        p.social_approval[observed_action] = clampf(p.social_approval[observed_action] - 0.28f * observer.genome.norm_sensitivity, -1.5f, 1.5f);
    } else if (peer_rewarded) {
        p.social_approval[observed_action] = clampf(p.social_approval[observed_action] + 0.18f * observer.genome.norm_sensitivity, -1.5f, 1.5f);
    } else if (trust > 0.25f) {
        // Mere admired peer modeling gently normalizes the observed behavior
        p.social_approval[observed_action] = clampf(p.social_approval[observed_action] + 0.04f * trust, -1.5f, 1.5f);
    }

    // Vocal acoustic imitation (shared tribal protolanguage emergence!)
    if (actor.brain.is_vocalizing && observer.genome.vocal_bandwidth > 0.55f && trust_w > 0.20f) {
        float im_lr = 0.28f * trust_w * observer.genome.vocal_bandwidth;
        for (int v = 0; v < VOCAL_DIM; ++v) {
            p.vocal_symbol[v] = lerpf(p.vocal_symbol[v], actor.brain.vocal_out[v], im_lr);
        }
        p.vocal_strength = std::min(1.0f, p.vocal_strength + 0.12f * trust_w);
        events.vocal_imitations++;
    }
}

// Select optimal motor primitive & focus target from current raw perceptions + learned world model
inline void decide_action(
    Creature& c,
    const std::vector<PerceivedItem>& perceived,
    float ambient_temp_k,
    float worn_insulation,
    FastRng& rng
) {
    float w_need[OUTCOME_DIM];
    float total_deficit = 0.0f;
    compute_need_weights(c, w_need, total_deficit);

    float w_norm = c.genome.norm_sensitivity * c.brain.mindset.norm_respect * 1.25f;
    float w_curiosity = (0.28f + 0.85f * c.brain.mindset.curiosity)
                      * (1.0f - 0.50f * c.phys.cortisol)
                      * (1.0f - 0.55f * clampf(total_deficit, 0.0f, 1.0f));

    // Precompute multi-step planned prototype bonuses (scaled by prefrontal planning_horizon!)
    int horizon = std::clamp(static_cast<int>(std::round(c.genome.planning_horizon)), 1, 5);
    float proto_plan_bonus[MAX_PROTOS] = {};
    if (horizon >= 2) {
        for (int h = 1; h < horizon; ++h) {
            float decay = std::pow(0.72f, static_cast<float>(h));
            for (const auto& tr : c.brain.transitions) {
                if (!tr.active || tr.confidence < 0.15f) continue;
                if (tr.dst_proto >= MAX_PROTOS || tr.src_proto >= MAX_PROTOS) continue;
                float dst_val = std::max(proto_best_utility(c, tr.dst_proto, w_need), proto_plan_bonus[tr.dst_proto]);
                if (dst_val > 0.1f) {
                    float prop = dst_val * decay * tr.confidence;
                    if (prop > proto_plan_bonus[tr.src_proto]) proto_plan_bonus[tr.src_proto] = prop;
                    if (tr.aux_proto < MAX_PROTOS && prop * 0.85f > proto_plan_bonus[tr.aux_proto]) {
                        proto_plan_bonus[tr.aux_proto] = prop * 0.85f;
                    }
                }
            }
        }
    }

    // Exploration utility: baseline drive, augmented by Hippocampal Episodic Spatial Recall
    // (if the creature has previously experienced need-satisfying outcomes at a remembered location)
    float explore_score = (0.20f + 0.28f * c.brain.mindset.curiosity) + rng.range(0.0f, 0.10f);
    uint8_t best_action = ACT_EXPLORE;
    uint16_t best_proto = 0;
    int32_t best_matter_id = -1;
    int32_t best_creature_id = -1;
    float wander_ang = c.heading + rng.normal(0.0f, 0.9f);
    float best_x = clampf(c.x + std::cos(wander_ang) * 20.0f, 5.0f, WORLD_SIZE - 5.0f);
    float best_y = clampf(c.y + std::sin(wander_ang) * 20.0f, 5.0f, WORLD_SIZE - 5.0f);
    uint8_t best_depth = 1;

    float best_ep_score = 0.45f;
    for (EpisodicMemory& ep : c.brain.episodes) {
        if (!ep.valid || ep.valence <= 0.12f) continue;
        float d_ep = std::hypot(ep.x - c.x, ep.y - c.y);
        if (d_ep < 12.0f) {
            // Already standing right at this remembered site; decay stale memory if no matching target was chosen
            ep.valence *= 0.65f;
            continue;
        }
        float u_ep = 0.0f;
        for (int o = 0; o < OUTCOME_DIM; ++o) u_ep += w_need[o] * ep.outcome[o];
        float recall_val = (u_ep * ep.valence) / (1.0f + 0.008f * d_ep);
        if (recall_val > best_ep_score) {
            best_ep_score = recall_val;
            best_x = ep.x;
            best_y = ep.y;
            explore_score = std::min(1.25f, std::max(explore_score, recall_val * 0.65f));
        }
    }

    float rest_suppress = clampf(1.0f - 0.25f * (w_need[OUT_HYDRATION] + w_need[OUT_ENERGY]), 0.15f, 1.0f);
    float best_score = ((1.0f - c.phys.stamina) * 0.95f + (1.0f - c.phys.integrity) * 0.85f) * rest_suppress + rng.range(0.0f, 0.08f);
    if (explore_score > best_score) {
        best_score = explore_score;
        best_action = ACT_EXPLORE;
    } else {
        best_action = ACT_IDLE_REST;
    }

    float reach_approx = c.genome.limb_length * physiology::life_stage_scale(c.phys) + 0.85f;
    bool hands_free = (c.held_left_id < 0) || (c.genome.hand_dexterity > 0.65f && c.held_right_id < 0);
    bool holding_any = (c.held_left_id >= 0 || c.held_right_id >= 0);

    // Evaluate every perceived item/creature + feasible physical motor actions
    for (const PerceivedItem& item : perceived) {
        const SensoryProto& p = c.brain.protos[item.proto_idx];
        float dist_factor = 1.0f / (1.0f + 0.018f * item.dist);
        float plan_bonus = proto_plan_bonus[item.proto_idx];

        // Check social relationship if this item is a creature
        const SocialEdge* edge = item.is_creature ? get_social(c, static_cast<uint32_t>(item.creature_id)) : nullptr;
        float rel_trust = edge ? edge->trust : 0.0f;
        float rel_fear  = edge ? edge->fear : 0.0f;
        float rel_aff   = edge ? edge->affection : 0.0f;

        for (int a = 1; a < NUM_ACTIONS; ++a) {
            // Physical kinematic constraints (strictly embodied mechanics, NOT behavioral scripts)
            if (a == ACT_EXPLORE) continue;
            if (a == ACT_APPROACH && item.dist <= reach_approx) continue;
            if (item.is_water_patch && a != ACT_APPROACH && a != ACT_INGEST) continue;
            if (item.is_creature && (a == ACT_GRASP || a == ACT_DROP || a == ACT_DRAPE || a == ACT_WORK_RUB)) continue;
            if (!item.is_creature && (a == ACT_SOCIAL_GROOM || a == ACT_MATE)) continue;
            if (a == ACT_GRASP && (!hands_free || item.is_held || (c.worn_cover_id >= 0 && item.matter_id == c.worn_cover_id) || item.mass > c.body_mass * 0.45f || (c.genome.hand_dexterity < 0.45f && item.features[7] > 0.55f))) continue;
            if (a == ACT_STRIKE && !item.is_creature && c.genome.hand_dexterity < 0.45f && item.features[7] > 0.50f) continue;
            if (a == ACT_DROP && !item.is_held) continue;
            if (a == ACT_DRAPE) {
                if (item.flexibility < 0.45f || item.insulation < 0.30f || item.is_water_patch) continue;
                if (c.worn_cover_id >= 0 && item.matter_id == c.worn_cover_id) {
                    // Only consider shedding worn covering if overheating
                    if (!(ambient_temp_k > 301.0f && c.phys.core_temp_k > 311.0f)) continue;
                } else if (c.worn_cover_id >= 0 && c.phys.core_temp_k >= 309.3f) {
                    continue; // already covered and warm enough
                }
            }
            if (c.worn_cover_id >= 0 && item.matter_id == c.worn_cover_id && a != ACT_DRAPE) continue;
            if (a == ACT_WORK_RUB) {
                if (!holding_any || c.genome.hand_dexterity < 0.55f) continue;
                bool both_hands = (c.held_left_id >= 0 && c.held_right_id >= 0);
                bool self_held  = (item.matter_id == c.held_left_id || item.matter_id == c.held_right_id);
                if (!both_hands && self_held) continue;
            }
            if (a == ACT_MATE && (c.phys.stage != STAGE_ADULT || !item.is_adult_other || !item.other_diff_sex || c.phys.is_pregnant || c.phys.lactation_reserve > 0.25f || c.phys.repro_hormone < 0.46f)) continue;
            if (a == ACT_INGEST && item.is_creature && !(c.phys.stage == STAGE_INFANT && item.other_lactating)) continue;
            if (a == ACT_INGEST && item.is_water_patch && c.phys.hydration > 0.88f) continue; // gastric water satiety
            if (a == ACT_INGEST && !item.is_water_patch && !item.is_creature && c.phys.glucose > 0.90f && p.confidence[ACT_INGEST] > 0.25f) continue;
            if (a == ACT_INGEST && !item.is_water_patch && !item.is_creature && item.features[13] < 0.1f && item.matter_id < 0 && c.genome.cellulase_gut < 0.35f && p.confidence[ACT_INGEST] > 0.25f && p.expected_delta[ACT_INGEST][OUT_ENERGY] < 0.05f) {
                // Learned non-herbivore grass rejection naturally happens via negative/zero energy delta!
            }

            // Expected physiological/affective utility
            float u = 0.0f;
            for (int o = 0; o < OUTCOME_DIM; ++o) {
                u += w_need[o] * p.expected_delta[a][o];
            }
            // Cultural / social norm modulation (attenuated during life-threatening thirst/starvation)
            u += w_norm * p.social_approval[a] * (1.0f - clampf(total_deficit * 1.2f, 0.0f, 0.85f));

            // Epistemic curiosity bonus for untried (prototype, action) pairs
            float conf = p.confidence[a];
            float novelty = w_curiosity * (1.0f - conf);
            // Slightly modulate curiosity by action physical relevance to current state
            if (a == ACT_APPROACH && conf < 0.2f) novelty *= 0.05f;
            if (a == ACT_DROP && conf < 0.1f) novelty *= 0.18f;
            if (a == ACT_FLEE && conf < 0.1f) novelty *= 0.10f;
            if (a == ACT_STRIKE && conf < 0.1f) {
                if (item.is_creature) {
                    // Creatures don't randomly attack living peers out of idle curiosity unless hungry or threatened
                    novelty *= (c.phys.glucose < 0.48f ? 0.55f : 0.06f);
                } else {
                    novelty *= (0.55f + 0.5f * c.genome.hand_dexterity);
                }
            }
            if (a == ACT_INGEST && conf < 0.1f) novelty *= (0.75f + 0.70f * (w_need[OUT_HYDRATION] + w_need[OUT_ENERGY]) * 0.30f);
            if (a == ACT_INGEST && conf < 0.15f && item.features[13] > 0.5f) {
                // Sensory wetness cues invite tasting when dehydrated
                novelty += 0.45f * w_need[OUT_HYDRATION];
            }
            if (a == ACT_DRAPE && conf < 0.1f) {
                float cold = clampf(309.5f - c.phys.core_temp_k, 0.0f, 6.0f) * 0.25f;
                novelty *= (0.3f + cold);
            }

            // Physical thermal discomfort check when already wearing covering in heat
            if (a == ACT_DRAPE && c.worn_cover_id >= 0 && ambient_temp_k > 301.0f && worn_insulation > 0.3f) {
                u -= 1.2f;
            }
            // Urgent physiological need (thirst/hunger) defers non-survival tinkering/crafting
            if ((c.phys.hydration < 0.50f || c.phys.glucose < 0.42f) && (a == ACT_WORK_RUB || (a == ACT_STRIKE && !item.is_creature && item.features[8] < 0.05f))) {
                u -= 1.8f;
            }

            // Planning link bonus for multi-step preparation actions ONLY when well-fed & hydrated
            if (plan_bonus > 0.05f && c.phys.glucose > 0.62f && c.phys.hydration > 0.60f && (a == ACT_GRASP || a == ACT_WORK_RUB || a == ACT_STRIKE || a == ACT_APPROACH)) {
                u += std::min(0.45f, plan_bonus * 0.35f);
                best_depth = static_cast<uint8_t>(std::min(horizon, 3));
            }

            // Social attitude modulation on creature-directed actions (emotions & intimacy grow from real bonds!)
            if (item.is_creature) {
                float oxy_need = clampf(1.0f - c.phys.oxytocin, 0.0f, 1.0f);
                float well_fed = (c.phys.hydration > 0.45f && c.phys.glucose > 0.38f) ? 1.0f : 0.04f;
                if (a == ACT_SOCIAL_GROOM || a == ACT_MATE) {
                    if (a == ACT_SOCIAL_GROOM) {
                        // Gentle affiliative bonding when safe & socially under-stimulated (first step before closeness!)
                        float peer_affil = (0.48f * item.features[11] + rel_trust * 0.40f + rel_aff * 0.45f - rel_fear * 1.6f);
                        u = u * oxy_need * well_fed
                          + peer_affil * oxy_need * well_fed * c.genome.oxytocin_gain
                          + w_need[OUT_OXYTOCIN] * 0.32f * oxy_need * well_fed;
                        if (conf < 0.2f) novelty *= (0.65f * well_fed);
                    }
                    if (a == ACT_MATE) {
                        // Intimacy grows naturally from comfort, safety, nourished state & earned social bond (zero compulsive stranger-lust!)
                        novelty = 0.0f;
                        float mate_fed = (c.phys.hydration > 0.56f && c.phys.glucose > 0.50f && c.phys.cortisol < 0.36f) ? 1.0f : 0.0f;
                        float earned_bond = std::max(0.0f, rel_aff * 0.90f + rel_trust * 0.55f - rel_fear * 2.0f);
                        float bond_gate = clampf(0.24f + earned_bond, 0.24f, 1.35f);
                        u = (u * bond_gate + (earned_bond * 1.15f + 0.14f)) * c.phys.repro_hormone * mate_fed * (0.45f + 0.55f * item.features[11]);
                    }
                } else if (a == ACT_FLEE) {
                    u += rel_fear * 2.4f + (p.features[14] > 0.6f ? 1.2f * c.brain.mindset.caution : 0.0f);
                } else if (a == ACT_STRIKE) {
                    u += (-rel_trust * 0.7f - rel_aff * 1.2f) + c.brain.mindset.aggression * 0.45f;
                    // Desperate hunger amplifies predation consideration if already learned meat gives energy
                    if (c.phys.glucose < 0.30f && p.expected_delta[ACT_STRIKE][OUT_ENERGY] > 0.05f) {
                        u += 1.2f;
                    }
                }
                // Newborn infant mammalian suckling reflex toward lactating nearby mother
                if (c.phys.stage == STAGE_INFANT && item.other_lactating && a == ACT_INGEST) {
                    u += (1.0f - c.phys.glucose + 1.0f - c.phys.hydration) * 2.8f;
                }
            }

            // Subtle physical heat comfort gradient for approaching warm glow when cold (and avoiding burn when close!)
            if (a == ACT_APPROACH && item.burn_rate > 0.1f) {
                if (c.phys.core_temp_k < 309.5f && item.dist > 2.2f) {
                    u += (309.5f - c.phys.core_temp_k) * 0.35f;
                } else if (item.dist < 1.6f) {
                    u -= 2.5f;
                }
            }

            float score = (u + novelty) * dist_factor + rng.range(0.0f, 0.06f);
            // Smooth goal-commitment persistence ONLY while walking toward chosen target (prevents gluing in place)
            bool same_target = (item.matter_id >= 0 && item.matter_id == c.brain.focus_matter_id)
                            || (item.creature_id >= 0 && item.creature_id == c.brain.focus_creature_id)
                            || (item.is_water_patch && c.brain.focus_matter_id < 0 && c.brain.focus_creature_id < 0 && c.brain.current_action == ACT_INGEST);
            if (same_target && a == c.brain.current_action) {
                if (item.dist > reach_approx) {
                    score += 0.32f;
                } else if (a == ACT_WORK_RUB || a == ACT_STRIKE || a == ACT_SOCIAL_GROOM || a == ACT_GRASP) {
                    // Natural behavioral habituation so creatures do not loop non-feeding actions endlessly
                    score -= 0.32f;
                }
            }
            if (score > best_score) {
                best_score = score;
                best_action = static_cast<uint8_t>(a);
                best_proto = item.proto_idx;
                best_matter_id = item.matter_id;
                best_creature_id = item.creature_id;
                best_x = item.x;
                best_y = item.y;
                if (plan_bonus <= 0.05f) best_depth = 1;
            }
        }
    }

    c.brain.current_action    = best_action;
    c.brain.planned_action    = best_action;
    c.brain.plan_depth        = best_depth;
    c.brain.contact_subkind   = 0;
    c.brain.focus_proto       = best_proto;
    c.brain.focus_matter_id   = best_matter_id;
    c.brain.focus_creature_id = best_creature_id;
    c.brain.focus_x           = best_x;
    c.brain.focus_y           = best_y;
    c.brain.decision_cooldown = (best_action == ACT_IDLE_REST) ? 1.8f : 1.1f;
}

} // namespace brain
} // namespace cosmogen
