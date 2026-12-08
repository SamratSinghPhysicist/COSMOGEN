#include "world.hpp"
#include <cstring>

using namespace cosmogen;

#ifdef _WIN32
#define CG_EXPORT extern "C" __declspec(dllexport)
#else
#define CG_EXPORT extern "C"
#endif

struct WorldConfigC {
    uint64_t seed;
    float    day_length_sec;
    float    year_days;
    int32_t  initial_humans;
    int32_t  initial_canids;
    int32_t  initial_felids;
    int32_t  initial_herbivores;
    int32_t  initial_smallprey;
    float    mutation_rate;
    float    mutation_scale;
    float    ambient_temp_bias_k;
};

struct WorldSummaryC {
    float    sim_time_sec;
    float    day_number;
    float    time_of_day;
    float    season_phase;
    float    rain_intensity;
    float    global_solar;
    float    avg_temp_k;
    float    world_size;
    int32_t  grid_n;
    uint32_t tick_count;

    int32_t  total_creatures;
    int32_t  humans_count;
    int32_t  canids_count;
    int32_t  felids_count;
    int32_t  herbivores_count;
    int32_t  smallprey_count;
    int32_t  total_matter;
    int32_t  active_fires;

    uint32_t total_births;
    uint32_t total_deaths;
    uint32_t water_discoveries;
    uint32_t nutrition_discoveries;
    uint32_t toxin_aversions;
    uint32_t stone_fractures;
    uint32_t composite_bindings;
    uint32_t fires_ignited;
    uint32_t cooked_ingestions;
    uint32_t coverings_draped;
    uint32_t social_sharings;
    uint32_t violent_strikes;
    uint32_t vocal_imitations;
    uint32_t cross_species_bonds;
    uint32_t max_generation;
};

struct TerrainCellC {
    float elevation;
    float water_depth;
    float temperature_k;
    float vegetation;
    float scent[4];
};

struct CreatureSnapC {
    uint32_t id;
    uint32_t parent_a_id;
    uint32_t parent_b_id;
    uint32_t generation;
    float    x;
    float    y;
    float    vx;
    float    vy;
    float    heading;
    float    radius;
    float    body_mass;
    float    skin_melanin;
    float    fur_insulation;
    int32_t  species_tag;
    int32_t  stage;
    int32_t  is_female;
    int32_t  is_pregnant;
    float    age_sec;
    float    gestation_progress;

    float    hydration;
    float    glucose;
    float    adipose_fat;
    float    muscle_mass;
    float    core_temp_k;
    float    stamina;
    float    integrity;
    float    toxin_load;
    float    pathogen_load;
    float    dopamine;
    float    serotonin;
    float    cortisol;
    float    oxytocin;
    float    repro_hormone;

    int32_t  current_action;
    int32_t  plan_depth;
    int32_t  in_contact;
    int32_t  contact_subkind;
    float    action_pulse;
    float    focus_x;
    float    focus_y;
    int32_t  focus_creature_id;
    int32_t  focus_matter_id;
    int32_t  held_left_id;
    int32_t  held_right_id;
    int32_t  worn_cover_id;
    int32_t  is_vocalizing;
    float    vocal_out[VOCAL_DIM];

    uint32_t discoveries_made;
    uint32_t offspring_count;
    float    mindset[7]; // curiosity, prosociality, caution, aggression, dominance, norm_respect, hoarding
    int32_t  num_protos;
    int32_t  num_transitions;
    int32_t  num_social;
};

struct MatterSnapC {
    uint32_t id;
    float    x;
    float    y;
    float    radius;
    float    mass;
    float    temperature_k;
    float    sharpness;
    float    hardness;
    float    flexibility;
    float    insulation;
    float    burn_rate;
    float    cooked_fraction;
    float    nutrition_left;
    float    alkaloid_toxin;
    float    color_r;
    float    color_g;
    float    color_b;
    float    glow;
    int32_t  held_by_id;
    int32_t  worn_by_id;
    int32_t  is_composite;
    int32_t  part_count;
    int32_t  origin_tag;
};

struct ProtoSnapC {
    float   features[SENSORY_DIM];
    int32_t best_action;
    float   best_expected_delta[OUTCOME_DIM];
    float   best_confidence;
    float   best_social_approval;
    float   vocal_symbol[VOCAL_DIM];
    float   vocal_strength;
    float   usage_score;
    float   action_conf[NUM_ACTIONS];
    float   action_hyd[NUM_ACTIONS];
    float   action_energy[NUM_ACTIONS];
    float   action_warm[NUM_ACTIONS];
    float   action_pain[NUM_ACTIONS];
    float   action_norm[NUM_ACTIONS];
};

