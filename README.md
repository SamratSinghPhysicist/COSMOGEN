# COSMOGEN

**COSMOGEN** is a real-world emergent life, physics, chemistry, biology, and independent intelligence simulator built from first principles to run on CPU-only machines (8 GB RAM, zero GPU, $0 cost).

## Design Principles

1. **Zero Pre-Programmed Behavior or Knowledge:** Creatures start knowing nothing about berries, water, fire, stones, clothes, or society. Every belief, tool technique, emotional attitude, social norm, and vocal symbol is learned through physical trial, prediction error, observational imitation, and life history.
2. **Emergent Physics & Chemistry:** Matter has continuous chemical composition (`water`, `cellulose`, `carbohydrate`, `protein`, `lipid`, `silicate`, `metal`, `alkaloid_toxin`, `pathogen_load`) and mechanical/thermal properties (`hardness`, `brittleness`, `sharpness`, `length_reach`, `flexibility`, `insulation`, `temperature`, `burn_rate`). Fracture knapping, compound tool binding, friction fire, cooking denaturation, and hide insulation emerge directly from physics and thermodynamics.
3. **Real Physiology, Reproduction & Open-Ended Evolution:** Continuous hydration, glucose/fat/muscle reserves, thermoregulation, bleeding/immunity, hormones, sexual reproduction, gestation, live birth of helpless infants, and 32-gene recombined genetic inheritance without preset tech or evolution trees.
4. **Species-Authentic Biology Without Scripts:** Humans, canids (dogs/wolves), felids (cats), and herbivores run the same Predictive-Affective World-Model Mind (PAWM), differentiated purely by sensory organs, anatomy, cortical prototype capacity, social imitation weight, and planning horizon.

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for the full technical architecture.

## Quick Start

```bash
python run.py
```

Requirements: Python 3.10+ (with `fastapi`, `uvicorn`, `numpy`) and MinGW-W64 `g++` (automatically compiles `engine_cpp/cosmogen_core.dll` on first run).
