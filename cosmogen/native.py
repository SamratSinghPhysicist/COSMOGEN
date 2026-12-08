"""Native C++20 DLL loader, auto-builder, and typed Python ABI wrapper for COSMOGEN."""

from __future__ import annotations

import ctypes
import subprocess
from dataclasses import dataclass
from pathlib import Path
from typing import Any

ROOT_DIR = Path(__file__).resolve().parent.parent
ENGINE_DIR = ROOT_DIR / "engine_cpp"
DLL_PATH = ENGINE_DIR / "cosmogen_core.dll"
SRC_API_PATH = ENGINE_DIR / "cosmogen_api.cpp"

SENSORY_DIM = 16
VOCAL_DIM = 8
NUM_ACTIONS = 12
OUTCOME_DIM = 6
MAX_PROTOS = 64
MAX_TRANSITIONS = 48
MAX_EPISODES = 32
MAX_SOCIAL = 48
NUM_GENES = 32
GRID_N = 128

SPECIES_NAMES = {
    0: "Human",
    1: "Canid (Wolf/Dog)",
    2: "Felid (Cat)",
    3: "Herbivore (Deer)",
    4: "Small Prey",
}

STAGE_NAMES = {
    0: "Infant",
    1: "Juvenile",
    2: "Adult",
    3: "Elder",
}

ACTION_NAMES = {
    0: "Idle / Rest",
    1: "Approach",
    2: "Flee / Avoid",
    3: "Explore / Roam",
    4: "Grasp / Pick Up",
    5: "Drop / Place",
    6: "Ingest / Taste",
    7: "Strike / Impact",
    8: "Work / Rub / Bind",
    9: "Drape / Cover",
    10: "Groom / Share",
    11: "Mate",
}

GENE_NAMES = [
    "adult_mass", "limb_length", "move_speed_gene", "jaw_force",
    "claw_sharpness", "fur_insulation", "skin_melanin", "hand_dexterity",
    "basal_metabolic", "amylase_gut", "protease_gut", "cellulase_gut",
    "toxin_resistance", "cold_tolerance", "fat_storage_eff", "immune_strength",
    "vision_range", "vision_fov_cos", "motion_gain", "low_light_gain",
    "olfaction_gain", "hearing_gain", "cortex_capacity", "planning_horizon",
    "plasticity_rate", "imitation_gain", "vocal_bandwidth", "curiosity_drive",
    "cortisol_reactivity", "oxytocin_gain", "dominance_bias", "norm_sensitivity",
]

ORIGIN_NAMES = {
    0: "Flint Mineral", 1: "River Stone", 2: "Wet Clay", 3: "Metal Ore",
    4: "Wood Branch", 5: "Plant Fiber", 6: "Wild Berry", 7: "Starchy Tuber",
    8: "Hard Nut", 9: "Pale Fungus", 10: "Broad Leaf", 11: "Aromatic Herb",
    12: "Carcass", 13: "Raw/Cooked Meat", 14: "Hide Pelt", 15: "Sinew Cord",
    16: "Bone", 17: "Charcoal / Ash", 18: "Composite Assembly", 19: "Fired Ceramic",
    20: "Reduced Metal",
}

_CONSONANTS = ["k", "t", "m", "n", "r", "s", "l", "p", "v", "z", "h", "b"]
_VOWELS = ["a", "e", "i", "o", "u", "ai", "oa", "eo"]


def vocal_vector_to_syllables(vec: list[float]) -> str:
    """Deterministically map an 8D continuous vocal array to human-readable phonetics for UI display."""
    if not vec or sum(abs(x) for x in vec) < 1e-4:
        return ""
    idx = [max(0, min(255, int((v + 1.0) * 127.5))) for v in vec]
    s1 = _CONSONANTS[idx[0] % len(_CONSONANTS)] + _VOWELS[idx[1] % len(_VOWELS)]
    s2 = _CONSONANTS[idx[2] % len(_CONSONANTS)] + _VOWELS[idx[3] % len(_VOWELS)]
    if idx[4] > 140:
        s3 = "-" + _CONSONANTS[idx[5] % len(_CONSONANTS)] + _VOWELS[idx[6] % len(_VOWELS)]
    else:
        s3 = ""
    return f"{s1}-{s2}{s3}"


