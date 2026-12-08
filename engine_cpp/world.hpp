#pragma once

#include "types.hpp"
#include "terrain.hpp"
#include "chemistry.hpp"
#include "genetics.hpp"
#include "physiology.hpp"
#include "brain.hpp"

#include <vector>
#include <string>
#include <deque>
#include <unordered_map>

namespace cosmogen {

constexpr int SPATIAL_N = 64;
constexpr float SPATIAL_CELL = WORLD_SIZE / static_cast<float>(SPATIAL_N);
constexpr int MAX_CREATURES_CAP = 220;
constexpr int MAX_MATTER_CAP    = 1800;

struct WorldLogEntry {
    float    time_sec = 0.0f;
    uint32_t creature_id = 0;
    uint8_t  species_tag = 0;
    uint8_t  category    = 0; // 0=discovery, 1=craft/fire, 2=social, 3=birth/death, 4=language
    char     text[128]   = {};
};

class World {
public:
    WorldConfig      config;
    EnvironmentField env;
    FastRng          rng;
    EmergentEvents   events;

    std::vector<Creature> creatures;
    std::vector<Matter>   matters;
    std::vector<Matter>   spawn_queue;
    std::vector<Creature> birth_queue;
    std::deque<WorldLogEntry> logs;

    // Fast O(1) lookup indices rebuilt cleanly each tick
    std::unordered_map<uint32_t, int> creature_idx_map;
    std::unordered_map<uint32_t, int> matter_idx_map;
    std::vector<std::vector<int>> creature_grid;
    std::vector<std::vector<int>> matter_grid;

    uint32_t next_creature_id = 1;
    uint32_t next_matter_id   = 1;
    uint32_t tick_count       = 0;

    World() {
        creature_grid.resize(SPATIAL_N * SPATIAL_N);
        matter_grid.resize(SPATIAL_N * SPATIAL_N);
    }

    void reset(const WorldConfig& cfg) {
        config = cfg;
        rng = FastRng(cfg.seed);
        events = EmergentEvents{};
        creatures.clear();
        matters.clear();
        spawn_queue.clear();
        birth_queue.clear();
        logs.clear();
        next_creature_id = 1;
        next_matter_id   = 1;
        tick_count       = 0;

        env.generate(cfg);
        populate_initial_matter();
        populate_initial_creatures();
        rebuild_spatial_indices();
        log_event(0, 0, 3, "Universe initialized: Starting Point A, continuous physics & blank minds.");
    }

    void log_event(uint32_t cid, uint8_t sp, uint8_t cat, const char* msg) {
        WorldLogEntry e;
        e.time_sec = env.sim_time_sec;
        e.creature_id = cid;
        e.species_tag = sp;
        e.category = cat;
        std::snprintf(e.text, sizeof(e.text), "%s", msg);
        logs.push_back(e);
        if (logs.size() > 160) logs.pop_front();
    }

    inline int spatial_idx(float x, float y) const {
        int gx = std::clamp(static_cast<int>(x / SPATIAL_CELL), 0, SPATIAL_N - 1);
        int gy = std::clamp(static_cast<int>(y / SPATIAL_CELL), 0, SPATIAL_N - 1);
        return gy * SPATIAL_N + gx;
    }

    void rebuild_spatial_indices() {
        for (auto& cell : creature_grid) cell.clear();
        for (auto& cell : matter_grid) cell.clear();
        creature_idx_map.clear();
        matter_idx_map.clear();

        for (int i = 0; i < static_cast<int>(creatures.size()); ++i) {
            if (!creatures[i].alive) continue;
            creature_idx_map[creatures[i].id] = i;
            creature_grid[spatial_idx(creatures[i].x, creatures[i].y)].push_back(i);
        }
        for (int i = 0; i < static_cast<int>(matters.size()); ++i) {
            if (!matters[i].alive) continue;
            matter_idx_map[matters[i].id] = i;
            matter_grid[spatial_idx(matters[i].x, matters[i].y)].push_back(i);
        }
    }

    Creature* find_creature(int32_t id) {
        if (id <= 0) return nullptr;
        auto it = creature_idx_map.find(static_cast<uint32_t>(id));
        if (it == creature_idx_map.end()) return nullptr;
        Creature& c = creatures[it->second];
        return c.alive ? &c : nullptr;
    }

    Matter* find_matter(int32_t id) {
        if (id <= 0) return nullptr;
        auto it = matter_idx_map.find(static_cast<uint32_t>(id));
        if (it == matter_idx_map.end()) return nullptr;
        Matter& m = matters[it->second];
        return m.alive ? &m : nullptr;
    }

    void spawn_creature(SpeciesTag sp, float x, float y, bool is_female, bool as_infant, const Genome& g, uint32_t pa, uint32_t pb, uint16_t gen) {
        Creature c;
        c.id = next_creature_id++;
        c.parent_a_id = pa;
        c.parent_b_id = pb;
        c.generation = gen;
        c.species_tag = sp;
        c.x = clampf(x, 6.0f, WORLD_SIZE - 6.0f);
        c.y = clampf(y, 6.0f, WORLD_SIZE - 6.0f);
        c.heading = rng.range(-PI, PI);
        c.genome = g;

        // Unique individual/kin pheromone signature
        float sp_base = static_cast<float>(sp) * 0.22f;
        c.social_pheromone[0] = clampf(sp_base + rng.range(-0.08f, 0.08f), 0.0f, 1.0f);
        c.social_pheromone[1] = clampf(rng.uniform01(), 0.0f, 1.0f);
        c.social_pheromone[2] = clampf(rng.uniform01(), 0.0f, 1.0f);
        c.social_pheromone[3] = clampf(rng.uniform01(), 0.0f, 1.0f);

        if (as_infant) {
            physiology::init_newborn_physiology(c.phys, c.genome, is_female, sp);
        } else {
            physiology::init_founder_adult_physiology(c.phys, c.genome, is_female, sp, rng);
        }
        c.body_mass = c.genome.adult_mass * physiology::life_stage_scale(c.phys);
        c.radius = clampf(0.20f + 0.28f * std::cbrt(c.body_mass / 60.0f), 0.18f, 0.65f);

        brain::init_blank_brain(c);
        if (gen > events.max_generation) events.max_generation = gen;

        if (as_infant) {
            birth_queue.push_back(c);
        } else {
            creatures.push_back(c);
        }
    }

    void populate_initial_matter() {
        // Distribute natural geological and botanical matter strictly by physical biome conditions!
        for (int i = 0; i < 950; ++i) {
            float x = rng.range(16.0f, WORLD_SIZE - 16.0f);
            float y = rng.range(16.0f, WORLD_SIZE - 16.0f);
            const WorldCell& cell = env.cell_at(x, y);
            if (cell.water_depth > 0.22f) continue; // skip deep lake center

            float r = rng.uniform01();
            if (cell.elevation > 26.0f) {
                // Rocky mineral hills: flint, ore, river stones, sparse nuts
                if (r < 0.45f) matters.push_back(chem::make_flint(next_matter_id++, x, y, rng));
                else if (r < 0.72f) matters.push_back(chem::make_ore(next_matter_id++, x, y, rng));
                else if (r < 0.90f) matters.push_back(chem::make_river_stone(next_matter_id++, x, y, rng));
                else matters.push_back(chem::make_branch(next_matter_id++, x, y, rng));
            } else if (cell.soil_moisture > 0.55f && cell.vegetation > 0.30f) {
                // Fertile riverbank & woodland
                if (r < 0.20f) matters.push_back(chem::make_berry(next_matter_id++, x, y, rng));
                else if (r < 0.34f) matters.push_back(chem::make_tuber(next_matter_id++, x, y, rng));
                else if (r < 0.46f) matters.push_back(chem::make_branch(next_matter_id++, x, y, rng));
                else if (r < 0.58f) matters.push_back(chem::make_fiber(next_matter_id++, x, y, rng));
                else if (r < 0.68f) matters.push_back(chem::make_broad_leaf(next_matter_id++, x, y, rng));
                else if (r < 0.76f) matters.push_back(chem::make_clay(next_matter_id++, x, y, rng));
                else if (r < 0.84f) matters.push_back(chem::make_river_stone(next_matter_id++, x, y, rng));
                else if (r < 0.90f) matters.push_back(chem::make_flint(next_matter_id++, x, y, rng));
                else if (r < 0.95f) matters.push_back(chem::make_medicinal_herb(next_matter_id++, x, y, rng));
                else matters.push_back(chem::make_toxic_fungus(next_matter_id++, x, y, rng));
            } else {
                // Open savanna & dry plains
                if (r < 0.22f) matters.push_back(chem::make_nut(next_matter_id++, x, y, rng));
                else if (r < 0.40f) matters.push_back(chem::make_branch(next_matter_id++, x, y, rng));
                else if (r < 0.55f) matters.push_back(chem::make_fiber(next_matter_id++, x, y, rng));
                else if (r < 0.70f) matters.push_back(chem::make_tuber(next_matter_id++, x, y, rng));
                else if (r < 0.82f) matters.push_back(chem::make_flint(next_matter_id++, x, y, rng));
                else if (r < 0.92f) matters.push_back(chem::make_berry(next_matter_id++, x, y, rng));
                else matters.push_back(chem::make_toxic_fungus(next_matter_id++, x, y, rng));
            }
        }

        // Seed rich natural valley cluster near founder landing zone (~520m, 560m)
        float cx = 500.0f, cy = 580.0f;
        for (int i = 0; i < 90; ++i) {
            float ang = rng.range(0.0f, 2.0f * PI);
            float rad = rng.range(8.0f, 95.0f);
            float x = cx + std::cos(ang) * rad;
            float y = cy + std::sin(ang) * rad;
            if (env.cell_at(x, y).water_depth > 0.22f) continue;
            int kind = i % 9;
            if (kind == 0 || kind == 1) matters.push_back(chem::make_berry(next_matter_id++, x, y, rng));
            else if (kind == 2) matters.push_back(chem::make_tuber(next_matter_id++, x, y, rng));
            else if (kind == 3) matters.push_back(chem::make_branch(next_matter_id++, x, y, rng));
            else if (kind == 4) matters.push_back(chem::make_fiber(next_matter_id++, x, y, rng));
            else if (kind == 5) matters.push_back(chem::make_flint(next_matter_id++, x, y, rng));
            else if (kind == 6) matters.push_back(chem::make_river_stone(next_matter_id++, x, y, rng));
            else if (kind == 7) matters.push_back(chem::make_broad_leaf(next_matter_id++, x, y, rng));
            else matters.push_back(chem::make_toxic_fungus(next_matter_id++, x, y, rng));
        }
    }

