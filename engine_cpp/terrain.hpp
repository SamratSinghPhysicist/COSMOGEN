#pragma once

#include "types.hpp"
#include <vector>

namespace cosmogen {

class EnvironmentField {
public:
    std::vector<WorldCell> cells;
    std::vector<float>     scratch_a;
    std::vector<float>     scratch_b;

    float sim_time_sec    = 0.0f;
    float time_of_day     = 0.35f; // start mid-morning (0..1)
    float season_phase    = 0.25f; // spring (0..1)
    float rain_intensity  = 0.0f;  // 0..1 global/regional weather front
    float wind_x          = 0.8f;
    float wind_y          = 0.3f;
    float global_solar    = 0.8f;
    float ambient_bias_k  = 0.0f;

    EnvironmentField() {
        cells.resize(GRID_N * GRID_N);
        scratch_a.resize(GRID_N * GRID_N, 0.0f);
        scratch_b.resize(GRID_N * GRID_N, 0.0f);
    }

    inline int idx(int gx, int gy) const {
        gx = std::clamp(gx, 0, GRID_N - 1);
        gy = std::clamp(gy, 0, GRID_N - 1);
        return gy * GRID_N + gx;
    }

    inline void world_to_grid(float wx, float wy, int& gx, int& gy) const {
        gx = std::clamp(static_cast<int>(wx / CELL_SIZE), 0, GRID_N - 1);
        gy = std::clamp(static_cast<int>(wy / CELL_SIZE), 0, GRID_N - 1);
    }

    inline WorldCell& cell_at(float wx, float wy) {
        int gx, gy;
        world_to_grid(wx, wy, gx, gy);
        return cells[gy * GRID_N + gx];
    }

    inline const WorldCell& cell_at(float wx, float wy) const {
        int gx, gy;
        world_to_grid(wx, wy, gx, gy);
        return cells[gy * GRID_N + gx];
    }

    // Smooth bilinear sample of temperature, water_depth, elevation, or scent
    float sample_elevation(float wx, float wy) const {
        float fx = clampf(wx / CELL_SIZE - 0.5f, 0.0f, static_cast<float>(GRID_N - 1));
        float fy = clampf(wy / CELL_SIZE - 0.5f, 0.0f, static_cast<float>(GRID_N - 1));
        int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
        int x1 = std::min(x0 + 1, GRID_N - 1), y1 = std::min(y0 + 1, GRID_N - 1);
        float tx = fx - x0, ty = fy - y0;
        float e00 = cells[y0 * GRID_N + x0].elevation;
        float e10 = cells[y0 * GRID_N + x1].elevation;
        float e01 = cells[y1 * GRID_N + x0].elevation;
        float e11 = cells[y1 * GRID_N + x1].elevation;
        return lerpf(lerpf(e00, e10, tx), lerpf(e01, e11, tx), ty);
    }

    float sample_temperature(float wx, float wy) const {
        return cell_at(wx, wy).temperature_k;
    }

    float sample_water_depth(float wx, float wy) const {
        return cell_at(wx, wy).water_depth;
    }

    void add_scent(float wx, float wy, int channel, float amount) {
        if (channel < 0 || channel >= 4) return;
        WorldCell& c = cell_at(wx, wy);
        c.scent[channel] = std::min(10.0f, c.scent[channel] + amount);
    }