class WorldConfigC(ctypes.Structure):
    _fields_ = [
        ("seed", ctypes.c_uint64),
        ("day_length_sec", ctypes.c_float),
        ("year_days", ctypes.c_float),
        ("initial_humans", ctypes.c_int32),
        ("initial_canids", ctypes.c_int32),
        ("initial_felids", ctypes.c_int32),
        ("initial_herbivores", ctypes.c_int32),
        ("initial_smallprey", ctypes.c_int32),
        ("mutation_rate", ctypes.c_float),
        ("mutation_scale", ctypes.c_float),
        ("ambient_temp_bias_k", ctypes.c_float),
    ]


class WorldSummaryC(ctypes.Structure):
    _fields_ = [
        ("sim_time_sec", ctypes.c_float),
        ("day_number", ctypes.c_float),
        ("time_of_day", ctypes.c_float),
        ("season_phase", ctypes.c_float),
        ("rain_intensity", ctypes.c_float),
        ("global_solar", ctypes.c_float),
        ("avg_temp_k", ctypes.c_float),
        ("world_size", ctypes.c_float),
        ("grid_n", ctypes.c_int32),
        ("tick_count", ctypes.c_uint32),
        ("total_creatures", ctypes.c_int32),
        ("humans_count", ctypes.c_int32),
        ("canids_count", ctypes.c_int32),
        ("felids_count", ctypes.c_int32),
        ("herbivores_count", ctypes.c_int32),
        ("smallprey_count", ctypes.c_int32),
        ("total_matter", ctypes.c_int32),
        ("active_fires", ctypes.c_int32),
        ("total_births", ctypes.c_uint32),
        ("total_deaths", ctypes.c_uint32),
        ("water_discoveries", ctypes.c_uint32),
        ("nutrition_discoveries", ctypes.c_uint32),
        ("toxin_aversions", ctypes.c_uint32),
        ("stone_fractures", ctypes.c_uint32),
        ("composite_bindings", ctypes.c_uint32),
        ("fires_ignited", ctypes.c_uint32),
        ("cooked_ingestions", ctypes.c_uint32),
        ("coverings_draped", ctypes.c_uint32),
        ("social_sharings", ctypes.c_uint32),
        ("violent_strikes", ctypes.c_uint32),
        ("vocal_imitations", ctypes.c_uint32),
        ("cross_species_bonds", ctypes.c_uint32),
        ("max_generation", ctypes.c_uint32),
    ]


class TerrainCellC(ctypes.Structure):
    _fields_ = [
        ("elevation", ctypes.c_float),
        ("water_depth", ctypes.c_float),
        ("temperature_k", ctypes.c_float),
        ("vegetation", ctypes.c_float),
        ("scent", ctypes.c_float * 4),
    ]