    void populate_initial_creatures() {
        // Human Starting Point A: Small founder band in fertile central river valley
        float hx = 505.0f, hy = 585.0f;
        for (int i = 0; i < config.initial_humans; ++i) {
            float ang = (static_cast<float>(i) / std::max(1, config.initial_humans)) * 2.0f * PI;
            float r = rng.range(4.0f, 16.0f);
            float x = hx + std::cos(ang) * r;
            float y = hy + std::sin(ang) * r;
            bool female = (i % 2 == 0);
            spawn_creature(SP_HUMAN, x, y, female, false, genetics::make_human_genome(rng), 0, 0, 0);
        }

        // Wild Canid packs (2 natural packs near central/north woods)
        for (int i = 0; i < config.initial_canids; ++i) {
            float px = (i < config.initial_canids / 2) ? 620.0f : 320.0f;
            float py = (i < config.initial_canids / 2) ? 680.0f : 820.0f;
            float x = px + rng.range(-24.0f, 24.0f);
            float y = py + rng.range(-24.0f, 24.0f);
            spawn_creature(SP_CANID, x, y, (i % 2 == 0), false, genetics::make_canid_genome(rng), 0, 0, 0);
        }

        // Wild Felids (solitary cats across forests/plains)
        for (int i = 0; i < config.initial_felids; ++i) {
            float x = rng.range(220.0f, WORLD_SIZE - 220.0f);
            float y = rng.range(240.0f, WORLD_SIZE - 240.0f);
            spawn_creature(SP_FELID, x, y, (i % 2 == 0), false, genetics::make_felid_genome(rng), 0, 0, 0);
        }

        // Herbivore grazers (3 natural herds near water & grasslands)
        const float herd_cx[3] = {420.0f, 760.0f, 290.0f};
        const float herd_cy[3] = {440.0f, 520.0f, 340.0f};
        for (int i = 0; i < config.initial_herbivores; ++i) {
            int h = i % 3;
            float x = herd_cx[h] + rng.range(-30.0f, 30.0f);
            float y = herd_cy[h] + rng.range(-30.0f, 30.0f);
            spawn_creature(SP_HERBIVORE, x, y, (i % 2 == 0), false, genetics::make_herbivore_genome(rng), 0, 0, 0);
        }

        // Small fast prey (grouped near thickets & ponds)
        for (int i = 0; i < config.initial_smallprey; ++i) {
            int h = i % 4;
            float sx = (h == 0) ? 480.0f : (h == 1 ? 660.0f : (h == 2 ? 260.0f : 920.0f));
            float sy = (h == 0) ? 540.0f : (h == 1 ? 340.0f : (h == 2 ? 320.0f : 380.0f));
            float x = sx + rng.range(-28.0f, 28.0f);
            float y = sy + rng.range(-28.0f, 28.0f);
            spawn_creature(SP_SMALLPREY, x, y, (i % 2 == 0), false, genetics::make_smallprey_genome(rng), 0, 0, 0);
        }
    }

    void spawn_lightning(float wx, float wy) {
        env.add_heat(wx, wy, 260.0f);
        for (Matter& m : matters) {
            if (!m.alive || m.held_by_id >= 0) continue;
            float d2 = sqrf(m.x - wx) + sqrf(m.y - wy);
            if (d2 < 36.0f) {
                m.temperature_k += 280.0f;
                if (m.fuel_energy > 8.0f && m.moisture < 0.45f) {
                    m.burn_rate = 0.85f;
                    events.fires_ignited++;
                }
            }
        }
        log_event(0, 0, 1, "Atmospheric lightning strike ignited local dry fuel.");
    }

    void step(float dt) {
        tick_count++;
        env.step(dt, config, rng, static_cast<int>(tick_count));

        // Direct short-range radiant heat transfer from burning Matter to adjacent Matter (cooking/drying/spread)
        for (int i = 0; i < static_cast<int>(matters.size()); ++i) {
            Matter& fire = matters[i];
            if (!fire.alive || fire.burn_rate <= 0.05f) continue;
            int gx = std::clamp(static_cast<int>(fire.x / SPATIAL_CELL), 0, SPATIAL_N - 1);
            int gy = std::clamp(static_cast<int>(fire.y / SPATIAL_CELL), 0, SPATIAL_N - 1);
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    int nx = std::clamp(gx + dx, 0, SPATIAL_N - 1);
                    int ny = std::clamp(gy + dy, 0, SPATIAL_N - 1);
                    for (int mi : matter_grid[ny * SPATIAL_N + nx]) {
                        if (mi == i) continue;
                        Matter& other = matters[mi];
                        if (!other.alive) continue;
                        float d2 = sqrf(other.x - fire.x) + sqrf(other.y - fire.y);
                        if (d2 < 12.25f) { // within 3.5m radiant zone
                            float falloff = 1.0f / (1.0f + d2 * 0.45f);
                            float target = std::max(other.temperature_k, 385.0f + 220.0f * fire.burn_rate * falloff);
                            other.temperature_k = lerpf(other.temperature_k, target, std::min(0.6f, 0.25f * falloff * dt));
                        }
                    }
                }
            }
        }

        // Step Matter physics & chemistry
        for (Matter& m : matters) {
            chem::step_matter_physics(m, env, dt, rng, events);
        }