struct TransitionSnapC {
    int32_t src_proto;
    int32_t action;
    int32_t aux_proto;
    int32_t dst_proto;
    float   confidence;
};

struct EpisodeSnapC {
    float   time_sec;
    int32_t proto_idx;
    int32_t action;
    int32_t other_id;
    float   valence;
    float   salience;
};

struct SocialSnapC {
    uint32_t target_id;
    float    trust;
    float    fear;
    float    affection;
    float    dominance;
    float    familiarity;
};

struct CreatureMindC {
    CreatureSnapC   snap;
    float           genes[NUM_GENES];
    int32_t         num_protos;
    ProtoSnapC      protos[MAX_PROTOS];
    int32_t         num_transitions;
    TransitionSnapC transitions[MAX_TRANSITIONS];
    int32_t         num_episodes;
    EpisodeSnapC    episodes[32];
    int32_t         num_social;
    SocialSnapC     social[MAX_SOCIAL];
};

struct WorldLogC {
    float    time_sec;
    uint32_t creature_id;
    int32_t  species_tag;
    int32_t  category;
    char     text[128];
};

static WorldConfig to_cpp_config(const WorldConfigC* cfg) {
    WorldConfig wc;
    if (cfg) {
        wc.seed = cfg->seed;
        wc.day_length_sec = cfg->day_length_sec > 1.0f ? cfg->day_length_sec : 180.0f;
        wc.year_days = cfg->year_days > 1.0f ? cfg->year_days : 40.0f;
        wc.initial_humans = cfg->initial_humans;
        wc.initial_canids = cfg->initial_canids;
        wc.initial_felids = cfg->initial_felids;
        wc.initial_herbivores = cfg->initial_herbivores;
        wc.initial_smallprey = cfg->initial_smallprey;
        wc.mutation_rate = cfg->mutation_rate;
        wc.mutation_scale = cfg->mutation_scale;
        wc.ambient_temp_bias_k = cfg->ambient_temp_bias_k;
    }
    return wc;
}

static void fill_creature_snap(const Creature& c, CreatureSnapC& s) {
    s.id = c.id;
    s.parent_a_id = c.parent_a_id;
    s.parent_b_id = c.parent_b_id;
    s.generation = c.generation;
    s.x = c.x;
    s.y = c.y;
    s.vx = c.vx;
    s.vy = c.vy;
    s.heading = c.heading;
    s.radius = c.radius;
    s.body_mass = c.body_mass;
    s.skin_melanin = c.genome.skin_melanin;
    s.fur_insulation = c.genome.fur_insulation;
    s.species_tag = static_cast<int32_t>(c.species_tag);
    s.stage = static_cast<int32_t>(c.phys.stage);
    s.is_female = c.phys.is_female ? 1 : 0;
    s.is_pregnant = c.phys.is_pregnant ? 1 : 0;
    s.age_sec = c.phys.age_sec;
    s.gestation_progress = c.phys.gestation_progress;

    s.hydration = c.phys.hydration;
    s.glucose = c.phys.glucose;
    s.adipose_fat = c.phys.adipose_fat;
    s.muscle_mass = c.phys.muscle_mass;
    s.core_temp_k = c.phys.core_temp_k;
    s.stamina = c.phys.stamina;
    s.integrity = c.phys.integrity;
    s.toxin_load = c.phys.toxin_load;
    s.pathogen_load = c.phys.pathogen_load;
    s.dopamine = c.phys.dopamine;
    s.serotonin = c.phys.serotonin;
    s.cortisol = c.phys.cortisol;
    s.oxytocin = c.phys.oxytocin;
    s.repro_hormone = c.phys.repro_hormone;

    s.current_action = c.brain.current_action;
    s.plan_depth = c.brain.plan_depth;
    s.in_contact = c.brain.in_contact ? 1 : 0;
    s.contact_subkind = static_cast<int32_t>(c.brain.contact_subkind);
    s.action_pulse = c.brain.action_pulse;
    s.focus_x = c.brain.focus_x;
    s.focus_y = c.brain.focus_y;
    s.focus_creature_id = c.brain.focus_creature_id;
    s.focus_matter_id = c.brain.focus_matter_id;
    s.held_left_id = c.held_left_id;
    s.held_right_id = c.held_right_id;
    s.worn_cover_id = c.worn_cover_id;
    s.is_vocalizing = c.brain.is_vocalizing ? 1 : 0;
    for (int i = 0; i < VOCAL_DIM; ++i) s.vocal_out[i] = c.brain.vocal_out[i];

    s.discoveries_made = c.discoveries_made;
    s.offspring_count = c.offspring_count;
    s.mindset[0] = c.brain.mindset.curiosity;
    s.mindset[1] = c.brain.mindset.prosociality;
    s.mindset[2] = c.brain.mindset.caution;
    s.mindset[3] = c.brain.mindset.aggression;
    s.mindset[4] = c.brain.mindset.dominance;
    s.mindset[5] = c.brain.mindset.norm_respect;
    s.mindset[6] = c.brain.mindset.hoarding;
    s.num_protos = c.brain.num_active_protos;

    int tr_cnt = 0;
    for (const auto& t : c.brain.transitions) if (t.active) tr_cnt++;
    s.num_transitions = tr_cnt;

    int soc_cnt = 0;
    for (const auto& se : c.brain.social) if (se.active) soc_cnt++;
    s.num_social = soc_cnt;
}