class CreatureSnapC(ctypes.Structure):
    _fields_ = [
        ("id", ctypes.c_uint32),
        ("parent_a_id", ctypes.c_uint32),
        ("parent_b_id", ctypes.c_uint32),
        ("generation", ctypes.c_uint32),
        ("x", ctypes.c_float),
        ("y", ctypes.c_float),
        ("vx", ctypes.c_float),
        ("vy", ctypes.c_float),
        ("heading", ctypes.c_float),
        ("radius", ctypes.c_float),
        ("body_mass", ctypes.c_float),
        ("skin_melanin", ctypes.c_float),
        ("fur_insulation", ctypes.c_float),
        ("species_tag", ctypes.c_int32),
        ("stage", ctypes.c_int32),
        ("is_female", ctypes.c_int32),
        ("is_pregnant", ctypes.c_int32),
        ("age_sec", ctypes.c_float),
        ("gestation_progress", ctypes.c_float),
        ("hydration", ctypes.c_float),
        ("glucose", ctypes.c_float),
        ("adipose_fat", ctypes.c_float),
        ("muscle_mass", ctypes.c_float),
        ("core_temp_k", ctypes.c_float),
        ("stamina", ctypes.c_float),
        ("integrity", ctypes.c_float),
        ("toxin_load", ctypes.c_float),
        ("pathogen_load", ctypes.c_float),
        ("dopamine", ctypes.c_float),
        ("serotonin", ctypes.c_float),
        ("cortisol", ctypes.c_float),
        ("oxytocin", ctypes.c_float),
        ("repro_hormone", ctypes.c_float),
        ("current_action", ctypes.c_int32),
        ("plan_depth", ctypes.c_int32),
        ("in_contact", ctypes.c_int32),
        ("contact_subkind", ctypes.c_int32),
        ("action_pulse", ctypes.c_float),
        ("focus_x", ctypes.c_float),
        ("focus_y", ctypes.c_float),
        ("focus_creature_id", ctypes.c_int32),
        ("focus_matter_id", ctypes.c_int32),
        ("held_left_id", ctypes.c_int32),
        ("held_right_id", ctypes.c_int32),
        ("worn_cover_id", ctypes.c_int32),
        ("is_vocalizing", ctypes.c_int32),
        ("vocal_out", ctypes.c_float * VOCAL_DIM),
        ("discoveries_made", ctypes.c_uint32),
        ("offspring_count", ctypes.c_uint32),
        ("mindset", ctypes.c_float * 7),
        ("num_protos", ctypes.c_int32),
        ("num_transitions", ctypes.c_int32),
        ("num_social", ctypes.c_int32),
    ]


class MatterSnapC(ctypes.Structure):
    _fields_ = [
        ("id", ctypes.c_uint32),
        ("x", ctypes.c_float),
        ("y", ctypes.c_float),
        ("radius", ctypes.c_float),
        ("mass", ctypes.c_float),
        ("temperature_k", ctypes.c_float),
        ("sharpness", ctypes.c_float),
        ("hardness", ctypes.c_float),
        ("flexibility", ctypes.c_float),
        ("insulation", ctypes.c_float),
        ("burn_rate", ctypes.c_float),
        ("cooked_fraction", ctypes.c_float),
        ("nutrition_left", ctypes.c_float),
        ("alkaloid_toxin", ctypes.c_float),
        ("color_r", ctypes.c_float),
        ("color_g", ctypes.c_float),
        ("color_b", ctypes.c_float),
        ("glow", ctypes.c_float),
        ("held_by_id", ctypes.c_int32),
        ("worn_by_id", ctypes.c_int32),
        ("is_composite", ctypes.c_int32),
        ("part_count", ctypes.c_int32),
        ("origin_tag", ctypes.c_int32),
    ]


class ProtoSnapC(ctypes.Structure):
    _fields_ = [
        ("features", ctypes.c_float * SENSORY_DIM),
        ("best_action", ctypes.c_int32),
        ("best_expected_delta", ctypes.c_float * OUTCOME_DIM),
        ("best_confidence", ctypes.c_float),
        ("best_social_approval", ctypes.c_float),
        ("vocal_symbol", ctypes.c_float * VOCAL_DIM),
        ("vocal_strength", ctypes.c_float),
        ("usage_score", ctypes.c_float),
        ("action_conf", ctypes.c_float * NUM_ACTIONS),
        ("action_hyd", ctypes.c_float * NUM_ACTIONS),
        ("action_energy", ctypes.c_float * NUM_ACTIONS),
        ("action_warm", ctypes.c_float * NUM_ACTIONS),
        ("action_pain", ctypes.c_float * NUM_ACTIONS),
        ("action_norm", ctypes.c_float * NUM_ACTIONS),
    ]