        // Step each Creature: perception -> PAWM cognition -> motor execution -> physiology -> reproduction
        for (int ci = 0; ci < static_cast<int>(creatures.size()); ++ci) {
            Creature& c = creatures[ci];
            if (!c.alive) continue;

            // Keep held / worn matter positioned physically with carrier; nociceptive recoil drops scalding burning objects!
            auto sync_carried = [&](int32_t mid, float offset_ang, float dist_off, bool is_held_hand) {
                Matter* m = find_matter(mid);
                if (!m) return -1;
                if (is_held_hand && (m->burn_rate > 0.05f || m->temperature_k > 355.0f)) {
                    m->held_by_id = -1;
                    m->x = clampf(c.x + std::cos(c.heading) * (c.radius + 1.45f), 2.0f, WORLD_SIZE - 2.0f);
                    m->y = clampf(c.y + std::sin(c.heading) * (c.radius + 1.45f), 2.0f, WORLD_SIZE - 2.0f);
                    c.phys.cortisol = std::min(1.0f, c.phys.cortisol + 0.12f);
                    return -1;
                }
                m->x = c.x + std::cos(c.heading + offset_ang) * dist_off;
                m->y = c.y + std::sin(c.heading + offset_ang) * dist_off;
                m->vx = c.vx;
                m->vy = c.vy;
                return mid;
            };
            if (c.held_left_id >= 0)  c.held_left_id  = sync_carried(c.held_left_id, 0.5f, c.radius + 0.15f, true);
            if (c.held_right_id >= 0) c.held_right_id = sync_carried(c.held_right_id, -0.5f, c.radius + 0.15f, true);
            if (c.worn_cover_id >= 0) c.worn_cover_id = sync_carried(c.worn_cover_id, PI, 0.05f, false);

            // Ambient scent plume emission by creature
            if ((tick_count % 4) == 0) {
                env.add_scent(c.x, c.y, 3, 0.42f * dt * 4.0f);
            }

            // Vocal timer decay
            if (c.brain.is_vocalizing) {
                c.brain.vocal_timer -= dt;
                if (c.brain.vocal_timer <= 0.0f) {
                    c.brain.is_vocalizing = false;
                }
            }

            // Compute nearby radiant fire heat bonus & worn insulation
            float fire_bonus_k = 0.0f;
            float ambient_k = env.sample_temperature(c.x, c.y);
            float worn_insul = 0.0f;
            if (Matter* wm = find_matter(c.worn_cover_id)) {
                worn_insul = wm->insulation;
            }

            // Scan local spatial neighborhood for physical fire heat (and build perception list when decision due)
            c.brain.decision_cooldown -= dt;
            bool need_decision = (c.brain.decision_cooldown <= 0.0f);
            std::vector<PerceivedItem> perceived;
            if (need_decision) perceived.reserve(32);

            float vis_range = c.genome.vision_range;
            float scent_range = 12.0f + 16.0f * c.genome.olfaction_gain;
            float max_sense = std::max(vis_range, scent_range);
            int cell_rad = std::min(3, static_cast<int>(std::ceil(max_sense / SPATIAL_CELL)));
            int cgx = std::clamp(static_cast<int>(c.x / SPATIAL_CELL), 0, SPATIAL_N - 1);
            int cgy = std::clamp(static_cast<int>(c.y / SPATIAL_CELL), 0, SPATIAL_N - 1);
            float ambient_light = clampf(0.15f + 0.85f * env.global_solar, 0.12f, 1.0f);

            for (int dy = -cell_rad; dy <= cell_rad; ++dy) {
                for (int dx = -cell_rad; dx <= cell_rad; ++dx) {
                    int nx = cgx + dx, ny = cgy + dy;
                    if (nx < 0 || nx >= SPATIAL_N || ny < 0 || ny >= SPATIAL_N) continue;
                    int sidx = ny * SPATIAL_N + nx;

                    for (int mi : matter_grid[sidx]) {
                        const Matter& m = matters[mi];
                        if (!m.alive) continue;
                        float d2 = sqrf(m.x - c.x) + sqrf(m.y - c.y);
                        if (m.burn_rate > 0.05f && d2 < 25.0f) {
                            fire_bonus_k = std::min(32.0f, fire_bonus_k + (22.0f * m.burn_rate) / (1.0f + d2 * 0.45f));
                            if (d2 < 1.3f) {
                                // Direct flame contact burn only inside <1.14m flame core
                                c.phys.integrity = std::max(0.0f, c.phys.integrity - 0.025f * m.burn_rate * dt);
                                c.phys.cortisol = std::min(1.0f, c.phys.cortisol + 0.15f * dt);
                            }
                        }
                        if (m.is_composite && m.part_count >= 3 && m.held_by_id < 0 && d2 < 12.25f) {
                            // Emergent shelter / windbreak thermal stabilization
                            fire_bonus_k = std::min(32.0f, fire_bonus_k + 6.5f * m.insulation);
                        }
                        if (!need_decision) continue;
                        if (m.worn_by_id >= 0 && m.worn_by_id != static_cast<int32_t>(c.id)) continue;
                        if (m.held_by_id >= 0 && m.held_by_id != static_cast<int32_t>(c.id)) continue;
                        if (d2 > max_sense * max_sense) continue;
                        float dist = std::sqrt(d2);
                        bool is_mine = (m.held_by_id == static_cast<int32_t>(c.id));
                        if (!is_mine && dist > vis_range && (m.chem.carbohydrate + m.chem.protein + m.burn_rate) < 0.2f) continue;

                        PerceivedItem pi;
                        pi.is_held = is_mine;
                        pi.matter_id = static_cast<int32_t>(m.id);
                        pi.x = m.x;
                        pi.y = m.y;
                        pi.dist = dist;
                        pi.flexibility = m.flexibility;
                        pi.sharpness = m.sharpness;
                        pi.insulation = m.insulation;
                        pi.mass = m.mass;
                        pi.temp_k = m.temperature_k;
                        pi.burn_rate = m.burn_rate;
                        brain::extract_sensory_matter(m, c, ambient_light, pi.features);
                        pi.proto_idx = brain::match_or_create_proto(c, pi.features, tick_count, true);
                        perceived.push_back(pi);
                    }

                    for (int oi : creature_grid[sidx]) {
                        if (oi == ci) continue;
                        const Creature& other = creatures[oi];
                        if (!other.alive) continue;
                        float d2 = sqrf(other.x - c.x) + sqrf(other.y - c.y);

                        // Soft physical body collision separation (prevents mesh clipping)
                        bool intimate_pair = (c.brain.current_action == ACT_MATE || c.brain.current_action == ACT_SOCIAL_GROOM)
                                          && static_cast<int32_t>(other.id) == c.brain.focus_creature_id;
                        float min_sep = intimate_pair ? 0.62f : (c.radius + other.radius + 0.20f);
                        if (d2 < min_sep * min_sep) {
                            float d_cur = std::sqrt(std::max(1e-5f, d2));
                            float push = std::min(0.35f, (min_sep - d_cur) * 0.45f);
                            float nx_dir = (d_cur > 1e-3f) ? ((c.x - other.x) / d_cur) : std::cos(static_cast<float>(c.id));
                            float ny_dir = (d_cur > 1e-3f) ? ((c.y - other.y) / d_cur) : std::sin(static_cast<float>(c.id));
                            c.x = clampf(c.x + nx_dir * push, 3.0f, WORLD_SIZE - 3.0f);
                            c.y = clampf(c.y + ny_dir * push, 3.0f, WORLD_SIZE - 3.0f);
                        }

                        if (!need_decision) continue;
                        if (d2 > max_sense * max_sense) continue;
                        float dist = std::sqrt(d2);
                        float held_sharp = 0.0f;
                        if (const Matter* hm = find_matter(other.held_left_id)) held_sharp = hm->sharpness;

                        PerceivedItem pi;
                        pi.is_creature = true;
                        pi.creature_id = static_cast<int32_t>(other.id);
                        pi.x = other.x;
                        pi.y = other.y;
                        pi.dist = dist;
                        pi.mass = other.body_mass;
                        pi.temp_k = other.phys.core_temp_k;
                        pi.is_adult_other = (other.phys.stage == STAGE_ADULT);
                        pi.other_diff_sex = (other.phys.is_female != c.phys.is_female);
                        pi.other_lactating = (other.phys.lactation_reserve > 0.1f);
                        brain::extract_sensory_creature(other, c, ambient_light, held_sharp, pi.features);
                        pi.proto_idx = brain::match_or_create_proto(c, pi.features, tick_count, true);
                        perceived.push_back(pi);
                    }
                }
            }

            if (need_decision) {
                // Separate sensory attention slots cleanly so dense ground matter never blinds creatures to peers/predators/water
                std::vector<PerceivedItem> matter_items;
                std::vector<PerceivedItem> creature_items;
                for (auto& pi : perceived) {
                    if (pi.is_creature) creature_items.push_back(pi);
                    else matter_items.push_back(pi);
                }
                // Biological olfactory/visual salience: never let nearby pebbles blind a creature to distant food, warmth, or prey
                if (matter_items.size() > 32) {
                    std::vector<PerceivedItem> nearest = matter_items;
                    std::partial_sort(nearest.begin(), nearest.begin() + 16, nearest.end(),
                        [](const PerceivedItem& a, const PerceivedItem& b) { return a.dist < b.dist; });
                    std::vector<PerceivedItem> salient;
                    salient.reserve(32);
                    for (int k = 0; k < 16; ++k) salient.push_back(nearest[k]);
                    std::sort(matter_items.begin(), matter_items.end(),
                        [](const PerceivedItem& a, const PerceivedItem& b) {
                            float sa = (a.features[8] + a.features[9] + a.features[3] + a.features[11]) / (1.0f + 0.05f * a.dist);
                            float sb = (b.features[8] + b.features[9] + b.features[3] + b.features[11]) / (1.0f + 0.05f * b.dist);
                            return sa > sb;
                        });
                    for (const auto& si : matter_items) {
                        if (salient.size() >= 32) break;
                        bool dup = false;
                        for (const auto& ex : salient) {
                            if (ex.matter_id == si.matter_id) { dup = true; break; }
                        }
                        if (!dup) salient.push_back(si);
                    }
                    matter_items.swap(salient);
                }
                if (creature_items.size() > 12) {
                    std::partial_sort(creature_items.begin(), creature_items.begin() + 12, creature_items.end(),
                        [](const PerceivedItem& a, const PerceivedItem& b) { return a.dist < b.dist; });
                    creature_items.resize(12);
                }
                perceived.clear();
                perceived.insert(perceived.end(), matter_items.begin(), matter_items.end());
                perceived.insert(perceived.end(), creature_items.begin(), creature_items.end());

                // Sample nearby liquid water cells (~112m horizon so thirsty creatures spot rivers & lakes reliably)
                int wgx, wgy;
                env.world_to_grid(c.x, c.y, wgx, wgy);
                int wrad = (c.phys.hydration < 0.55f) ? 12 : 9;
                float best_wd2 = 1e9f;
                int best_wx = -1, best_wy = -1;
                for (int dy = -wrad; dy <= wrad; ++dy) {
                    for (int dx = -wrad; dx <= wrad; ++dx) {
                        int nx = std::clamp(wgx + dx, 0, GRID_N - 1);
                        int ny = std::clamp(wgy + dy, 0, GRID_N - 1);
                        const WorldCell& wc = env.cells[ny * GRID_N + nx];
                        if (wc.water_depth > 0.06f) {
                            float wx = (nx + 0.5f) * CELL_SIZE;
                            float wy = (ny + 0.5f) * CELL_SIZE;
                            float d2 = sqrf(wx - c.x) + sqrf(wy - c.y);
                            if (d2 < best_wd2) {
                                best_wd2 = d2;
                                best_wx = nx;
                                best_wy = ny;
                            }
                        }
                    }
                }
                if (best_wx >= 0) {
                    const WorldCell& wc = env.cells[best_wy * GRID_N + best_wx];
                    PerceivedItem wi;
                    wi.is_water_patch = true;
                    wi.x = (best_wx + 0.5f) * CELL_SIZE;
                    wi.y = (best_wy + 0.5f) * CELL_SIZE;
                    wi.dist = std::max(0.0f, std::sqrt(best_wd2) - CELL_SIZE * 0.45f);
                    wi.temp_k = wc.temperature_k;
                    brain::extract_sensory_water_patch(wc, ambient_light, wi.features);
                    wi.proto_idx = brain::match_or_create_proto(c, wi.features, tick_count, true);
                    perceived.push_back(wi);
                }

                // Sample lush terrain vegetation patch (digested purely via cellulase_gut!)
                const WorldCell& local_vc = env.cell_at(c.x, c.y);
                if (local_vc.vegetation > 0.30f && local_vc.water_depth < 0.25f) {
                    PerceivedItem vi;
                    vi.x = c.x + std::cos(c.heading) * 1.2f;
                    vi.y = c.y + std::sin(c.heading) * 1.2f;
                    vi.dist = 1.0f;
                    vi.temp_k = local_vc.temperature_k;
                    vi.features[0] = 0.20f * ambient_light;
                    vi.features[1] = 0.58f * ambient_light;
                    vi.features[2] = 0.18f * ambient_light;
                    vi.features[4] = 0.55f;
                    vi.features[7] = 0.12f;
                    vi.features[8] = 0.22f * local_vc.vegetation;
                    vi.features[12] = clampf((local_vc.temperature_k - 265.0f) / 250.0f, 0.0f, 1.0f);
                    vi.proto_idx = brain::match_or_create_proto(c, vi.features, tick_count, true);
                    perceived.push_back(vi);
                }
                brain::decide_action(c, perceived, ambient_k, worn_insul, rng);
            }

            // Execute active motor behavior & physical interactions
            float exertion = execute_creature_action(c, dt);

            // Update pending outcome credit assignment window (for delayed feedback like fire warmth / toxins)
            if (c.brain.pending_outcome) {
                c.brain.pending_timer -= dt;
                if (c.brain.pending_timer <= 0.0f) {
                    float actual[OUTCOME_DIM] = {};
                    actual[OUT_HYDRATION] = (c.phys.hydration - c.brain.baseline_hydration) * 2.5f;
                    actual[OUT_ENERGY]    = ((c.phys.glucose + c.phys.adipose_fat) - c.brain.baseline_energy) * 2.5f;
                    actual[OUT_WARMTH]    = (physiology::effective_warmth_comfort(c.phys.core_temp_k) - c.brain.baseline_warmth) * 3.0f;
                    actual[OUT_INTEGRITY] = ((c.phys.integrity - c.phys.toxin_load * 0.5f) - c.brain.baseline_integrity) * 2.5f;
                    actual[OUT_OXYTOCIN]  = (c.phys.oxytocin - c.brain.baseline_oxytocin) * 2.2f;
                    actual[OUT_AROUSAL]   = 0.25f;
                    brain::learn_from_outcome(c, c.brain.pending_proto, c.brain.pending_action, actual, c.brain.pending_other_id, env.sim_time_sec, rng);
                    c.brain.pending_outcome = false;
                }
            }

            // Step physiology & check live birth
            bool is_resting = (c.brain.current_action == ACT_IDLE_REST);
            bool birth_ready = physiology::step_physiology(c, ambient_k, fire_bonus_k, worn_insul, exertion, is_resting, dt);
            if (birth_ready && (creatures.size() + birth_queue.size()) < MAX_CREATURES_CAP) {
                bool baby_female = (rng.uniform01() < 0.5f);
                Genome child_genome = c.phys.has_embryo ? c.phys.embryo_genome : c.genome;
                uint32_t father_id = c.phys.mate_father_id;
                c.phys.has_embryo = false;
                c.phys.mate_father_id = 0;
                spawn_creature(
                    c.species_tag,
                    c.x + rng.range(-1.2f, 1.2f),
                    c.y + rng.range(-1.2f, 1.2f),
                    baby_female,
                    true,
                    child_genome,
                    c.id,
                    father_id,
                    c.generation + 1
                );
                c.offspring_count++;
                events.total_births++;
                char buf[128];
                std::snprintf(buf, sizeof(buf), "Creature #%u gave live birth (Gen %u).", c.id, c.generation + 1);
                log_event(c.id, c.species_tag, 3, buf);
            }

            // Handle creature death -> leaves real physical Carcass & drops carried items
            if (!c.alive) {
                events.total_deaths++;
                if (Matter* m = find_matter(c.held_left_id))  { m->held_by_id = -1; }
                if (Matter* m = find_matter(c.held_right_id)) { m->held_by_id = -1; }
                if (Matter* m = find_matter(c.worn_cover_id)) { m->worn_by_id = -1; }
                if (matters.size() + spawn_queue.size() < MAX_MATTER_CAP) {
                    spawn_queue.push_back(chem::make_carcass(next_matter_id++, c.x, c.y, c.body_mass, rng));
                }
                char buf[128];
                std::snprintf(buf, sizeof(buf), "Creature #%u died at age %.0fs (Gen %u).", c.id, c.phys.age_sec, c.generation);
                log_event(c.id, c.species_tag, 3, buf);
            }
        }