CG_EXPORT void* cosmogen_create(const WorldConfigC* cfg) {
    World* w = new World();
    w->reset(to_cpp_config(cfg));
    return w;
}

CG_EXPORT void cosmogen_destroy(void* ptr) {
    if (!ptr) return;
    delete static_cast<World*>(ptr);
}

CG_EXPORT void cosmogen_reset(void* ptr, const WorldConfigC* cfg) {
    if (!ptr) return;
    static_cast<World*>(ptr)->reset(to_cpp_config(cfg));
}

CG_EXPORT void cosmogen_step(void* ptr, float dt, int32_t steps) {
    if (!ptr) return;
    World* w = static_cast<World*>(ptr);
    float safe_dt = clampf(dt, 0.01f, 0.25f);
    for (int32_t i = 0; i < steps; ++i) {
        w->step(safe_dt);
    }
}

CG_EXPORT void cosmogen_set_climate_bias(void* ptr, float temp_bias_k) {
    if (!ptr) return;
    World* w = static_cast<World*>(ptr);
    w->config.ambient_temp_bias_k = clampf(temp_bias_k, -35.0f, 35.0f);
    w->env.ambient_bias_k = w->config.ambient_temp_bias_k;
}

CG_EXPORT void cosmogen_spawn_lightning(void* ptr, float x, float y) {
    if (!ptr) return;
    static_cast<World*>(ptr)->spawn_lightning(x, y);
}

CG_EXPORT void cosmogen_get_summary(void* ptr, WorldSummaryC* out) {
    if (!ptr || !out) return;
    const World* w = static_cast<const World*>(ptr);
    std::memset(out, 0, sizeof(WorldSummaryC));

    out->sim_time_sec = w->env.sim_time_sec;
    out->day_number = w->env.sim_time_sec / std::max(10.0f, w->config.day_length_sec);
    out->time_of_day = w->env.time_of_day;
    out->season_phase = w->env.season_phase;
    out->rain_intensity = w->env.rain_intensity;
    out->global_solar = w->env.global_solar;
    out->world_size = WORLD_SIZE;
    out->grid_n = GRID_N;
    out->tick_count = w->tick_count;

    double tsum = 0.0;
    for (const auto& cell : w->env.cells) tsum += cell.temperature_k;
    out->avg_temp_k = static_cast<float>(tsum / static_cast<double>(w->env.cells.size()));

    for (const auto& c : w->creatures) {
        if (!c.alive) continue;
        out->total_creatures++;
        if (c.species_tag == SP_HUMAN) out->humans_count++;
        else if (c.species_tag == SP_CANID) out->canids_count++;
        else if (c.species_tag == SP_FELID) out->felids_count++;
        else if (c.species_tag == SP_HERBIVORE) out->herbivores_count++;
        else if (c.species_tag == SP_SMALLPREY) out->smallprey_count++;
    }
    for (const auto& m : w->matters) {
        if (!m.alive) continue;
        out->total_matter++;
        if (m.burn_rate > 0.05f) out->active_fires++;
    }

    out->total_births = w->events.total_births;
    out->total_deaths = w->events.total_deaths;
    out->water_discoveries = w->events.water_discoveries;
    out->nutrition_discoveries = w->events.nutrition_discoveries;
    out->toxin_aversions = w->events.toxin_aversions;
    out->stone_fractures = w->events.stone_fractures;
    out->composite_bindings = w->events.composite_bindings;
    out->fires_ignited = w->events.fires_ignited;
    out->cooked_ingestions = w->events.cooked_ingestions;
    out->coverings_draped = w->events.coverings_draped;
    out->social_sharings = w->events.social_sharings;
    out->violent_strikes = w->events.violent_strikes;
    out->vocal_imitations = w->events.vocal_imitations;
    out->cross_species_bonds = w->events.cross_species_bonds;
    out->max_generation = w->events.max_generation;
}

