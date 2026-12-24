# `embodied-alife` — Compositional Spring-Cell + CTRNN Artificial Life Engine

A fast, strictly energy-conserving 2D embodied artificial life simulator written in pure C (`-O3`, zero external dependencies) with a real-time browser viewer (`3,000–6,000+ steps/sec` on 1 CPU core).

Organisms grow from a single primordial cell (`1G`) into articulated multicellular bodies with **9 specialized cell types** (including slip-limited swimming cilia, evolvable pure-RFT fins, and venom/toxin glands), **continuous-time recurrent neural networks (CTRNN)**, **pure-physics Strang-split implicit Galerkin slender-rod hydrodynamics**, **7-chemical cross-feeding metabolism (`C0–C6`)**, **persistent coral reef niche construction**, **ocean biomes with currents**, **selective environmental shocks**, and **kin-matched modular recombination**.

> **Run live in your browser (WebAssembly, zero install):** [`https://alife-osman.github.io/embodied-alife/`](https://alife-osman.github.io/embodied-alife/) (pass `?seed=101` to replay a specific seed!)

---

## Quick Start

### 1. Launch the Live Interactive Viewer
```sh
./run_c_viewer.sh
```
This compiles `embodied_server` (`-O3`), starts the local simulation server on `http://127.0.0.1:8765`, and opens the live viewer in your browser.

**Reproducible seeds & custom options:**
```sh
./run_c_viewer.sh --seed 101              # Replay an exact deterministic run
./run_c_viewer.sh --port 8766 --seed 202  # Custom port + seed
./run_c_viewer.sh 8765 snapshots/foo.emb  # Resume directly from a saved world snapshot
```

**Viewer features:**
- **Inspector & Live Neural Net:** Click any creature to inspect its body plan, enzymes, lineage, energy budget, and live CTRNN weights/activations (toggle **Follow** to track it).
- **Real-Time Ecological Plots:** Population/biomass, Lotka-Volterra **Phase** space, and cumulative top-clade **Muller** diagram.
- **Interactive Controls:** Flip ecology, biome, recombination, toxins, shocks, mutation, radial/segment duplication, separate **Nutrient Clouds** & **Coral Reefs** opacity sliders, and live shock triggers (`Storm` / `Upwell` / `Bleach`) live; save/load bit-exact `.emb` world snapshots; replay any RNG seed.

### 2. Run the Automated Verification Suite
```sh
make test
```
Runs **10/10 automated physics & conservation tests** (including creature-emitted toxins/venom + anti-splint, selective environmental shocks + v4 save/load, and v6 `Arm U+` pure-physics locomotion + `dt/2` convergence + active jaw cost):
1. **Exact Energy Ledger Conservation** across `E0`, `E0m`, `E1`, `E2`, and exploit-probe modes (`rel|dE| ~ 1e-13`–`1e-16` over 1,000 steps; `< 1e-9` over 2,000,000 steps).
2. **Newton-3rd-Law Anisotropic Swimming & Stereo Steering** (2-hinge CTRNN CPG oscillator).
3. **Physical Armor vs. Soft-Core Contact Predation** (`~10×` armor protection, exact energy transfer + heat dissipation).
4. **6,000-Step Evolution & Throughput Benchmark** (`E1` cross-feeding vs. `E2` predation).
5. **Bit-Exact World Snapshot Save / Load Round-Trip** (`v3` `.emb` format, `dE = 0.0`, identical RNG state).
6. **Persistent Biofilm / Coral Matrix Niche Construction** (`~3.7×` reef refuge cover, exact ledger).
7. **v5/v5.2 Modules** — local proprioceptive stretch-reflex vs. CPG, 3 ocean biomes (Gyre / Reef / Abyssal), kin-matched recombination, and pure-RFT evolvable fins (`1H < 2F`, `2B < 1H`, zero exploits).

### 3. Run a Headless 2M-Step Benchmark
```sh
make bench_1m
./bench_1m 101 2000000 2 1.40 snapshots/run_s101.emb - 1 1 5
```
Logs population/trait trajectories, evolved fin `(span, stiffness)`, time-shift competition matrices, and causal `EYE`/`BRAIN`/`REC` knockouts.

---

## Core Architecture

- **9 Cell Types (`src/world.h`, `src/world.c`):**
  - `G` **Gut** — catalyzes one of 7 conserved chemical substrates (`C0 → C1 → … → C6`) with exact `int64` molecule counts.
  - `M` **Muscle** — drives articulated viscoelastic spine hinges under pure Newton-3rd-law Strang-split implicit Galerkin RFT drag (zero external thrusters, zero global clock).
  - `C` **Cilia** — slip-limited low-Re ciliary propulsion cell (`v_max = 0.65`) providing a 1-mutation larval motility ramp from `1G`, cleanly beaten and shed by larger undulatory muscle swimmers.
  - `E` **Eye** — directional raycast vision reading kin/non-kin `surface_tag` color, distance, and reef cover.
  - `J` **Jaw** — contact predation (and coral-wall cracking) with active jaw-clamping metabolic/drag cost (`out[3]`), tag specificity, and exact energy efficiency (`0.70`).
  - `A` **Armor** — heavy outer shell plates protecting internal soft cells (`~10×` predation attenuation) and secreting calcified coral reefs (`out[4]`).
  - `B` **Brain** — expands the organism's CTRNN hidden neurons (`+2` per brain cell, 1-mutation NEAT-style complexification).
  - `F` **Fin** — 100% purely dissipative local-chord Resistive Force Theory (RFT) hydrofoil with CFL-stable viscoelastic hinge damping and evolvable `(span 1..8, stiffness 1..8)`.
  - `T` **Toxin** — chemical defense / venom gland secreting short-lived energy-conserving toxin plumes (`100% → Heat H`) and inflicting contact venom pain on non-kin predators.
- **Strict Conservation:** Every joule of inflow `I`, metabolic/mechanical heat `H`, senescence sink `S`, chemical potential, coral matrix potential, and organism energy `E` is tracked on an exact global energy ledger.
- **Biomes & Niche Construction:** 3 spatial ocean biomes (Gyre currents, Reef shelf, Abyssal depths) plus organism-secreted persistent coral reefs that weather slowly back to heat.

---

## Repository Layout
- [`src/world.h`](src/world.h) & [`src/world.c`](src/world.c) — Core physics, `int64` chemistry, CTRNN, biomes, reef matrix, and evolution engine.
- [`src/c_server.c`](src/c_server.c) — Zero-dependency POSIX HTTP + binary frame streaming server.
- [`web/c_viewer.html`](web/c_viewer.html) — Live HTML5 Canvas renderer, inspector, and ecological telemetry dashboard.
- [`src/test_suite.c`](src/test_suite.c) — 7/7 unit & conservation verification tests.
- [`src/bench_1m.c`](src/bench_1m.c) — Multi-million-step benchmark, time-shift competition matrix, and neural knockout suite.
- [`run_c_viewer.sh`](run_c_viewer.sh) & [`Makefile`](Makefile) — Build and launch scripts.
- [`DESIGN.md`](DESIGN.md) — Core physics, chemistry, and CTRNN specification.
- [`BENCHMARK_2M.md`](BENCHMARK_2M.md) & [`REPORT_V5_FACTORIAL.md`](REPORT_V5_FACTORIAL.md) — Long-run evolutionary benchmark and 32M-step factorial reports.
- [`TODO.md`](TODO.md) — Roadmap of upcoming mechanics and experiments.