        // Flush newly spawned Matter (flint flakes, butchered meat/hides, carcasses) & newborn Creatures
        for (const auto& sm : spawn_queue) {
            if (matters.size() < MAX_MATTER_CAP) matters.push_back(sm);
        }
        spawn_queue.clear();

        for (auto& bc : birth_queue) {
            // Establish initial newborn-mother oxytocin attachment edge immediately at birth
            if (Creature* mom = find_creature(static_cast<int32_t>(bc.parent_a_id))) {
                if (SocialEdge* me = brain::find_or_create_social(bc, mom->id, mom->social_pheromone, tick_count)) {
                    me->trust = 0.85f; me->affection = 0.90f; me->familiarity = 1.0f;
                }
                if (SocialEdge* be = brain::find_or_create_social(*mom, bc.id, bc.social_pheromone, tick_count)) {
                    be->trust = 0.80f; be->affection = 0.92f; be->familiarity = 1.0f;
                }
            }
            creatures.push_back(bc);
        }
        birth_queue.clear();

        // Compact dead objects periodically to prevent memory bloat while keeping O(1) IDs
        if ((tick_count % 50) == 0) {
            creatures.erase(
                std::remove_if(creatures.begin(), creatures.end(), [](const Creature& c) { return !c.alive; }),
                creatures.end()
            );
            matters.erase(
                std::remove_if(matters.begin(), matters.end(), [](const Matter& m) { return !m.alive; }),
                matters.end()
            );
            replenish_ecology();
        }

        rebuild_spatial_indices();
    }