class TransitionSnapC(ctypes.Structure):
    _fields_ = [
        ("src_proto", ctypes.c_int32),
        ("action", ctypes.c_int32),
        ("aux_proto", ctypes.c_int32),
        ("dst_proto", ctypes.c_int32),
        ("confidence", ctypes.c_float),
    ]


class EpisodeSnapC(ctypes.Structure):
    _fields_ = [
        ("time_sec", ctypes.c_float),
        ("proto_idx", ctypes.c_int32),
        ("action", ctypes.c_int32),
        ("other_id", ctypes.c_int32),
        ("valence", ctypes.c_float),
        ("salience", ctypes.c_float),
    ]


class SocialSnapC(ctypes.Structure):
    _fields_ = [
        ("target_id", ctypes.c_uint32),
        ("trust", ctypes.c_float),
        ("fear", ctypes.c_float),
        ("affection", ctypes.c_float),
        ("dominance", ctypes.c_float),
        ("familiarity", ctypes.c_float),
    ]


class CreatureMindC(ctypes.Structure):
    _fields_ = [
        ("snap", CreatureSnapC),
        ("genes", ctypes.c_float * NUM_GENES),
        ("num_protos", ctypes.c_int32),
        ("protos", ProtoSnapC * MAX_PROTOS),
        ("num_transitions", ctypes.c_int32),
        ("transitions", TransitionSnapC * MAX_TRANSITIONS),
        ("num_episodes", ctypes.c_int32),
        ("episodes", EpisodeSnapC * MAX_EPISODES),
        ("num_social", ctypes.c_int32),
        ("social", SocialSnapC * MAX_SOCIAL),
    ]


class WorldLogC(ctypes.Structure):
    _fields_ = [
        ("time_sec", ctypes.c_float),
        ("creature_id", ctypes.c_uint32),
        ("species_tag", ctypes.c_int32),
        ("category", ctypes.c_int32),
        ("text", ctypes.c_char * 128),
    ]


@dataclass
class WorldConfig:
    seed: int = 42
    day_length_sec: float = 180.0
    year_days: float = 40.0
    initial_humans: int = 8
    initial_canids: int = 8
    initial_felids: int = 6
    initial_herbivores: int = 18
    initial_smallprey: int = 16
    mutation_rate: float = 0.12
    mutation_scale: float = 0.07
    ambient_temp_bias_k: float = 0.0

    def to_c(self) -> WorldConfigC:
        return WorldConfigC(
            seed=self.seed,
            day_length_sec=self.day_length_sec,
            year_days=self.year_days,
            initial_humans=self.initial_humans,
            initial_canids=self.initial_canids,
            initial_felids=self.initial_felids,
            initial_herbivores=self.initial_herbivores,
            initial_smallprey=self.initial_smallprey,
            mutation_rate=self.mutation_rate,
            mutation_scale=self.mutation_scale,
            ambient_temp_bias_k=self.ambient_temp_bias_k,
        )


def ensure_native_dll(force_rebuild: bool = False) -> Path:
    headers = list(ENGINE_DIR.glob("*.hpp")) + [SRC_API_PATH]
    latest_src_mtime = max(p.stat().st_mtime for p in headers)
    if force_rebuild or not DLL_PATH.exists() or DLL_PATH.stat().st_mtime < latest_src_mtime:
        cmd = [
            "g++", "-O3", "-std=c++20", "-Wall", "-Wextra", "-shared", "-static",
            str(SRC_API_PATH), "-o", str(DLL_PATH),
        ]
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0:
            raise RuntimeError(f"Failed to build COSMOGEN C++ kernel:\n{res.stderr}\n{res.stdout}")
    return DLL_PATH


_LIB_CACHE: ctypes.CDLL | None = None


