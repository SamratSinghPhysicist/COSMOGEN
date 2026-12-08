"""Lightweight FastAPI + WebSocket simulation host for COSMOGEN Observatory."""

from __future__ import annotations

from contextlib import asynccontextmanager
import asyncio
import json
import threading
import time
from pathlib import Path
from typing import Any

from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.responses import FileResponse, JSONResponse, Response
from fastapi.staticfiles import StaticFiles
from pydantic import BaseModel

from cosmogen.native import CosmogenEngine, WorldConfig, vocal_vector_to_syllables

WEB_DIR = Path(__file__).resolve().parent.parent / "web"


class SimulationController:
    """Thread-safe continuous simulation runner with dynamic time-dilation."""

    def __init__(self, config: WorldConfig | None = None):
        self.engine = CosmogenEngine(config)
        self.lock = threading.Lock()
        self.running = True
        self.paused = False
        self.speed = 1.0  # 1x, 5x, 25x, 100x, 400x
        self._thread = threading.Thread(target=self._loop, daemon=True)
        self._thread.start()

    def _loop(self) -> None:
        dt = 0.1
        while self.running:
            if self.paused or self.speed <= 0.0:
                time.sleep(0.05)
                continue

            t0 = time.perf_counter()
            if self.speed <= 1.5:
                with self.lock:
                    self.engine.step(dt, 1)
                elapsed = time.perf_counter() - t0
                time.sleep(max(0.005, dt / max(0.1, self.speed) - elapsed))
            else:
                # Batch native C++ steps cleanly to enable high-speed evolution watch
                batch = int(min(60, max(2, round(self.speed / 4.0))))
                with self.lock:
                    self.engine.step(dt, batch)
                # Adaptive yield so FastAPI/WebSocket stays responsive on 4-thread i3 CPU
                time.sleep(0.004)

    def get_frame_snapshot(self, include_terrain: bool = False) -> dict[str, Any]:
        with self.lock:
            payload: dict[str, Any] = {
                "summary": self.engine.get_summary(),
                "creatures": self.engine.get_creatures(),
                "matters": self.engine.get_matter(),
                "logs": self.engine.get_logs(24),
                "paused": self.paused,
                "speed": self.speed,
            }
            if include_terrain:
                payload["terrain"] = self.engine.get_terrain_snapshot()
            return payload

    def get_terrain(self) -> list[Any]:
        with self.lock:
            return self.engine.get_terrain_snapshot()

    def get_creature_mind(self, cid: int) -> dict[str, Any] | None:
        with self.lock:
            return self.engine.get_creature_mind(cid)

    def get_emergent_lexicon(self) -> list[dict[str, Any]]:
        """Inspect emergent vocal symbols grounded by living creatures (no hardcoding)."""
        with self.lock:
            creatures = self.engine.get_creatures()
            words: list[dict[str, Any]] = []
            for c in creatures:
                if c["species_tag"] != 0:
                    continue
                mind = self.engine.get_creature_mind(c["id"])
                if not mind:
                    continue
                for p in mind["protos"]:
                    if p["vocal_strength"] > 0.20 and p["vocal_word"]:
                        words.append({
                            "speaker_id": c["id"],
                            "word": p["vocal_word"],
                            "strength": p["vocal_strength"],
                            "rgb": p["rgb"],
                            "fluidity": p["fluidity"],
                            "sharpness": p["sharpness"],
                            "best_action": p["best_action"],
                            "energy": p["expected_outcomes"]["energy"],
                            "hydration": p["expected_outcomes"]["hydration"],
                            "warmth": p["expected_outcomes"]["warmth"],
                            "integrity": p["expected_outcomes"]["integrity"],
                        })
            words.sort(key=lambda w: w["strength"], reverse=True)
            return words[:60]

    def reset(self, cfg: WorldConfig) -> None:
        with self.lock:
            self.engine.reset(cfg)

    def set_climate_bias(self, bias_k: float) -> None:
        with self.lock:
            self.engine.set_climate_bias(bias_k)

    def spawn_lightning(self, x: float, y: float) -> None:
        with self.lock:
            self.engine.spawn_lightning(x, y)

    def stop(self) -> None:
        self.running = False
        self._thread.join(timeout=1.5)
        with self.lock:
            self.engine.close()


class ControlRequest(BaseModel):
    action: str
    speed: float | None = None
    seed: int | None = None
    temp_bias_k: float | None = None
    x: float | None = None
    y: float | None = None
    initial_humans: int | None = None


def create_app() -> FastAPI:
    sim = SimulationController()

    @asynccontextmanager
    async def lifespan(_app: FastAPI):
        try:
            yield
        finally:
            sim.stop()

    app = FastAPI(title="COSMOGEN Observatory", lifespan=lifespan)
    app.state.sim = sim

    if WEB_DIR.exists():
        app.mount("/static", StaticFiles(directory=str(WEB_DIR)), name="static")

    @app.get("/")
    def index() -> FileResponse:
        return FileResponse(str(WEB_DIR / "index.html"))

    @app.get("/favicon.ico")
    def favicon() -> Response:
        return Response(status_code=204)

    @app.get("/api/terrain")
    def api_terrain() -> JSONResponse:
        return JSONResponse({"grid_n": 128, "world_size": 1200.0, "cells": sim.get_terrain()})

    @app.get("/api/creature/{creature_id}")
    def api_creature(creature_id: int) -> JSONResponse:
        mind = sim.get_creature_mind(creature_id)
        if mind is None:
            return JSONResponse({"error": "Creature not found or deceased"}, status_code=404)
        return JSONResponse(mind)

    @app.get("/api/lexicon")
    def api_lexicon() -> JSONResponse:
        return JSONResponse({"words": sim.get_emergent_lexicon()})

    @app.post("/api/control")
    def api_control(req: ControlRequest) -> JSONResponse:
        act = req.action.lower()
        if act == "pause":
            sim.paused = True
        elif act == "play":
            sim.paused = False
        elif act == "toggle":
            sim.paused = not sim.paused
        elif act == "speed" and req.speed is not None:
            sim.speed = max(0.25, min(500.0, float(req.speed)))
            sim.paused = False
        elif act == "climate" and req.temp_bias_k is not None:
            sim.set_climate_bias(float(req.temp_bias_k))
        elif act == "lightning":
            sim.spawn_lightning(float(req.x or 505.0), float(req.y or 585.0))
        elif act == "reset":
            cfg = WorldConfig(
                seed=int(req.seed if req.seed is not None else int(time.time()) % 100000),
                initial_humans=int(req.initial_humans or 8),
                ambient_temp_bias_k=float(req.temp_bias_k or 0.0),
            )
            sim.reset(cfg)
        return JSONResponse({"ok": True, "paused": sim.paused, "speed": sim.speed})

    @app.websocket("/ws")
    async def ws_endpoint(websocket: WebSocket) -> None:
        await websocket.accept()
        tick_iter = 0
        try:
            while True:
                include_terrain = (tick_iter == 0 or tick_iter % 60 == 0)
                snap = sim.get_frame_snapshot(include_terrain=include_terrain)
                await websocket.send_text(json.dumps(snap, separators=(",", ":")))
                tick_iter += 1
                await asyncio.sleep(0.085)
        except WebSocketDisconnect:
            pass
        except Exception:
            pass

    return app


app = create_app()