private:
    float execute_creature_action(Creature& c, float dt) {
        float exertion = 0.1f;
        uint8_t act = c.brain.current_action;
        c.brain.action_pulse = std::max(0.0f, c.brain.action_pulse - dt * 1.15f);

        if (act == ACT_IDLE_REST) {
            c.brain.in_contact = true;
            c.brain.contact_subkind = 0;
            c.vx *= std::exp(-8.0f * dt);
            c.vy *= std::exp(-8.0f * dt);
            return 0.02f;
        }

        // Resolve live position of tracked target if moving/interacting
        float tx = c.brain.focus_x;
        float ty = c.brain.focus_y;
        Creature* target_c = find_creature(c.brain.focus_creature_id);
        Matter*   target_m = find_matter(c.brain.focus_matter_id);
        if (target_c) { tx = target_c->x; ty = target_c->y; }
        else if (target_m) { tx = target_m->x; ty = target_m->y; }

        float dx = tx - c.x;
        float dy = ty - c.y;
        float dist = std::hypot(dx, dy);

        float reach = c.genome.limb_length * physiology::life_stage_scale(c.phys) + 0.85f;
        if (Matter* hl = find_matter(c.held_left_id)) reach = std::max(reach, hl->length_reach + 0.65f);
        if (act == ACT_INGEST && !target_c && !target_m) {
            reach += CELL_SIZE * 0.48f; // riverbank drinking reach
        }

        float max_speed = c.genome.move_speed_gene * physiology::life_stage_scale(c.phys)
                        * (0.45f + 0.55f * c.phys.stamina) * (0.65f + 0.35f * c.phys.integrity);
        if (env.sample_water_depth(c.x, c.y) > 0.25f) max_speed *= 0.55f; // wading slows movement

        // Locomotion steering
        if (act == ACT_FLEE && dist > 0.01f) {
            c.brain.in_contact = false;
            float ang = std::atan2(-dy, -dx);
            c.heading = ang;
            c.vx = std::cos(ang) * max_speed;
            c.vy = std::sin(ang) * max_speed;
            exertion = 0.88f;
        } else if (act == ACT_EXPLORE) {
            c.brain.in_contact = false;
            if (dist < 2.5f) {
                // Sensory gradient sampling: moisture when thirsty, sweet/protein scents when hungry, social scent when lonely
                float best_dir = c.heading + rng.normal(0.0f, 0.85f);
                bool need_water = (c.phys.hydration < 0.62f);
                bool need_food  = (c.phys.glucose < 0.58f);
                bool seek_kin   = (c.genome.oxytocin_gain > 0.50f && c.phys.oxytocin < 0.40f && !need_water && !need_food);
                if (need_water || need_food || seek_kin) {
                    float best_cue = -1.0f;
                    for (int s = 0; s < 8; ++s) {
                        float cand_ang = (static_cast<float>(s) / 8.0f) * 2.0f * PI + rng.range(-0.15f, 0.15f);
                        float sx = clampf(c.x + std::cos(cand_ang) * 30.0f, 4.0f, WORLD_SIZE - 4.0f);
                        float sy = clampf(c.y + std::sin(cand_ang) * 30.0f, 4.0f, WORLD_SIZE - 4.0f);
                        const WorldCell& wc = env.cell_at(sx, sy);
                        float cue = 0.0f;
                        if (need_water) cue += wc.scent[2] * (0.6f + c.genome.olfaction_gain) + wc.soil_moisture * 0.45f - wc.elevation * 0.015f;
                        if (need_food) {
                            cue += (wc.scent[0] * (c.genome.amylase_gut + 0.3f) + wc.scent[1] * c.genome.protease_gut) * (0.7f + c.genome.olfaction_gain);
                            if (wc.water_depth < 0.12f) cue += wc.vegetation * 0.25f;
                        }
                        if (seek_kin)   cue += wc.scent[3] * (0.4f + c.genome.olfaction_gain) * 0.65f;
                        if (cue > best_cue) { best_cue = cue; best_dir = cand_ang; }
                    }
                }
                c.brain.focus_x = clampf(c.x + std::cos(best_dir) * 24.0f, 6.0f, WORLD_SIZE - 6.0f);
                c.brain.focus_y = clampf(c.y + std::sin(best_dir) * 24.0f, 6.0f, WORLD_SIZE - 6.0f);
            }
            float ang = std::atan2(c.brain.focus_y - c.y, c.brain.focus_x - c.x);
            c.heading = ang;
            c.vx = std::cos(ang) * max_speed * 0.58f;
            c.vy = std::sin(ang) * max_speed * 0.58f;
            exertion = 0.38f;
        } else if (dist > reach && act != ACT_DROP) {
            c.brain.in_contact = false;
            float ang = std::atan2(dy, dx);
            c.heading = ang;
            bool fast_pursuit = (act == ACT_STRIKE || act == ACT_MATE || act == ACT_SOCIAL_GROOM);
            float spd = fast_pursuit ? max_speed * 0.94f : max_speed * 0.72f;
            c.vx = std::cos(ang) * spd;
            c.vy = std::sin(ang) * spd;
            exertion = fast_pursuit ? 0.72f : 0.44f;
        } else {
            // Within physical interaction range -> execute contact physics & animation pose
            c.brain.in_contact = true;
            c.vx *= std::exp(-10.0f * dt);
            c.vy *= std::exp(-10.0f * dt);
            if (dist > 0.01f) c.heading = std::atan2(dy, dx);
            if (act == ACT_MATE && target_c && dist > 0.85f) {
                // Draw intimate partners into close physical embrace spacing (~0.75m)
                float pull = std::min(dist - 0.75f, max_speed * dt);
                if (pull > 0.0f) {
                    c.x += (dx / dist) * pull;
                    c.y += (dy / dist) * pull;
                }
            }
            exertion = 0.25f;

            // Throttle discrete contact actions (~once per 1.15s) while allowing fresh brain decisions between pulses
            c.brain.action_timer -= dt;
            if (c.brain.action_timer <= 0.0f) {
                c.brain.action_timer = (act == ACT_MATE) ? 3.8f : 1.15f;
                perform_contact_interaction(c, target_m, target_c, tx, ty, reach);
            }
        }

        // Continuous position update with gentle highland slope resistance
        c.x = clampf(c.x + c.vx * dt, 3.0f, WORLD_SIZE - 3.0f);
        c.y = clampf(c.y + c.vy * dt, 3.0f, WORLD_SIZE - 3.0f);
        return exertion;
    }

    void broadcast_observation(
        Creature& actor,
        const float* target_features,
        uint8_t act,
        const float* outcome,
        bool punished,
        bool rewarded
    ) {
        int cgx = std::clamp(static_cast<int>(actor.x / SPATIAL_CELL), 0, SPATIAL_N - 1);
        int cgy = std::clamp(static_cast<int>(actor.y / SPATIAL_CELL), 0, SPATIAL_N - 1);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int nx = cgx + dx, ny = cgy + dy;
                if (nx < 0 || nx >= SPATIAL_N || ny < 0 || ny >= SPATIAL_N) continue;
                for (int oi : creature_grid[ny * SPATIAL_N + nx]) {
                    Creature& obs = creatures[oi];
                    if (!obs.alive || obs.id == actor.id) continue;
                    float d2 = sqrf(obs.x - actor.x) + sqrf(obs.y - actor.y);
                    float range = obs.genome.vision_range * 0.75f;
                    if (d2 <= range * range) {
                        brain::observe_peer_interaction(obs, actor, target_features, act, outcome, punished, rewarded, tick_count, events);
                    }
                }
            }
        }
    }

    void perform_contact_interaction(
        Creature& c,
        Matter* target_m,
        Creature* target_c,
        float tx,
        float ty,
        float reach
    ) {
        uint8_t act = c.brain.current_action;
        c.brain.action_pulse = 1.0f;
        float outcome[OUTCOME_DIM] = {};
        bool learned_now = false;
        bool punished = false;
        bool rewarded = false;
        const float* obs_feat = c.brain.protos[c.brain.focus_proto].features;

        if (act == ACT_APPROACH) {
            c.brain.decision_cooldown = 0.0f;
            outcome[OUT_AROUSAL] = 0.05f;
            learned_now = true;
        } else if (act == ACT_GRASP && target_m && target_m->held_by_id < 0 && target_m->worn_by_id < 0) {
            if (c.held_left_id < 0) {
                c.held_left_id = static_cast<int32_t>(target_m->id);
                target_m->held_by_id = static_cast<int32_t>(c.id);
                outcome[OUT_AROUSAL] = 0.15f;
                learned_now = true;
            } else if (c.genome.hand_dexterity > 0.65f && c.held_right_id < 0 && static_cast<int32_t>(target_m->id) != c.held_left_id) {
                c.held_right_id = static_cast<int32_t>(target_m->id);
                target_m->held_by_id = static_cast<int32_t>(c.id);
                outcome[OUT_AROUSAL] = 0.15f;
                learned_now = true;
            }
        } else if (act == ACT_DROP && target_m && target_m->held_by_id == static_cast<int32_t>(c.id)) {
            target_m->held_by_id = -1;
            target_m->x = clampf(c.x + std::cos(c.heading) * (c.radius + 0.5f), 2.0f, WORLD_SIZE - 2.0f);
            target_m->y = clampf(c.y + std::sin(c.heading) * (c.radius + 0.5f), 2.0f, WORLD_SIZE - 2.0f);
            if (c.held_left_id == static_cast<int32_t>(target_m->id)) c.held_left_id = -1;
            if (c.held_right_id == static_cast<int32_t>(target_m->id)) c.held_right_id = -1;
            outcome[OUT_AROUSAL] = 0.05f;
            learned_now = true;
        } else if (act == ACT_INGEST) {
            // Case A: Infant nursing from lactating mother
            if (target_c && c.phys.stage == STAGE_INFANT && target_c->phys.lactation_reserve > 0.05f) {
                c.brain.contact_subkind = 3; // nursing
                c.brain.decision_cooldown = std::min(c.brain.decision_cooldown, 0.45f);
                float milk = std::min(0.18f, target_c->phys.lactation_reserve);
                target_c->phys.lactation_reserve -= milk * 0.4f;
                c.phys.hydration = std::min(1.0f, c.phys.hydration + milk * 1.4f);
                c.phys.glucose   = std::min(1.0f, c.phys.glucose + milk * 1.6f);
                c.phys.oxytocin  = std::min(1.0f, c.phys.oxytocin + 0.25f);
                target_c->phys.oxytocin = std::min(1.0f, target_c->phys.oxytocin + 0.22f);
                outcome[OUT_HYDRATION] = milk * 1.4f;
                outcome[OUT_ENERGY] = milk * 1.6f;
                outcome[OUT_OXYTOCIN] = 0.30f;
                learned_now = true;
                rewarded = true;
            }
            // Case B: Physical Matter ingestion
            else if (target_m && target_m->alive) {
                c.brain.contact_subkind = 2; // eating solid food
                c.brain.decision_cooldown = std::min(c.brain.decision_cooldown, 0.45f);
                float bite_frac = clampf(0.42f / std::max(0.25f, target_m->mass), 0.15f, 0.70f);
                IngestionResult res = chem::evaluate_ingestion(*target_m, c.genome, bite_frac);

                c.phys.hydration     = std::min(1.0f, c.phys.hydration + res.hydration_gain);
                c.phys.glucose       = std::min(1.0f, c.phys.glucose + res.glucose_gain + res.fat_gain * 0.5f);
                c.phys.adipose_fat   = std::min(1.0f, c.phys.adipose_fat + res.fat_gain * 0.5f);
                c.phys.muscle_mass   = std::min(1.0f, c.phys.muscle_mass + res.protein_gain * 0.35f);
                c.phys.toxin_load    = std::min(1.0f, c.phys.toxin_load + res.toxin_added);
                c.phys.pathogen_load = std::min(1.0f, c.phys.pathogen_load + res.pathogen_added);
                if (res.medicinal_heal > 0.01f) {
                    c.phys.pathogen_load = std::max(0.0f, c.phys.pathogen_load - res.medicinal_heal * 0.7f);
                    c.phys.bleeding_rate = std::max(0.0f, c.phys.bleeding_rate - res.medicinal_heal * 0.5f);
                    c.phys.integrity = std::min(1.0f, c.phys.integrity + res.medicinal_heal * 0.25f);
                }
                c.phys.integrity = std::max(0.10f, c.phys.integrity - res.discomfort_pain * 0.08f);

                target_m->nutrition_left = std::max(0.0f, target_m->nutrition_left - bite_frac);
                if (target_m->nutrition_left <= 0.03f && (target_m->chem.silicate + target_m->chem.metal) < 0.2f) {
                    if (c.held_left_id == static_cast<int32_t>(target_m->id)) c.held_left_id = -1;
                    if (c.held_right_id == static_cast<int32_t>(target_m->id)) c.held_right_id = -1;
                    target_m->alive = false;
                }

                outcome[OUT_HYDRATION] = res.hydration_gain * 2.8f;
                outcome[OUT_ENERGY]    = (res.glucose_gain + res.fat_gain + res.protein_gain * 0.6f) * 2.8f;
                outcome[OUT_WARMTH]    = res.warmth_delta;
                outcome[OUT_INTEGRITY] = -(res.toxin_added * 1.8f + res.pathogen_added * 1.1f + res.discomfort_pain * 1.4f) + res.medicinal_heal * 1.2f;
                outcome[OUT_AROUSAL]   = 0.25f;

                if (c.brain.protos[c.brain.focus_proto].confidence[ACT_INGEST] < 0.20f) {
                    if (outcome[OUT_ENERGY] > 0.15f) {
                        events.nutrition_discoveries++;
                        char buf[128];
                        std::snprintf(buf, sizeof(buf), "Creature #%u discovered nourishing matter via tasting.", c.id);
                        log_event(c.id, c.species_tag, 0, buf);
                    } else if (outcome[OUT_INTEGRITY] < -0.25f) {
                        events.toxin_aversions++;
                    }
                }
                if (res.was_cooked) {
                    events.cooked_ingestions++;
                }
                learned_now = true;
            }
            // Case C: Drinking surface liquid water OR grazing vegetation (only when actually targeting a terrain patch!)
            else if (c.brain.focus_matter_id < 0 && c.brain.focus_creature_id < 0) {
                WorldCell& wc_t = env.cell_at(tx, ty);
                WorldCell& wc_s = env.cell_at(c.x, c.y);
                WorldCell& wc = (wc_s.water_depth > 0.03f) ? wc_s : wc_t;
                if (wc.water_depth > 0.03f && c.phys.hydration < 0.96f) {
                    c.brain.contact_subkind = 1; // drinking surface water!
                    c.brain.decision_cooldown = std::min(c.brain.decision_cooldown, 0.45f);
                    c.phys.hydration = std::min(1.0f, c.phys.hydration + 0.36f);
                    c.phys.pathogen_load = std::min(1.0f, c.phys.pathogen_load + wc.water_pathogen * 0.05f);
                    outcome[OUT_HYDRATION] = 0.36f * 2.8f;
                    outcome[OUT_INTEGRITY] = -wc.water_pathogen * 0.15f;
                    outcome[OUT_AROUSAL]   = 0.20f;
                    if (c.brain.protos[c.brain.focus_proto].confidence[ACT_INGEST] < 0.20f) {
                        events.water_discoveries++;
                        char buf[128];
                        std::snprintf(buf, sizeof(buf), "Creature #%u discovered surface liquid quenches thirst.", c.id);
                        log_event(c.id, c.species_tag, 0, buf);
                    }
                    learned_now = true;
                } else if (wc_s.vegetation > 0.22f) {
                    c.brain.contact_subkind = 2; // grazing flora
                    c.brain.decision_cooldown = std::min(c.brain.decision_cooldown, 0.45f);
                    // Grazing ground flora: purely depends on cellulase_gut enzyme!
                    wc_s.vegetation = std::max(0.05f, wc_s.vegetation - 0.05f);
                    float herb_ok = (c.genome.cellulase_gut > 0.40f) ? 1.0f : 0.08f;
                    float gain = 0.28f * c.genome.cellulase_gut * herb_ok;
                    float fiber_pain = (c.genome.cellulase_gut < 0.35f) ? 0.26f : 0.0f;
                    c.phys.glucose = std::min(1.0f, c.phys.glucose + gain);
                    c.phys.hydration = std::min(1.0f, c.phys.hydration + 0.04f * herb_ok);
                    outcome[OUT_ENERGY] = gain * 2.5f;
                    outcome[OUT_HYDRATION] = 0.04f * herb_ok * 2.5f;
                    outcome[OUT_INTEGRITY] = -fiber_pain;
                    outcome[OUT_AROUSAL] = 0.12f;
                    if (gain > 0.08f && c.brain.protos[c.brain.focus_proto].confidence[ACT_INGEST] < 0.20f) {
                        events.nutrition_discoveries++;
                    }
                    learned_now = true;
                } else {
                    c.brain.decision_cooldown = 0.0f;
                }
            } else {
                // Targeted matter/creature vanished -> re-evaluate immediately!
                c.brain.decision_cooldown = 0.0f;
            }
        } else if (act == ACT_DRAPE && target_m && target_m->alive && target_m->flexibility >= 0.45f) {
            if (c.worn_cover_id == static_cast<int32_t>(target_m->id)) {
                // Shed / remove worn covering
                target_m->worn_by_id = -1;
                target_m->x = clampf(c.x + rng.range(-0.6f, 0.6f), 2.0f, WORLD_SIZE - 2.0f);
                target_m->y = clampf(c.y + rng.range(-0.6f, 0.6f), 2.0f, WORLD_SIZE - 2.0f);
                c.worn_cover_id = -1;
            } else {
                if (c.worn_cover_id >= 0) {
                    if (Matter* old_w = find_matter(c.worn_cover_id)) { old_w->worn_by_id = -1; }
                }
                if (c.held_left_id == static_cast<int32_t>(target_m->id)) c.held_left_id = -1;
                if (c.held_right_id == static_cast<int32_t>(target_m->id)) c.held_right_id = -1;
                target_m->held_by_id = -1;
                target_m->worn_by_id = static_cast<int32_t>(c.id);
                c.worn_cover_id = static_cast<int32_t>(target_m->id);
                events.coverings_draped++;
            }
            // Set delayed thermal comfort attribution so creature feels whether covering helped or overheated it!
            c.brain.pending_outcome = true;
            c.brain.pending_proto = c.brain.focus_proto;
            c.brain.pending_action = ACT_DRAPE;
            c.brain.pending_other_id = -1;
            c.brain.pending_timer = 3.5f;
            c.brain.baseline_hydration = c.phys.hydration;
            c.brain.baseline_energy = c.phys.glucose + c.phys.adipose_fat;
            c.brain.baseline_warmth = physiology::effective_warmth_comfort(c.phys.core_temp_k);
            c.brain.baseline_integrity = c.phys.integrity;
            c.brain.baseline_oxytocin = c.phys.oxytocin;
        } else if (act == ACT_WORK_RUB) {
            c.brain.decision_cooldown = std::min(c.brain.decision_cooldown, 0.45f);
            Matter* left = find_matter(c.held_left_id);
            Matter* right = find_matter(c.held_right_id);
            Matter* a = left ? left : right;
            Matter* b = (left && right) ? right : target_m;
            if (a && b && a != b && a->alive && b->alive) {
                float pre_t = a->temperature_k;
                uint32_t prev_fires = events.fires_ignited;
                uint32_t prev_binds = events.composite_bindings;

                float amb_light = clampf(0.15f + 0.85f * env.global_solar, 0.12f, 1.0f);
                float fa[SENSORY_DIM], fb[SENSORY_DIM];
                brain::extract_sensory_matter(*a, c, amb_light, fa);
                brain::extract_sensory_matter(*b, c, amb_light, fb);
                uint16_t pa = brain::match_or_create_proto(c, fa, tick_count, true);
                uint16_t pb = brain::match_or_create_proto(c, fb, tick_count, true);

                // Look for nearby flexible fiber if binding two rigid parts
                Matter* near_fib = nullptr;
                for (Matter& fm : matters) {
                    if (fm.alive && &fm != a && &fm != b && fm.held_by_id < 0 && fm.flexibility > 0.55f) {
                        if (sqrf(fm.x - c.x) + sqrf(fm.y - c.y) < 9.0f) { near_fib = &fm; break; }
                    }
                }

                bool bound = chem::apply_work_together(*a, *b, c.genome.hand_dexterity, 1.0f, near_fib != nullptr, near_fib, events);
                if (!b->alive && c.held_right_id == static_cast<int32_t>(b->id)) c.held_right_id = -1;
                if (!b->alive && c.held_left_id == static_cast<int32_t>(b->id)) c.held_left_id = -1;

                float post_feat[SENSORY_DIM];
                brain::extract_sensory_matter(*a, c, amb_light, post_feat);
                uint16_t p_out = brain::match_or_create_proto(c, post_feat, tick_count, true);
                if (p_out != pa) {
                    brain::record_causal_transition(c, pa, ACT_WORK_RUB, pb, p_out);
                }

                if (events.fires_ignited > prev_fires) {
                    char buf[128];
                    std::snprintf(buf, sizeof(buf), "Creature #%u ignited fire via mechanical friction!", c.id);
                    log_event(c.id, c.species_tag, 1, buf);
                }
                if (bound || events.composite_bindings > prev_binds) {
                    char buf[128];
                    std::snprintf(buf, sizeof(buf), "Creature #%u bound physical matter into a composite tool.", c.id);
                    log_event(c.id, c.species_tag, 1, buf);
                }
                outcome[OUT_WARMTH] = (a->temperature_k - pre_t) * 0.005f;
                outcome[OUT_AROUSAL] = (bound || a->burn_rate > 0.1f) ? 0.55f : 0.18f;
                learned_now = true;
            }
        } else if (act == ACT_STRIKE) {
            Matter* striker = find_matter(c.held_left_id);
            if (!striker) striker = find_matter(c.held_right_id);
            float scale = physiology::life_stage_scale(c.phys);
            float strike_force = (0.45f + 0.55f * c.phys.muscle_mass) * scale * (0.6f + 0.4f * c.genome.jaw_force);

            if (target_m && target_m->alive) {
                uint32_t prev_frac = events.stone_fractures;
                float amb_light = clampf(0.15f + 0.85f * env.global_solar, 0.12f, 1.0f);
                float f_before[SENSORY_DIM];
                brain::extract_sensory_matter(*target_m, c, amb_light, f_before);
                uint16_t p_before = brain::match_or_create_proto(c, f_before, tick_count, true);

                size_t prev_spawn = spawn_queue.size();
                chem::apply_matter_strike(striker, *target_m, strike_force, spawn_queue, next_matter_id, rng, events);
                if (spawn_queue.size() > prev_spawn) {
                    float f_new[SENSORY_DIM];
                    brain::extract_sensory_matter(spawn_queue.back(), c, amb_light, f_new);
                    uint16_t p_new = brain::match_or_create_proto(c, f_new, tick_count, true);
                    brain::record_causal_transition(c, p_before, ACT_STRIKE, 0xFFFF, p_new);
                    outcome[OUT_AROUSAL] = 0.65f;
                    if (events.stone_fractures > prev_frac) {
                        char buf[128];
                        std::snprintf(buf, sizeof(buf), "Creature #%u fractured mineral rock into a sharp edge!", c.id);
                        log_event(c.id, c.species_tag, 1, buf);
                    }
                } else {
                    outcome[OUT_AROUSAL] = 0.12f;
                }
                learned_now = true;
            } else if (target_c && target_c->alive) {
                // Physical combat / hunting mechanics: levered reach * sharpness * mass / area!
                float weapon_sharp = striker ? striker->sharpness : c.genome.claw_sharpness;
                float weapon_mass  = striker ? striker->mass : (c.body_mass * 0.08f);
                float weapon_reach = striker ? striker->length_reach : 0.45f;
                float dmg = (0.06f + 0.16f * strike_force) * (1.0f + 1.8f * weapon_sharp + 0.4f * weapon_reach + 0.15f * weapon_mass);
                dmg *= clampf(35.0f / std::max(8.0f, target_c->body_mass), 0.35f, 1.6f);

                target_c->phys.integrity = std::max(0.0f, target_c->phys.integrity - dmg);
                target_c->phys.bleeding_rate = std::min(1.0f, target_c->phys.bleeding_rate + weapon_sharp * 0.35f);
                target_c->phys.cortisol = std::min(1.0f, target_c->phys.cortisol + 0.45f);
                events.violent_strikes++;

                // Victim updates social trust/fear & learns pain from attacker
                if (SocialEdge* ve = brain::find_or_create_social(*target_c, c.id, c.social_pheromone, tick_count)) {
                    ve->trust = std::max(-1.0f, ve->trust - 0.32f);
                    ve->fear  = std::min(1.0f, ve->fear + 0.35f);
                    ve->familiarity = std::min(1.0f, ve->familiarity + 0.25f);
                }
                // Victim emits distress vocalization
                target_c->brain.is_vocalizing = true;
                target_c->brain.vocal_timer = 1.4f;
                target_c->brain.vocal_intensity = 0.9f;

                if (!target_c->alive || target_c->phys.integrity < 0.08f) {
                    outcome[OUT_ENERGY] = 0.35f; // carcass prize available!
                    outcome[OUT_AROUSAL] = 0.50f;
                } else {
                    // Risk of counter-kick/bite injury!
                    float counter = target_c->genome.jaw_force * 0.08f;
                    c.phys.integrity = std::max(0.0f, c.phys.integrity - counter);
                    outcome[OUT_INTEGRITY] = -counter * 2.0f;
                    outcome[OUT_AROUSAL] = 0.30f;
                }
                punished = true;
                learned_now = true;
            }
        } else if (act == ACT_SOCIAL_GROOM && target_c && target_c->alive) {
            c.brain.decision_cooldown = std::min(c.brain.decision_cooldown, 0.45f);
            target_c->heading = std::atan2(c.y - target_c->y, c.x - target_c->x);
            // Affiliative grooming & optional food sharing if holding consumable matter!
            float oxy_gain = 0.18f * c.genome.oxytocin_gain;
            c.phys.oxytocin = std::min(1.0f, c.phys.oxytocin + oxy_gain);
            target_c->phys.oxytocin = std::min(1.0f, target_c->phys.oxytocin + 0.20f * target_c->genome.oxytocin_gain);
            target_c->phys.cortisol = std::max(0.0f, target_c->phys.cortisol - 0.12f);

            // Share held edible food only if target actually needs it and isn't already holding food
            Matter* held = find_matter(c.held_left_id);
            if (!held) held = find_matter(c.held_right_id);
            if (held && (held->chem.carbohydrate + held->chem.protein + held->chem.lipid) > 0.25f
                && target_c->held_left_id < 0
                && (c.phys.glucose > target_c->phys.glucose + 0.12f || target_c->phys.stage == STAGE_INFANT)) {
                if (c.held_left_id == static_cast<int32_t>(held->id)) c.held_left_id = -1;
                if (c.held_right_id == static_cast<int32_t>(held->id)) c.held_right_id = -1;
                held->held_by_id = -1;
                held->x = target_c->x;
                held->y = target_c->y;
                if (target_c->held_left_id < 0) {
                    target_c->held_left_id = static_cast<int32_t>(held->id);
                    held->held_by_id = static_cast<int32_t>(target_c->id);
                }
                events.social_sharings++;
                oxy_gain += 0.15f;
            }

            if (SocialEdge* e1 = brain::find_or_create_social(c, target_c->id, target_c->social_pheromone, tick_count)) {
                e1->trust = std::min(1.0f, e1->trust + 0.16f);
                e1->affection = std::min(1.0f, e1->affection + 0.18f);
                e1->fear = std::max(0.0f, e1->fear - 0.12f);
                e1->familiarity = std::min(1.0f, e1->familiarity + 0.18f);
            }
            if (SocialEdge* e2 = brain::find_or_create_social(*target_c, c.id, c.social_pheromone, tick_count)) {
                bool was_low = (e2->affection < 0.45f);
                e2->trust = std::min(1.0f, e2->trust + 0.18f);
                e2->affection = std::min(1.0f, e2->affection + 0.20f);
                e2->fear = std::max(0.0f, e2->fear - 0.15f);
                e2->familiarity = std::min(1.0f, e2->familiarity + 0.20f);
                if (was_low && e2->affection >= 0.45f && target_c->species_tag != c.species_tag) {
                    events.cross_species_bonds++;
                    char buf[128];
                    std::snprintf(buf, sizeof(buf), "Cross-species social bond formed between #%u and #%u!", c.id, target_c->id);
                    log_event(c.id, c.species_tag, 2, buf);
                }
            }
            outcome[OUT_OXYTOCIN] = oxy_gain * 2.2f;
            outcome[OUT_AROUSAL]  = 0.15f;
            rewarded = true;
            learned_now = true;
        } else if (act == ACT_MATE && target_c && target_c->alive) {
            if (c.species_tag == target_c->species_tag
                && c.phys.stage == STAGE_ADULT && target_c->phys.stage == STAGE_ADULT
                && c.phys.is_female != target_c->phys.is_female) {
                Creature* female = c.phys.is_female ? &c : target_c;
                Creature* male   = c.phys.is_female ? target_c : &c;
                const SocialEdge* fe = brain::get_social(*female, male->id);
                float fear_block = fe ? fe->fear : 0.0f;
                if (!female->phys.is_pregnant && female->phys.repro_hormone > 0.32f && fear_block < 0.45f) {
                    female->phys.is_pregnant = true;
                    female->phys.gestation_progress = 0.01f;
                    female->phys.mate_father_id = male->id;
                    female->phys.embryo_genome = genetics::recombine_and_mutate(
                        female->genome, male->genome, config.mutation_rate, config.mutation_scale, rng);
                    female->phys.has_embryo = true;
                    female->phys.oxytocin = std::min(1.0f, female->phys.oxytocin + 0.28f);
                    male->phys.oxytocin   = std::min(1.0f, male->phys.oxytocin + 0.24f);
                    female->phys.repro_hormone = 0.04f;
                    male->phys.repro_hormone   = 0.05f; // natural post-intimacy refractory satiety
                    // Synchronize mutual physical intimacy posture smoothly once (~3.5s)
                    c.brain.action_timer = 4.0f;
                    c.brain.decision_cooldown = 3.5f;
                    target_c->brain.current_action = ACT_MATE;
                    target_c->brain.focus_creature_id = static_cast<int32_t>(c.id);
                    target_c->brain.focus_x = c.x;
                    target_c->brain.focus_y = c.y;
                    target_c->brain.in_contact = true;
                    target_c->brain.action_pulse = 1.0f;
                    target_c->brain.action_timer = 4.0f;
                    target_c->brain.decision_cooldown = 3.5f;
                    target_c->heading = std::atan2(c.y - target_c->y, c.x - target_c->x);
                    if (SocialEdge* e1 = brain::find_or_create_social(c, target_c->id, target_c->social_pheromone, tick_count)) {
                        e1->affection = std::min(1.0f, e1->affection + 0.22f);
                        e1->trust = std::min(1.0f, e1->trust + 0.14f);
                    }
                    outcome[OUT_OXYTOCIN] = 0.35f;
                    outcome[OUT_AROUSAL]  = 0.40f;
                    rewarded = true;
                    learned_now = true;
                } else {
                    // Partner already pregnant, fearful, or not hormonally receptive -> respect boundary and move on
                    c.phys.repro_hormone = std::max(0.15f, c.phys.repro_hormone - 0.12f);
                    c.brain.decision_cooldown = 0.15f;
                    outcome[OUT_OXYTOCIN] = -0.05f;
                    learned_now = true;
                }
            }
        }

        if (learned_now) {
            brain::learn_from_outcome(
                c, c.brain.focus_proto, act, outcome, c.brain.focus_creature_id, env.sim_time_sec, rng);
            broadcast_observation(c, obs_feat, act, outcome, punished, rewarded);
        }
        (void)reach;
    }

    void replenish_ecology() {
        // Count edible biomass independently from inert stones/branches so stones NEVER starve the biosphere!
        int edible_count = 0;
        for (const auto& m : matters) {
            if (!m.alive) continue;
            if (m.origin_tag == MAT_FRUIT_BERRY || m.origin_tag == MAT_TUBER
                || m.origin_tag == MAT_NUT_SEED || m.origin_tag == MAT_HERB_MEDICINE
                || m.origin_tag == MAT_MEAT || m.origin_tag == MAT_CARCASS) {
                edible_count++;
            }
        }

        // Biological seed/tuber germination on moist fertile ground (emergent gardens!)
        for (size_t i = 0; i < matters.size() && edible_count < 520 && matters.size() < MAX_MATTER_CAP - 30; ++i) {
            const Matter& m = matters[i];
            if (!m.alive || m.held_by_id >= 0 || m.age_sec < 65.0f) continue;
            if (m.origin_tag == MAT_FRUIT_BERRY || m.origin_tag == MAT_TUBER || m.origin_tag == MAT_NUT_SEED) {
                const WorldCell& wc = env.cell_at(m.x, m.y);
                if (wc.water_depth < 0.15f && wc.soil_moisture > 0.40f && rng.uniform01() < 0.020f) {
                    float gx = clampf(m.x + rng.range(-2.4f, 2.4f), 8.0f, WORLD_SIZE - 8.0f);
                    float gy = clampf(m.y + rng.range(-2.4f, 2.4f), 8.0f, WORLD_SIZE - 8.0f);
                    if (m.origin_tag == MAT_FRUIT_BERRY) matters.push_back(chem::make_berry(next_matter_id++, gx, gy, rng));
                    else if (m.origin_tag == MAT_TUBER) matters.push_back(chem::make_tuber(next_matter_id++, gx, gy, rng));
                    else matters.push_back(chem::make_nut(next_matter_id++, gx, gy, rng));
                    edible_count++;
                }
            }
        }

        // Recycle stale unheld inert detritus if near capacity so inert clutter can never starve the biosphere
        if (edible_count < 540 && matters.size() >= MAX_MATTER_CAP - 60) {
            int recycled = 0;
            for (auto& m : matters) {
                if (recycled >= 40) break;
                if (!m.alive || m.held_by_id >= 0 || m.worn_by_id >= 0 || m.is_composite || m.burn_rate > 0.01f) continue;
                if (m.age_sec > 240.0f && (m.origin_tag == MAT_WOOD_BRANCH || m.origin_tag == MAT_FIBER_VINE || m.origin_tag == MAT_LEAF_BROAD || m.origin_tag == MAT_FUNGUS_TOXIC)) {
                    m.alive = false;
                    recycled++;
                }
            }
        }

        // Continuous botanical regrowth across fertile biomes & river valleys (ensures edible food never goes extinct!)
        int spawn_budget = (edible_count < 540) ? 38 : 8;
        for (int k = 0; k < spawn_budget && matters.size() < MAX_MATTER_CAP - 10; ++k) {
            float x = (k % 2 == 0) ? rng.range(260.0f, 780.0f) : rng.range(16.0f, WORLD_SIZE - 16.0f);
            float y = (k % 2 == 0) ? rng.range(280.0f, 780.0f) : rng.range(16.0f, WORLD_SIZE - 16.0f);
            const WorldCell& cell = env.cell_at(x, y);
            if (cell.water_depth > 0.20f || cell.vegetation < 0.18f) continue;

            float r = rng.uniform01();
            if (edible_count < 600) {
                if (r < 0.54f) matters.push_back(chem::make_berry(next_matter_id++, x, y, rng));
                else if (r < 0.84f) matters.push_back(chem::make_tuber(next_matter_id++, x, y, rng));
                else if (r < 0.94f) matters.push_back(chem::make_nut(next_matter_id++, x, y, rng));
                else matters.push_back(chem::make_medicinal_herb(next_matter_id++, x, y, rng));
                edible_count++;
            } else if (matters.size() < 1300) {
                if (r < 0.35f) matters.push_back(chem::make_branch(next_matter_id++, x, y, rng));
                else if (r < 0.65f) matters.push_back(chem::make_fiber(next_matter_id++, x, y, rng));
                else if (r < 0.85f) matters.push_back(chem::make_broad_leaf(next_matter_id++, x, y, rng));
                else matters.push_back(chem::make_toxic_fungus(next_matter_id++, x, y, rng));
            }
        }
    }
};

} // namespace cosmogen