CG_EXPORT int32_t cosmogen_get_terrain_grid(void* ptr, TerrainCellC* out_buf, int32_t max_cells) {
    if (!ptr || !out_buf) return 0;
    const World* w = static_cast<const World*>(ptr);
    int32_t n = std::min<int32_t>(max_cells, static_cast<int32_t>(w->env.cells.size()));
    for (int32_t i = 0; i < n; ++i) {
        const WorldCell& c = w->env.cells[i];
        out_buf[i].elevation = c.elevation;
        out_buf[i].water_depth = c.water_depth;
        out_buf[i].temperature_k = c.temperature_k;
        out_buf[i].vegetation = c.vegetation;
        for (int s = 0; s < 4; ++s) out_buf[i].scent[s] = c.scent[s];
    }
    return n;
}

CG_EXPORT int32_t cosmogen_get_creatures(void* ptr, CreatureSnapC* out_buf, int32_t max_count) {
    if (!ptr || !out_buf) return 0;
    const World* w = static_cast<const World*>(ptr);
    int32_t n = 0;
    for (const auto& c : w->creatures) {
        if (!c.alive) continue;
        if (n >= max_count) break;
        fill_creature_snap(c, out_buf[n++]);
    }
    return n;
}

CG_EXPORT int32_t cosmogen_get_matter(void* ptr, MatterSnapC* out_buf, int32_t max_count) {
    if (!ptr || !out_buf) return 0;
    const World* w = static_cast<const World*>(ptr);
    int32_t n = 0;
    for (const auto& m : w->matters) {
        if (!m.alive) continue;
        if (n >= max_count) break;
        MatterSnapC& o = out_buf[n++];
        o.id = m.id;
        o.x = m.x;
        o.y = m.y;
        o.radius = m.radius;
        o.mass = m.mass;
        o.temperature_k = m.temperature_k;
        o.sharpness = m.sharpness;
        o.hardness = m.hardness;
        o.flexibility = m.flexibility;
        o.insulation = m.insulation;
        o.burn_rate = m.burn_rate;
        o.cooked_fraction = m.cooked_fraction;
        o.nutrition_left = m.nutrition_left;
        o.alkaloid_toxin = m.chem.alkaloid_toxin;
        o.color_r = m.color_r;
        o.color_g = m.color_g;
        o.color_b = m.color_b;
        o.glow = m.glow;
        o.held_by_id = m.held_by_id;
        o.worn_by_id = m.worn_by_id;
        o.is_composite = m.is_composite ? 1 : 0;
        o.part_count = static_cast<int32_t>(m.part_count);
        o.origin_tag = static_cast<int32_t>(m.origin_tag);
    }
    return n;
}