def _get_lib() -> ctypes.CDLL:
    global _LIB_CACHE
    if _LIB_CACHE is not None:
        return _LIB_CACHE
    dll = ensure_native_dll()
    lib = ctypes.CDLL(str(dll))

    lib.cosmogen_create.argtypes = [ctypes.POINTER(WorldConfigC)]
    lib.cosmogen_create.restype = ctypes.c_void_p

    lib.cosmogen_destroy.argtypes = [ctypes.c_void_p]
    lib.cosmogen_destroy.restype = None

    lib.cosmogen_reset.argtypes = [ctypes.c_void_p, ctypes.POINTER(WorldConfigC)]
    lib.cosmogen_reset.restype = None

    lib.cosmogen_step.argtypes = [ctypes.c_void_p, ctypes.c_float, ctypes.c_int32]
    lib.cosmogen_step.restype = None

    lib.cosmogen_set_climate_bias.argtypes = [ctypes.c_void_p, ctypes.c_float]
    lib.cosmogen_set_climate_bias.restype = None

    lib.cosmogen_spawn_lightning.argtypes = [ctypes.c_void_p, ctypes.c_float, ctypes.c_float]
    lib.cosmogen_spawn_lightning.restype = None

    lib.cosmogen_get_summary.argtypes = [ctypes.c_void_p, ctypes.POINTER(WorldSummaryC)]
    lib.cosmogen_get_summary.restype = None

    lib.cosmogen_get_terrain_grid.argtypes = [ctypes.c_void_p, ctypes.POINTER(TerrainCellC), ctypes.c_int32]
    lib.cosmogen_get_terrain_grid.restype = ctypes.c_int32

    lib.cosmogen_get_creatures.argtypes = [ctypes.c_void_p, ctypes.POINTER(CreatureSnapC), ctypes.c_int32]
    lib.cosmogen_get_creatures.restype = ctypes.c_int32

    lib.cosmogen_get_matter.argtypes = [ctypes.c_void_p, ctypes.POINTER(MatterSnapC), ctypes.c_int32]
    lib.cosmogen_get_matter.restype = ctypes.c_int32

    lib.cosmogen_get_creature_mind.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(CreatureMindC)]
    lib.cosmogen_get_creature_mind.restype = ctypes.c_int32

    lib.cosmogen_get_logs.argtypes = [ctypes.c_void_p, ctypes.POINTER(WorldLogC), ctypes.c_int32]
    lib.cosmogen_get_logs.restype = ctypes.c_int32

    _LIB_CACHE = lib
    return lib


