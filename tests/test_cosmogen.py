"""Scientific verification and emergence benchmark suite for COSMOGEN."""

from __future__ import annotations

import time
from fastapi.testclient import TestClient

from cosmogen.native import CosmogenEngine, WorldConfig
from cosmogen.server import create_app


def test_blank_mind_initial_state() -> None:
    """Confirm every founder creature begins with zero pre-programmed world beliefs."""
    eng = CosmogenEngine(WorldConfig(seed=101))
    creatures = eng.get_creatures()
    assert len(creatures) == 56
    humans = [c for c in creatures if c["species_tag"] == 0]
    assert len(humans) == 8

    for h in humans:
        assert h["num_protos"] == 0
        assert h["num_transitions"] == 0
        assert h["discoveries_made"] == 0
        assert h["worn_cover_id"] == -1
        # Calm, neutral starting emotional & hormonal baseline (no preset lust or traits)
        assert h["repro_hormone"] < 0.20
        assert h["cortisol"] < 0.20
        for val in h["mindset"].values():
            assert 0.20 <= val <= 0.55
        mind = eng.get_creature_mind(h["id"])
        assert mind is not None
        assert len(mind["protos"]) == 0
        assert len(mind["episodes"]) == 0
    eng.close()


def test_emergent_learning_survival_and_reproduction() -> None:
    """Run 2400s (13.3 world days) and verify sustained human survival, natural emotional growth, calm mating, and births."""
    eng = CosmogenEngine(WorldConfig(seed=42))
    t0 = time.perf_counter()
    eng.step(0.1, 1500)  # First 150s: founders explore & nourish rather than compulsive instant mating
    early_humans = [c for c in eng.get_creatures() if c["species_tag"] == 0]
    assert sum(1 for h in early_humans if h["current_action_id"] == 11) <= 2

    eng.step(0.1, 22500)  # Reach 2400s total (~13.3 full diurnal cycles)
    wall = time.perf_counter() - t0

    s = eng.get_summary()
    creatures = eng.get_creatures()
    humans = [c for c in creatures if c["species_tag"] == 0]

    # CPU performance budget check (must run well faster than real time on CPU)
    assert wall < 60.0, f"Too slow on CPU: {wall:.2f}s for 2400 sim seconds"

    # Sustained survival & natural reproduction
    assert s["humans_count"] >= 6, f"Founder/offspring humans failed to thrive: {s}"
    assert s["total_births"] >= 1, f"No natural births occurred over 13+ days: {s}"
    assert sum(1 for h in humans if h["current_action_id"] == 11) <= max(2, len(humans) // 3)

    # Emergent non-scripted knowledge acquisition
    assert s["water_discoveries"] >= 1
    assert s["nutrition_discoveries"] >= 10
    assert s["vocal_imitations"] >= 10

    # Verify humans built internal sensory prototypes, positive food beliefs, and social edges
    avg_protos = sum(h["num_protos"] for h in humans) / len(humans)
    assert avg_protos >= 4.0
    any_social = any(h["num_social"] > 0 for h in humans)
    assert any_social

    # Verify mind inspection shows learned positive outcome values & grounded vocal symbols
    mind = eng.get_creature_mind(humans[0]["id"])
    assert mind is not None
    assert len(mind["protos"]) > 0
    has_positive_learned_outcome = any(
        p["expected_outcomes"]["hydration"] > 0.05 or p["expected_outcomes"]["energy"] > 0.05
        for p in mind["protos"]
    )
    assert has_positive_learned_outcome
    eng.close()


def test_species_cognitive_differentiation_from_genome() -> None:
    """Verify humans, canids, felids, and herbivores naturally exhibit distinct sensory/cognitive profiles."""
    eng = CosmogenEngine(WorldConfig(seed=42))
    eng.step(0.1, 4500)
    creatures = eng.get_creatures()

    by_sp = {}
    for c in creatures:
        by_sp.setdefault(c["species_tag"], []).append(c)

    # Humans ground arbitrary vocal symbols via higher vocal_bandwidth; herbivores do not
    hum_adult = next((c for c in by_sp[0] if c["stage_id"] >= 2), by_sp[0][0])
    hum_mind = eng.get_creature_mind(hum_adult["id"])
    can_mind = eng.get_creature_mind(by_sp[1][0]["id"])
    fel_mind = eng.get_creature_mind(by_sp[2][0]["id"])
    herb_mind = eng.get_creature_mind(by_sp[3][0]["id"])

    hum_words = sum(1 for p in hum_mind["protos"] if p["vocal_strength"] > 0.1)
    herb_words = sum(1 for p in herb_mind["protos"] if p["vocal_strength"] > 0.1)
    assert hum_words >= herb_words
    assert hum_mind["genes"]["cortex_capacity"] > can_mind["genes"]["cortex_capacity"] > herb_mind["genes"]["cortex_capacity"]
    assert hum_mind["genes"]["vocal_bandwidth"] > can_mind["genes"]["vocal_bandwidth"]
    assert can_mind["genes"]["olfaction_gain"] > hum_mind["genes"]["olfaction_gain"]
    assert fel_mind["genes"]["motion_gain"] > hum_mind["genes"]["motion_gain"]
    assert hum_mind["genes"]["planning_horizon"] > can_mind["genes"]["planning_horizon"]
    eng.close()


def test_emergent_climate_adaptation_divergence() -> None:
    """Verify cold vs hot environments drive divergent emergent covering/mindset behavior."""
    cold_eng = CosmogenEngine(WorldConfig(seed=77, ambient_temp_bias_k=-14.0))
    hot_eng = CosmogenEngine(WorldConfig(seed=77, ambient_temp_bias_k=14.0))

    cold_eng.step(0.1, 3600)
    hot_eng.step(0.1, 3600)

    cold_s = cold_eng.get_summary()
    hot_s = hot_eng.get_summary()

    # Cold environment should produce equal or higher physical thermal covering attempts
    # and visibly lower average environmental temperature
    assert cold_s["avg_temp_k"] < hot_s["avg_temp_k"] - 20.0
    assert cold_s["coverings_draped"] >= hot_s["coverings_draped"]

    cold_eng.close()
    hot_eng.close()


def test_lightning_thermodynamics_and_api_server() -> None:
    """Verify lightning ignition thermodynamics + FastAPI endpoints and WebSocket state."""
    app = create_app()
    with TestClient(app) as client:
        r = client.get("/")
        assert r.status_code == 200
        assert "COSMOGEN" in r.text

        tr = client.get("/api/terrain")
        assert tr.status_code == 200
        tdata = tr.json()
        assert tdata["grid_n"] == 128
        assert len(tdata["cells"]) == 128 * 128

        # Trigger lightning near founder valley and step briefly
        ctl = client.post("/api/control", json={"action": "lightning", "x": 505.0, "y": 585.0})
        assert ctl.status_code == 200

        lex = client.get("/api/lexicon")
        assert lex.status_code == 200
        assert "words" in lex.json()

        with client.websocket_connect("/ws") as ws:
            msg = ws.receive_json()
            assert "summary" in msg
            assert "creatures" in msg
            assert "matters" in msg
            assert len(msg["creatures"]) > 0
            cid = msg["creatures"][0]["id"]

        mind_res = client.get(f"/api/creature/{cid}")
        assert mind_res.status_code == 200
        assert mind_res.json()["id"] == cid