    void add_heat(float wx, float wy, float delta_temp_k) {
        int gx, gy;
        world_to_grid(wx, wy, gx, gy);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int nx = std::clamp(gx + dx, 0, GRID_N - 1);
                int ny = std::clamp(gy + dy, 0, GRID_N - 1);
                float w = (dx == 0 && dy == 0) ? 1.0f : 0.35f;
                cells[ny * GRID_N + nx].temperature_k =
                    std::min(1400.0f, cells[ny * GRID_N + nx].temperature_k + delta_temp_k * w);
            }
        }
    }

    // Deterministic 2D value noise for procedural geology
    static inline float hash2(int x, int y, uint64_t seed) {
        uint64_t h = static_cast<uint64_t>(x) * 374761393ULL
                   + static_cast<uint64_t>(y) * 668265263ULL
                   + seed * 1442695040888963407ULL;
        h = (h ^ (h >> 13)) * 1274126177ULL;
        h ^= (h >> 16);
        return static_cast<float>(h & 0xFFFFFF) / static_cast<float>(0x1000000);
    }

    static float value_noise(float x, float y, uint64_t seed) {
        int xi = static_cast<int>(std::floor(x));
        int yi = static_cast<int>(std::floor(y));
        float tx = x - xi, ty = y - yi;
        float sx = tx * tx * (3.0f - 2.0f * tx);
        float sy = ty * ty * (3.0f - 2.0f * ty);
        float v00 = hash2(xi, yi, seed);
        float v10 = hash2(xi + 1, yi, seed);
        float v01 = hash2(xi, yi + 1, seed);
        float v11 = hash2(xi + 1, yi + 1, seed);
        return lerpf(lerpf(v00, v10, sx), lerpf(v01, v11, sx), sy);
    }

    static float fbm(float x, float y, uint64_t seed, int octaves = 4) {
        float sum = 0.0f, amp = 0.5f, freq = 1.0f, norm = 0.0f;
        for (int i = 0; i < octaves; ++i) {
            sum += amp * value_noise(x * freq, y * freq, seed + static_cast<uint64_t>(i * 97));
            norm += amp;
            amp *= 0.5f;
            freq *= 2.05f;
        }
        return sum / norm;
    }

    void generate(const WorldConfig& cfg) {
        ambient_bias_k = cfg.ambient_temp_bias_k;
        sim_time_sec   = 0.0f;
        time_of_day    = 0.35f;
        season_phase   = 0.25f;

        for (int gy = 0; gy < GRID_N; ++gy) {
            float ny = static_cast<float>(gy) / GRID_N; // 0 = warm south, 1 = cold north
            for (int gx = 0; gx < GRID_N; ++gx) {
                float nx = static_cast<float>(gx) / GRID_N;
                WorldCell& c = cells[gy * GRID_N + gx];

                // Base elevation: northern highlands (ny -> 1) + rocky eastern ridge + central valley
                float noise_macro = fbm(nx * 4.5f, ny * 4.5f, cfg.seed, 4);
                float noise_detail = fbm(nx * 14.0f, ny * 14.0f, cfg.seed ^ 0xABCDEFULL, 3);
                float north_slope = std::pow(ny, 1.55f) * 46.0f;
                float east_ridge  = std::pow(std::max(0.0f, nx - 0.65f) / 0.35f, 1.4f) * 28.0f;

                // Carve winding river channel from NW highlands (0.22, 0.88) to Central-South Lake (0.52, 0.28)
                float river_x = 0.25f + 0.28f * (1.0f - ny) + 0.06f * std::sin(ny * 12.0f + 0.5f);
                float dist_river = std::abs(nx - river_x);
                float river_carve = 13.0f * std::exp(-(dist_river * dist_river) / (2.0f * 0.032f * 0.032f));

                // Carve lowland lake basin around (0.54, 0.26)
                float dx_lake = nx - 0.54f;
                float dy_lake = ny - 0.26f;
                float dist_lake2 = dx_lake * dx_lake + dy_lake * dy_lake;
                float lake_carve = 18.0f * std::exp(-dist_lake2 / (2.0f * 0.095f * 0.095f));

                // Carve natural spring ponds in outlying biomes so wildlife can sustain across the whole map
                auto pond_carve = [&](float px, float py, float rad) {
                    float d2 = (nx - px) * (nx - px) + (ny - py) * (ny - py);
                    return 12.0f * std::exp(-d2 / (2.0f * rad * rad));
                };
                float ponds = pond_carve(0.20f, 0.25f, 0.040f)
                            + pond_carve(0.80f, 0.30f, 0.040f)
                            + pond_carve(0.76f, 0.72f, 0.040f)
                            + pond_carve(0.24f, 0.70f, 0.038f);

                float elev = 12.0f + north_slope + east_ridge
                           + (noise_macro - 0.45f) * 24.0f
                           + (noise_detail - 0.5f) * 5.0f
                           - river_carve - lake_carve - ponds;
                elev = std::max(1.0f, elev);
                c.elevation = elev;

                // Initial surface water in river channel, lake basin, and springs
                float water = 0.0f;
                if (dist_river < 0.026f && ny < 0.90f) {
                    water = std::max(water, 1.2f * (1.0f - dist_river / 0.026f));
                }
                if (elev < 9.2f) {
                    water = std::max(water, 9.2f - elev);
                }
                if (ponds > 5.5f) {
                    water = std::max(water, 0.85f);
                }
                c.water_depth = water;
                c.water_flow = (dist_river < 0.03f && elev >= 8.5f) ? 0.8f : 0.05f;
                c.water_pathogen = (c.water_flow > 0.3f) ? 0.02f : 0.08f;

                // Soil moisture spreads near water + moderate rainfall retention
                float near_water = (water > 0.05f) ? 1.0f
                    : std::exp(-(dist_river * dist_river) / (2.0f * 0.09f * 0.09f));
                c.soil_moisture = clampf(0.22f + 0.65f * near_water + 0.15f * (1.0f - ny), 0.05f, 1.0f);

                // Soil nutrients & vegetation (lush in temperate mid-elevation valley, sparse in high rocky alpine)
                float alpine_penalty = clampf((elev - 34.0f) / 28.0f, 0.0f, 0.95f);
                c.nutrients = clampf(0.35f + 0.45f * near_water + 0.2f * noise_macro - 0.3f * alpine_penalty, 0.05f, 1.0f);
                c.vegetation = (water > 0.35f) ? 0.05f
                    : clampf(c.soil_moisture * c.nutrients * 1.35f * (1.0f - alpine_penalty), 0.02f, 1.0f);

                // Temperature baseline (latitude + altitude lapse rate)
                float lat_temp = lerpf(304.0f, 276.0f, ny); // 31 C south -> 3 C far north
                float alt_lapse = -0.35f * std::max(0.0f, elev - 10.0f);
                c.temperature_k = lat_temp + alt_lapse + ambient_bias_k;
                c.sunlight = 0.7f;
                for (int s = 0; s < 4; ++s) c.scent[s] = 0.0f;
            }
        }
    }

    // Continuous time step for sun, weather, water flow, vegetation & scent fields
    void step(float dt, const WorldConfig& cfg, FastRng& rng, int tick_count) {
        sim_time_sec += dt;
        time_of_day = std::fmod(sim_time_sec / std::max(10.0f, cfg.day_length_sec) + 0.35f, 1.0f);
        season_phase = std::fmod(sim_time_sec / (cfg.day_length_sec * cfg.year_days) + 0.25f, 1.0f);

        // Diurnal solar curve (peaks at 0.5 noon, dark at 0.0/1.0 midnight)
        float sun_angle = (time_of_day - 0.25f) * 2.0f * PI;
        float diurnal_sun = std::max(0.0f, std::sin(sun_angle));
        float seasonal_tilt = std::sin(season_phase * 2.0f * PI); // +1 summer, -1 winter
        global_solar = diurnal_sun * (0.85f + 0.15f * seasonal_tilt);

        // Smooth wind & weather front evolution
        if ((tick_count % 20) == 0) {
            wind_x = clampf(wind_x + rng.normal(0.0f, 0.08f), -2.5f, 2.5f);
            wind_y = clampf(wind_y + rng.normal(0.0f, 0.08f), -2.5f, 2.5f);
            float rain_target = (std::sin(sim_time_sec * 0.008f) > 0.65f) ? 0.6f : 0.0f;
            rain_intensity = lerpf(rain_intensity, rain_target, 0.05f);
        }

        // Update environmental fields every 5th tick (dt_env = 5 * dt) to keep CPU < 0.3ms
        if ((tick_count % 5) != 0) return;
        float dt_env = dt * 5.0f;

        // 1. Update local temperature, evaporation, rain, vegetation growth
        for (int gy = 0; gy < GRID_N; ++gy) {
            float ny = static_cast<float>(gy) / GRID_N;
            float base_lat_k = lerpf(304.5f, 278.5f, ny) + seasonal_tilt * (3.0f + 5.5f * ny);
            for (int gx = 0; gx < GRID_N; ++gx) {
                WorldCell& c = cells[gy * GRID_N + gx];
                c.sunlight = global_solar * (1.0f - 0.55f * rain_intensity);
                float diurnal_swing = (diurnal_sun - 0.32f) * 11.0f * (1.0f - 0.4f * rain_intensity);
                float water_buffer = (c.water_depth > 0.1f) ? 0.45f : 1.0f;
                float target_k = base_lat_k - 0.34f * std::max(0.0f, c.elevation - 10.0f)
                               + diurnal_swing * water_buffer + ambient_bias_k;
                // Thermal relaxation toward local radiative equilibrium (preserves local fires!)
                float relax = std::min(0.6f, dt_env * 0.035f);
                c.temperature_k = lerpf(c.temperature_k, target_k, relax);

                // Rain replenishment & solar evaporation
                if (rain_intensity > 0.05f) {
                    float rain_add = rain_intensity * 0.004f * dt_env;
                    c.water_depth = std::min(6.0f, c.water_depth + rain_add * 0.35f);
                    c.soil_moisture = std::min(1.0f, c.soil_moisture + rain_add * 4.0f);
                }
                // Headwater spring recharge in NW river source
                float nx = static_cast<float>(gx) / GRID_N;
                if (ny > 0.78f && ny < 0.88f && std::abs(nx - 0.28f) < 0.03f) {
                    c.water_depth = std::max(c.water_depth, 0.95f);
                    c.water_flow = 0.9f;
                }

                float evap = std::max(0.0f, (c.temperature_k - 275.0f) / 40.0f) * (0.3f + 0.7f * c.sunlight) * 0.00045f * dt_env;
                c.water_depth = std::max(0.0f, c.water_depth - evap);
                if (c.water_depth > 0.02f) {
                    c.soil_moisture = std::min(1.0f, c.soil_moisture + 0.04f * dt_env);
                } else {
                    c.soil_moisture = std::max(0.03f, c.soil_moisture - evap * 1.4f);
                }

                // Vegetation growth driven by sunlight, moisture, nutrients, and survivable temp
                if (c.water_depth < 0.30f) {
                    float temp_ok = clampf((c.temperature_k - 274.0f) / 16.0f, 0.0f, 1.0f);
                    float growth = 0.0035f * c.soil_moisture * c.nutrients * (0.25f + 0.75f * c.sunlight) * temp_ok * dt_env;
                    c.vegetation = clampf(c.vegetation + growth * (1.0f - c.vegetation), 0.01f, 1.0f);
                } else {
                    c.vegetation = std::max(0.0f, c.vegetation - 0.01f * dt_env);
                }

                // Water pathogen clearance if flowing, gentle low microbe level in natural ponds
                if (c.water_depth > 0.01f) {
                    float target_path = (c.water_flow > 0.25f) ? 0.01f : 0.04f;
                    c.water_pathogen = lerpf(c.water_pathogen, target_path, 0.02f * dt_env);
                    if (c.water_depth > 0.06f) {
                        c.scent[2] = std::min(6.0f, c.scent[2] + 0.22f * dt_env); // damp river vapor plume
                    }
                }
            }
        }

        // 2. Downhill surface water flux (only on wet cells)
        std::fill(scratch_a.begin(), scratch_a.end(), 0.0f);
        for (int gy = 1; gy < GRID_N - 1; ++gy) {
            for (int gx = 1; gx < GRID_N - 1; ++gx) {
                int i = gy * GRID_N + gx;
                float w = cells[i].water_depth;
                if (w <= 0.02f) {
                    cells[i].water_flow *= 0.9f;
                    continue;
                }
                float h_here = cells[i].elevation + w;
                int best_n = i;
                float best_h = h_here;
                const int offs[4] = {-1, 1, -GRID_N, GRID_N};
                for (int k = 0; k < 4; ++k) {
                    int ni = i + offs[k];
                    float nh = cells[ni].elevation + cells[ni].water_depth;
                    if (nh < best_h) {
                        best_h = nh;
                        best_n = ni;
                    }
                }
                if (best_n != i) {
                    float flux = std::min(w * 0.25f, (h_here - best_h) * 0.12f * dt_env);
                    scratch_a[i] -= flux;
                    scratch_a[best_n] += flux;
                    cells[i].water_flow = lerpf(cells[i].water_flow, clampf(flux * 15.0f, 0.1f, 1.0f), 0.2f);
                } else {
                    cells[i].water_flow *= 0.92f;
                }
            }
        }
        for (int i = 0; i < GRID_N * GRID_N; ++i) {
            cells[i].water_depth = clampf(cells[i].water_depth + scratch_a[i], 0.0f, 8.0f);
        }

        // 3. 4-channel Chemical Scent Plume Diffusion + Decay (channel 2 humidity/smoke & 0/1 food aromas spread far)
        for (int ch = 0; ch < 4; ++ch) {
            float diff_w = (ch == 2 || ch == 3) ? 0.36f : 0.32f;
            float decay_k = (ch == 2) ? -0.022f : ((ch <= 1) ? -0.026f : -0.045f);
            float decay_rate = std::exp(decay_k * dt_env);
            for (int gy = 1; gy < GRID_N - 1; ++gy) {
                for (int gx = 1; gx < GRID_N - 1; ++gx) {
                    int i = gy * GRID_N + gx;
                    float avg = 0.25f * (cells[i - 1].scent[ch] + cells[i + 1].scent[ch]
                                       + cells[i - GRID_N].scent[ch] + cells[i + GRID_N].scent[ch]);
                    scratch_b[i] = lerpf(cells[i].scent[ch], avg, diff_w) * decay_rate;
                }
            }
            for (int gy = 1; gy < GRID_N - 1; ++gy) {
                for (int gx = 1; gx < GRID_N - 1; ++gx) {
                    int i = gy * GRID_N + gx;
                    cells[i].scent[ch] = scratch_b[i];
                }
            }
        }
    }
};

} // namespace cosmogen