CG_EXPORT int32_t cosmogen_get_creature_mind(void* ptr, uint32_t creature_id, CreatureMindC* out) {
    if (!ptr || !out) return 0;
    World* w = static_cast<World*>(ptr);
    const Creature* c = w->find_creature(static_cast<int32_t>(creature_id));
    if (!c) return 0;

    std::memset(out, 0, sizeof(CreatureMindC));
    fill_creature_snap(*c, out->snap);

    const Genome& g = c->genome;
    float genes_arr[NUM_GENES] = {
        g.adult_mass, g.limb_length, g.move_speed_gene, g.jaw_force,
        g.claw_sharpness, g.fur_insulation, g.skin_melanin, g.hand_dexterity,
        g.basal_metabolic, g.amylase_gut, g.protease_gut, g.cellulase_gut,
        g.toxin_resistance, g.cold_tolerance, g.fat_storage_eff, g.immune_strength,
        g.vision_range, g.vision_fov_cos, g.motion_gain, g.low_light_gain,
        g.olfaction_gain, g.hearing_gain, g.cortex_capacity, g.planning_horizon,
        g.plasticity_rate, g.imitation_gain, g.vocal_bandwidth, g.curiosity_drive,
        g.cortisol_reactivity, g.oxytocin_gain, g.dominance_bias, g.norm_sensitivity
    };
    std::memcpy(out->genes, genes_arr, sizeof(genes_arr));

    float w_need[OUTCOME_DIM];
    float td = 0.0f;
    brain::compute_need_weights(*c, w_need, td);

    int np = 0;
    for (int i = 0; i < MAX_PROTOS; ++i) {
        const SensoryProto& sp = c->brain.protos[i];
        if (!sp.active) continue;
        ProtoSnapC& ps = out->protos[np++];
        for (int k = 0; k < SENSORY_DIM; ++k) ps.features[k] = sp.features[k];
        for (int v = 0; v < VOCAL_DIM; ++v) ps.vocal_symbol[v] = sp.vocal_symbol[v];
        ps.vocal_strength = sp.vocal_strength;
        ps.usage_score = sp.usage_score;

        int best_a = 0;
        float best_u = -1e9f;
        for (int a = 0; a < NUM_ACTIONS; ++a) {
            ps.action_conf[a] = sp.confidence[a];
            ps.action_hyd[a] = sp.expected_delta[a][OUT_HYDRATION];
            ps.action_energy[a] = sp.expected_delta[a][OUT_ENERGY];
            ps.action_warm[a] = sp.expected_delta[a][OUT_WARMTH];
            ps.action_pain[a] = sp.expected_delta[a][OUT_INTEGRITY];
            ps.action_norm[a] = sp.social_approval[a];
            if (sp.confidence[a] > 0.05f) {
                float u = 0.0f;
                for (int o = 0; o < OUTCOME_DIM; ++o) u += w_need[o] * sp.expected_delta[a][o];
                if (u > best_u) {
                    best_u = u;
                    best_a = a;
                }
            }
        }
        ps.best_action = best_a;
        ps.best_confidence = sp.confidence[best_a];
        ps.best_social_approval = sp.social_approval[best_a];
        for (int o = 0; o < OUTCOME_DIM; ++o) ps.best_expected_delta[o] = sp.expected_delta[best_a][o];
    }
    out->num_protos = np;

    int nt = 0;
    for (const auto& t : c->brain.transitions) {
        if (!t.active) continue;
        TransitionSnapC& ts = out->transitions[nt++];
        ts.src_proto = t.src_proto;
        ts.action = t.action;
        ts.aux_proto = (t.aux_proto == 0xFFFF) ? -1 : static_cast<int32_t>(t.aux_proto);
        ts.dst_proto = t.dst_proto;
        ts.confidence = t.confidence;
    }
    out->num_transitions = nt;

    int ne = 0;
    int total_ep = std::min(c->brain.episode_head, MAX_EPISODES);
    for (int i = 0; i < total_ep && ne < 32; ++i) {
        int idx = (c->brain.episode_head - 1 - i + MAX_EPISODES) % MAX_EPISODES;
        const EpisodicMemory& em = c->brain.episodes[idx];
        if (!em.valid) continue;
        EpisodeSnapC& es = out->episodes[ne++];
        es.time_sec = em.time_sec;
        es.proto_idx = em.proto_idx;
        es.action = em.action;
        es.other_id = em.other_id;
        es.valence = em.valence;
        es.salience = em.salience;
    }
    out->num_episodes = ne;

    int ns = 0;
    for (const auto& se : c->brain.social) {
        if (!se.active) continue;
        SocialSnapC& ss = out->social[ns++];
        ss.target_id = se.target_id;
        ss.trust = se.trust;
        ss.fear = se.fear;
        ss.affection = se.affection;
        ss.dominance = se.dominance;
        ss.familiarity = se.familiarity;
    }
    out->num_social = ns;
    return 1;
}

CG_EXPORT int32_t cosmogen_get_logs(void* ptr, WorldLogC* out_buf, int32_t max_count) {
    if (!ptr || !out_buf) return 0;
    const World* w = static_cast<const World*>(ptr);
    int32_t n = 0;
    for (auto it = w->logs.rbegin(); it != w->logs.rend() && n < max_count; ++it) {
        WorldLogC& dst = out_buf[n++];
        dst.time_sec = it->time_sec;
        dst.creature_id = it->creature_id;
        dst.species_tag = static_cast<int32_t>(it->species_tag);
        dst.category = static_cast<int32_t>(it->category);
        std::memcpy(dst.text, it->text, sizeof(dst.text));
    }
    return n;
}