class CosmogenEngine:
    """High-speed native simulation handle."""

    def __init__(self, config: WorldConfig | None = None):
        self._lib = _get_lib()
        self.config = config or WorldConfig()
        cfg_c = self.config.to_c()
        self._ptr = self._lib.cosmogen_create(ctypes.byref(cfg_c))
        self._terrain_buf = (TerrainCellC * (GRID_N * GRID_N))()
        self._creature_buf = (CreatureSnapC * 256)()
        self._matter_buf = (MatterSnapC * 2048)()
        self._mind_buf = CreatureMindC()
        self._log_buf = (WorldLogC * 64)()

    def __del__(self):
        self.close()

    def close(self) -> None:
        if getattr(self, "_ptr", None):
            self._lib.cosmogen_destroy(self._ptr)
            self._ptr = None

    def reset(self, config: WorldConfig | None = None) -> None:
        if config is not None:
            self.config = config
        cfg_c = self.config.to_c()
        self._lib.cosmogen_reset(self._ptr, ctypes.byref(cfg_c))

    def step(self, dt: float = 0.1, steps: int = 1) -> None:
        self._lib.cosmogen_step(self._ptr, float(dt), int(steps))

    def set_climate_bias(self, temp_bias_k: float) -> None:
        self._lib.cosmogen_set_climate_bias(self._ptr, float(temp_bias_k))

    def spawn_lightning(self, x: float, y: float) -> None:
        self._lib.cosmogen_spawn_lightning(self._ptr, float(x), float(y))

    def get_summary(self) -> dict[str, Any]:
        s = WorldSummaryC()
        self._lib.cosmogen_get_summary(self._ptr, ctypes.byref(s))
        return {f[0]: getattr(s, f[0]) for f in WorldSummaryC._fields_}

    def get_terrain_snapshot(self) -> list[dict[str, Any]]:
        n = self._lib.cosmogen_get_terrain_grid(self._ptr, self._terrain_buf, GRID_N * GRID_N)
        out = []
        for i in range(n):
            c = self._terrain_buf[i]
            out.append([
                round(c.elevation, 2),
                round(c.water_depth, 3),
                round(c.temperature_k, 1),
                round(c.vegetation, 2),
                round(c.scent[0], 2),
                round(c.scent[1], 2),
                round(c.scent[2], 2),
                round(c.scent[3], 2),
            ])
        return out

    def get_creatures(self) -> list[dict[str, Any]]:
        n = self._lib.cosmogen_get_creatures(self._ptr, self._creature_buf, 256)
        res = []
        for i in range(n):
            c = self._creature_buf[i]
            voc = [round(c.vocal_out[k], 3) for k in range(VOCAL_DIM)]
            res.append({
                "id": c.id,
                "parent_a_id": c.parent_a_id,
                "parent_b_id": c.parent_b_id,
                "generation": c.generation,
                "x": round(c.x, 2),
                "y": round(c.y, 2),
                "vx": round(c.vx, 2),
                "vy": round(c.vy, 2),
                "heading": round(c.heading, 3),
                "radius": round(c.radius, 3),
                "body_mass": round(c.body_mass, 2),
                "skin_melanin": round(c.skin_melanin, 3),
                "fur_insulation": round(c.fur_insulation, 3),
                "species_tag": c.species_tag,
                "species": SPECIES_NAMES.get(c.species_tag, "Unknown"),
                "stage": STAGE_NAMES.get(c.stage, "Adult"),
                "stage_id": c.stage,
                "is_female": bool(c.is_female),
                "is_pregnant": bool(c.is_pregnant),
                "age_sec": round(c.age_sec, 1),
                "gestation_progress": round(c.gestation_progress, 3),
                "hydration": round(c.hydration, 3),
                "glucose": round(c.glucose, 3),
                "adipose_fat": round(c.adipose_fat, 3),
                "muscle_mass": round(c.muscle_mass, 3),
                "core_temp_k": round(c.core_temp_k, 2),
                "stamina": round(c.stamina, 3),
                "integrity": round(c.integrity, 3),
                "toxin_load": round(c.toxin_load, 3),
                "pathogen_load": round(c.pathogen_load, 3),
                "dopamine": round(c.dopamine, 3),
                "serotonin": round(c.serotonin, 3),
                "cortisol": round(c.cortisol, 3),
                "oxytocin": round(c.oxytocin, 3),
                "repro_hormone": round(c.repro_hormone, 3),
                "current_action_id": c.current_action,
                "current_action": ACTION_NAMES.get(c.current_action, "Idle"),
                "plan_depth": c.plan_depth,
                "in_contact": bool(c.in_contact),
                "contact_subkind": c.contact_subkind,
                "action_pulse": round(c.action_pulse, 3),
                "focus_x": round(c.focus_x, 2),
                "focus_y": round(c.focus_y, 2),
                "focus_creature_id": c.focus_creature_id,
                "focus_matter_id": c.focus_matter_id,
                "held_left_id": c.held_left_id,
                "held_right_id": c.held_right_id,
                "worn_cover_id": c.worn_cover_id,
                "is_vocalizing": bool(c.is_vocalizing),
                "vocal_word": vocal_vector_to_syllables(voc) if c.is_vocalizing else "",
                "discoveries_made": c.discoveries_made,
                "offspring_count": c.offspring_count,
                "mindset": {
                    "curiosity": round(c.mindset[0], 3),
                    "prosociality": round(c.mindset[1], 3),
                    "caution": round(c.mindset[2], 3),
                    "aggression": round(c.mindset[3], 3),
                    "dominance": round(c.mindset[4], 3),
                    "norm_respect": round(c.mindset[5], 3),
                    "hoarding": round(c.mindset[6], 3),
                },
                "num_protos": c.num_protos,
                "num_transitions": c.num_transitions,
                "num_social": c.num_social,
            })
        return res

    def get_matter(self) -> list[dict[str, Any]]:
        n = self._lib.cosmogen_get_matter(self._ptr, self._matter_buf, 2048)
        res = []
        for i in range(n):
            m = self._matter_buf[i]
            res.append({
                "id": m.id,
                "x": round(m.x, 2),
                "y": round(m.y, 2),
                "radius": round(m.radius, 2),
                "mass": round(m.mass, 2),
                "temperature_k": round(m.temperature_k, 1),
                "sharpness": round(m.sharpness, 2),
                "hardness": round(m.hardness, 2),
                "flexibility": round(m.flexibility, 2),
                "insulation": round(m.insulation, 2),
                "burn_rate": round(m.burn_rate, 2),
                "cooked_fraction": round(m.cooked_fraction, 2),
                "nutrition_left": round(m.nutrition_left, 2),
                "r": round(m.color_r, 3),
                "g": round(m.color_g, 3),
                "b": round(m.color_b, 3),
                "glow": round(m.glow, 2),
                "held_by_id": m.held_by_id,
                "worn_by_id": m.worn_by_id,
                "is_composite": bool(m.is_composite),
                "part_count": m.part_count,
                "origin": ORIGIN_NAMES.get(m.origin_tag, "Matter"),
                "origin_tag": m.origin_tag,
            })
        return res

    def get_creature_mind(self, creature_id: int) -> dict[str, Any] | None:
        ok = self._lib.cosmogen_get_creature_mind(self._ptr, int(creature_id), ctypes.byref(self._mind_buf))
        if not ok:
            return None
        m = self._mind_buf
        s = m.snap
        genes = {GENE_NAMES[i]: round(m.genes[i], 3) for i in range(NUM_GENES)}

        protos = []
        for i in range(m.num_protos):
            p = m.protos[i]
            feats = [round(p.features[k], 3) for k in range(SENSORY_DIM)]
            voc = [round(p.vocal_symbol[k], 3) for k in range(VOCAL_DIM)]
            protos.append({
                "index": i,
                "rgb": [round(feats[0], 3), round(feats[1], 3), round(feats[2], 3)],
                "fluidity": feats[13],
                "sharpness": feats[6],
                "hardness": feats[7],
                "scent_sweet": feats[8],
                "scent_protein": feats[9],
                "scent_smoke": feats[10],
                "scent_kin": feats[11],
                "apparent_temp": feats[12],
                "best_action": ACTION_NAMES.get(p.best_action, "Idle"),
                "best_action_id": p.best_action,
                "best_confidence": round(p.best_confidence, 3),
                "best_social_approval": round(p.best_social_approval, 3),
                "expected_outcomes": {
                    "hydration": round(p.best_expected_delta[0], 3),
                    "energy": round(p.best_expected_delta[1], 3),
                    "warmth": round(p.best_expected_delta[2], 3),
                    "integrity": round(p.best_expected_delta[3], 3),
                    "oxytocin": round(p.best_expected_delta[4], 3),
                },
                "vocal_word": vocal_vector_to_syllables(voc) if p.vocal_strength > 0.1 else "",
                "vocal_strength": round(p.vocal_strength, 3),
                "usage_score": round(p.usage_score, 2),
                "ingest_energy": round(p.action_energy[6], 3),
                "ingest_hydration": round(p.action_hyd[6], 3),
                "ingest_pain": round(p.action_pain[6], 3),
                "ingest_conf": round(p.action_conf[6], 3),
                "drape_warmth": round(p.action_warm[9], 3),
                "drape_norm": round(p.action_norm[9], 3),
            })

        transitions = []
        for i in range(m.num_transitions):
            t = m.transitions[i]
            transitions.append({
                "src_proto": t.src_proto,
                "action": ACTION_NAMES.get(t.action, str(t.action)),
                "aux_proto": t.aux_proto,
                "dst_proto": t.dst_proto,
                "confidence": round(t.confidence, 3),
            })

        episodes = []
        for i in range(m.num_episodes):
            ep = m.episodes[i]
            episodes.append({
                "time_sec": round(ep.time_sec, 1),
                "proto_idx": ep.proto_idx,
                "action": ACTION_NAMES.get(ep.action, str(ep.action)),
                "other_id": ep.other_id,
                "valence": round(ep.valence, 3),
                "salience": round(ep.salience, 3),
            })

        social = []
        for i in range(m.num_social):
            se = m.social[i]
            social.append({
                "target_id": se.target_id,
                "trust": round(se.trust, 3),
                "fear": round(se.fear, 3),
                "affection": round(se.affection, 3),
                "dominance": round(se.dominance, 3),
                "familiarity": round(se.familiarity, 3),
            })

        return {
            "id": s.id,
            "species": SPECIES_NAMES.get(s.species_tag, "Unknown"),
            "stage": STAGE_NAMES.get(s.stage, "Adult"),
            "generation": s.generation,
            "parent_a_id": s.parent_a_id,
            "parent_b_id": s.parent_b_id,
            "is_female": bool(s.is_female),
            "is_pregnant": bool(s.is_pregnant),
            "gestation_progress": round(s.gestation_progress, 3),
            "age_sec": round(s.age_sec, 1),
            "body_mass": round(s.body_mass, 2),
            "physiology": {
                "hydration": round(s.hydration, 3),
                "glucose": round(s.glucose, 3),
                "adipose_fat": round(s.adipose_fat, 3),
                "muscle_mass": round(s.muscle_mass, 3),
                "core_temp_c": round(s.core_temp_k - 273.15, 2),
                "stamina": round(s.stamina, 3),
                "integrity": round(s.integrity, 3),
                "toxin_load": round(s.toxin_load, 3),
                "pathogen_load": round(s.pathogen_load, 3),
            },
            "neurochemistry": {
                "dopamine": round(s.dopamine, 3),
                "serotonin": round(s.serotonin, 3),
                "cortisol": round(s.cortisol, 3),
                "oxytocin": round(s.oxytocin, 3),
                "repro_hormone": round(s.repro_hormone, 3),
            },
            "mindset": {
                "curiosity": round(s.mindset[0], 3),
                "prosociality": round(s.mindset[1], 3),
                "caution": round(s.mindset[2], 3),
                "aggression": round(s.mindset[3], 3),
                "dominance": round(s.mindset[4], 3),
                "norm_respect": round(s.mindset[5], 3),
                "hoarding": round(s.mindset[6], 3),
            },
            "current_action": ACTION_NAMES.get(s.current_action, "Idle"),
            "plan_depth": s.plan_depth,
            "held_left_id": s.held_left_id,
            "held_right_id": s.held_right_id,
            "worn_cover_id": s.worn_cover_id,
            "genes": genes,
            "protos": protos,
            "transitions": transitions,
            "episodes": episodes,
            "social": social,
        }

    def get_logs(self, max_count: int = 40) -> list[dict[str, Any]]:
        n = self._lib.cosmogen_get_logs(self._ptr, self._log_buf, min(max_count, 64))
        out = []
        for i in range(n):
            lg = self._log_buf[i]
            out.append({
                "time_sec": round(lg.time_sec, 1),
                "creature_id": lg.creature_id,
                "species": SPECIES_NAMES.get(lg.species_tag, "World"),
                "category": lg.category,
                "text": lg.text.decode("utf-8", errors="replace"),
            })
        return out
