"""Single-command launcher for COSMOGEN Observatory and headless simulation."""

from __future__ import annotations

import argparse
import threading
import time
import webbrowser

import uvicorn

from cosmogen.native import CosmogenEngine, ensure_native_dll


def run_headless_benchmark(seconds: float) -> None:
    eng = CosmogenEngine()
    steps = int(round(seconds / 0.1))
    t0 = time.perf_counter()
    eng.step(0.1, steps)
    elapsed = time.perf_counter() - t0
    s = eng.get_summary()
    print(f"Simulated {seconds:.1f}s ({steps} ticks) in {elapsed:.3f}s wall time ({seconds / max(1e-6, elapsed):.1f}x real-time)")
    print(
        f"Day {s['day_number']:.2f} | Humans={s['humans_count']} Canids={s['canids_count']} "
        f"Felids={s['felids_count']} Fauna={s['herbivores_count'] + s['smallprey_count']} "
        f"Births={s['total_births']} MaxGen={s['max_generation']}"
    )
    print(
        f"Discoveries: water={s['water_discoveries']} nutrition={s['nutrition_discoveries']} "
        f"toxins={s['toxin_aversions']} stone_frac={s['stone_fractures']} "
        f"bindings={s['composite_bindings']} fires={s['fires_ignited']} "
        f"cooked={s['cooked_ingestions']} drapes={s['coverings_draped']} "
        f"shares={s['social_sharings']} vocal_imit={s['vocal_imitations']}"
    )
    eng.close()


def main() -> None:
    parser = argparse.ArgumentParser(description="Launch COSMOGEN")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--no-browser", action="store_true")
    parser.add_argument("--headless-sec", type=float, default=0.0, help="Run headless simulation for N sim seconds and exit")
    args = parser.parse_args()

    ensure_native_dll()

    if args.headless_sec > 0:
        run_headless_benchmark(args.headless_sec)
        return

    url = f"http://{args.host}:{args.port}"
    if not args.no_browser:
        def _open() -> None:
            time.sleep(1.1)
            webbrowser.open(url)
        threading.Thread(target=_open, daemon=True).start()

    print(f"COSMOGEN Observatory running at {url}")
    uvicorn.run("cosmogen.server:app", host=args.host, port=args.port, log_level="warning")


if __name__ == "__main__":
    main()
