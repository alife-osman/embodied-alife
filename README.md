# `embodied-alife` — Pure-Physics Embodied Artificial Life Engine (v6.9.5)

A fast, strictly energy-conserving 2D embodied artificial life simulator written in pure C11 (`-O3`, zero external dependencies) with both a native HTTP viewer and a standalone WebAssembly (WASM) browser build.

Starting from motionless single-cell protocells (`1G`), organisms evolve de novo into articulated multicellular swimmers, undulating `3H–5H` eels, armored reef builders, venomous grazers, multi-jawed apex sharks, and creatures with two-layer nervous systems — all governed by **100% pure-physics Galerkin slender-rod hydrodynamics**, **exact `int64` chemistry**, and a **machine-epsilon Kahan energy ledger (`0.000e+00` to `< 1.5 × 10⁻¹⁵` over 10,000,000 steps)**.

> **Run live in your browser (WebAssembly, zero install):** [`https://alife-osman.github.io/embodied-alife/`](https://alife-osman.github.io/embodied-alife/)  
> *(Pass `?seed=101` to replay a deterministic seed directly in WASM!)*

---

## Key Scientific & Emergent Highlights

All verified from blind `1G` primordial protocells across multi-million-step headless benchmarks ([`BENCHMARK_2M.md`](BENCHMARK_2M.md), 50M-step campaign in [`BENCHMARK_10M.md`](BENCHMARK_10M.md)):

- **Zero-Exploit Pure-Physics Locomotion (`V6_PURE_RFT`):**
  - Strang-split symmetric implicit Galerkin Resistive Force Theory (RFT) with **exact Purcell Scallop Theorem** (`1H = 1.0–1.46 px`), **exact `u = 0` stillness** (`0.0 px`), and **`dt/2 = 0.52%`** numerical convergence — zero artificial sculling thrusters, zero global clocks.
  - **De novo Cambrian transition:** Blind `1G` dots evolve slip-limited low-Re ciliates (`CELL_CILIA`), then transition into `2H–5H` muscular swimmers driven by **closed-loop proprioceptive neural CPGs** (knocking out proprioception `sens[0]` collapses swimming by `95–99%`; causal recurrent knockout `s_rec` reaches **`+1.431`**; evolved populations beat hand-tuned founders in head-to-head competition).
  - **Anguilliform eel scaling (`1H → 5H`):** Slender-body wake drafting on inline spine vertebrae + neural-gated lamprey spinal mechanosensory relay yields monotonic speed and cruising efficiency scaling (`1H: 1.0 px` → `2H: 343 px` → `3H: 555 px` → `4H: 705 px` → `5H: 820 px`, `u = 0: 0.0 px`).
- **De Novo Two-Layer Visual Brains (`EYE + BRAIN`):**
  - Anatomical parent-segment gaze + retinal opponent stereo (`eΔ, eΣ, tΔ, tΣ`) + **vertebrate gamma-efferent spindle co-activation** (`bend0 - steer_bias`) let supraspinal `CELL_BRAIN` neurons steer without stalling the spinal CPG.
  - Evolved de novo in `v6.7e s202` (`2G2M2E1B(2H)`): spinal CPG on `h[0..1]` (`PureCPG = 964 px → 8.1 px` on `sens[0]` KO) coupled to an **optic tectum in `h[3]`** steering *toward* food wisps and *away* from approaching predators (live knockouts `s_eye_ko = +0.347`, `s_brn_ko = +0.409`, `s_rec = +0.809`).
- **Multi-Organ Ecological Radiation (All 5 Specialized Organs Causally Verified):**
  - **Lighthill Fin-Folds (`CELL_FIN`):** Wake-shadowed blade extension inside implicit RFT (`+137%` to `+244%` verified fin-ablation speed boost on evolved swimmers, zero `0H/1H` exploit).
  - **Positional Armor & Coral Reefs (`CELL_ARMOR`):** Evolvable plate thickness (`pa = 1..8`, visually rendered from sleek pale-gold scales to beveled bronze plate), strongly positional bite defense (`2.35×` direct plate vs `0.18×` flank), per-cell reef-abrasion shelter, and calcified Coral Shelf reef construction (`ARM` polymorphism `21–63%`).
  - **Nematocyst Venom & Allelopathy (`CELL_TOXIN`):** Spiky aposematic stingers inflicting pre-bite jaw mitigation + Newton-3rd-law recoil (`+0.957` causal venom Δ) plus kin-immune chemical turf-warfare plumes.
  - **6-Tier Cross-Feeding & Size-Structured Predation:** Full conserved `C0 → C1 → C2 → C3 → C4 → C5 → C6` redox cascade, Kleiber's Law (`M^0.78`) metabolic allometry, size-structured gape predation, and `6–13`-cell evolved predators (`3H–8H` kraken & armored sharks).
- **50-Million-Step Open-Endedness & Red-Queen Campaign (`BENCHMARK_10M.md`):**
  - Across five completed `10M`-step runs (`3 × v6.9.1` + `2 × v6.9.3`, `G = 6,675 → 10,265` generations), ecosystems show **non-saturating clade novelty** (up to **`104` unique `>= 3%` clades**, `+2` to `+15` new clades in `8M–10M`), **non-transitive time-shift reversals** (up to `5/10` adjacent `1M` epochs), and **causally load-bearing brains and eyes at `10M+` steps** (`cont645` `s_brn_ko = +0.784` at `10.65M` with `SELF = +0.004`; `s703` de novo `s_eye_ko = +0.349` at `10.0M` on `c = 9.1, H = 4.1, EYE 98%, BRN 98%, FIN 97%` swimmers).
  - **`v6.9.3–v6.9.5` Living Coral Atolls, Archipelago Straits & Cranial Brains:** Randomized birth-slot scan order, faster reef weathering + coral-cracking jaws, active hinge ATP work cost (`maint_base=0.050, maint_cell=0.013`) keeping both `< 200k` Cambrian breakouts and cap-free carrying capacity (`N ≈ 1,095` even at `Pr = 0%`), **`k = 1..3` multiharmonic archipelago topography** with contour-aligned strait jets, **solid-rock nutrient shadowing** (rim-only trapping that hollows thick coral slabs into ringed atolls & surge channels), and **physical `CELL_BRAIN` bite vulnerability** mitigated by adjacent `CELL_ARMOR` cranial shielding.
- **Exact Conservation (`rel|dE| < 1.5 × 10⁻¹⁵`):**
  - Every joule of nutrient inflow `I`, metabolic/mechanical heat `H`, senescence/washout sink `S`, chemical potential, reef matrix, toxin plume, and structural/metabolic biomass `E` is tracked with Kahan-compensated summation (`0.000e+00` to `1.42 × 10⁻¹⁵` over `10,000,000` steps and `8.09M` births).

---

## Quick Start

### 1. Launch the Live Interactive Viewer (Native C `-O3`)
```sh
./run_c_viewer.sh
```
Compiles `embodied_server` (`-O3`), starts the local streaming server on `http://127.0.0.1:8765`, and opens the live HTML5 viewer.

**Reproducible seeds & snapshot resumption:**
```sh
./run_c_viewer.sh --seed 101              # Replay an exact deterministic run
./run_c_viewer.sh --port 8766 --seed 202  # Custom port + seed
./run_c_viewer.sh 8765 snapshots/foo.emb  # Resume directly from a saved .emb world snapshot
```

**Viewer features:**
- **Inspector, Live Creature Portrait & Neural Net:** Click any creature to inspect its live animated close-up portrait, body plan, enzymes, armor plate thicknesses (`Arm 4+6`), jaw specificity, lineage, energy budget, and live CTRNN weights/activations (`Pr, cΣ, eΔ, eΣ, tΔ, tΣ, En, Pn, 1, Rf, dΣ → H0, H1, H2, Jw, Sc, St, Ci, Rd`); toggle **Follow** to track it.
- **Real-Time Ecological Plots:** Population/biomass, Lotka-Volterra **Phase** space, and cumulative top-clade **Muller** diagram.
- **Interactive Controls:** Toggle ecology, biomes, recombination, toxins, shocks, mutation, radial/segment duplication, separate **Nutrient Clouds** & **Coral Reefs** opacity sliders, and live shock buttons (`⚡ Storm` / `🌋 Upwell` / `🪸 Bleach` / `Calm`); save/load bit-exact `v1–v4` `.emb` snapshots.

### 2. Run the Automated Verification Suite (`10/10` Tests)
```sh
make test
```
Runs **10/10 automated physics, conservation, and regression tests** (compiled with `-O3 -std=c11 -Wall -Wextra`, zero warnings):
1. **Exact Energy Ledger Conservation** across `E0`, `E0m`, `E1`, `E2`, and exploit-probe modes (`rel|dE| ~ 10⁻¹⁵–10⁻¹⁶`).
2. **Newton-3rd-Law Anisotropic Swimming & Stereo Steering** (2-hinge CTRNN CPG oscillator).
3. **Physical Armor vs. Soft-Core Contact Predation** (`~6.6×` direct plate protection, exact ledger).
4. **6,000-Step Evolution & Throughput Benchmark** (`E1` cross-feeding vs. `E2` predation).
5. **Bit-Exact World Snapshot Save / Load Round-Trip** (`dE = 0.0`, identical RNG state).
6. **Persistent Biofilm / Coral Matrix Niche Construction** (`3.86×` reef refuge cover, exact ledger).
7. **v5 Modules** — local stretch-reflex vs. neural CPG (`3.26×`), 3 ocean biomes, kin-matched recombination, and pure-RFT fins.
8. **Creature-Emitted Toxins, Contact Venom, Kin Immunity & Anti-Splint** (`100% → Heat H`).
9. **Selective Environmental Shocks** (Storm / Upwelling / Bleaching) & `v4` snapshot compatibility.
10. **v6 Arm U+ Pure-Physics Locomotion** (`u = 0: 0.0`, Purcell Scallop `1H = 1.46 px`, slip-limited `CILIA`, `dt/2 = 0.52%`, active jaw work cost).

### 3. Run a Headless 2M-Step Evolutionary Benchmark
```sh
make bench_1m
./bench_1m 101 2000000 2 1.40 snapshots/run_s101.emb - 1 1 61
```
Logs population/organ trajectories, evolved fin `(span, stiffness)`, adjacent & long-span time-shift competition matrices, and causal `REC`/`EYE`/`BRAIN` knockouts.

---

## Core Architecture

- **9 Cell Types ([`src/world.h`](src/world.h), [`src/world.c`](src/world.c)):**
  - `G` **Gut** — catalyzes one of 7 conserved `int64` chemical substrates (`C0 → … → C6`) under a Pfeiffer/Schuster rate–yield trade-off and `x^α` shared trophic allocation.
  - `M` **Muscle** — drives articulated viscoelastic spine hinges under Strang-split implicit Galerkin RFT drag, slender-body wake drafting, and midline `3H–5H` spinal mechanosensory relay.
  - `C` **Cilia** — slip-limited low-Re ciliary squirmer providing a 1-mutation larval motility ramp from `1G`, cleanly outrun and shed by larger muscular swimmers.
  - `E` **Eye** — anatomical directional vision cone + 3-ray plankton fan feeding retinal opponent stereo channels (`eΔ, eΣ, tΔ, tΣ`) and occluded by murky Abyssal water or dense coral walls.
  - `J` **Jaw** — contact predation and coral-wall grazing with active jaw-clamping metabolic/drag cost (`out[3]`), tag-specificity vs. Lindeman efficiency trade-off, Holling Type II satiation, and mass-ratio gape scaling.
  - `A` **Armor** — evolvable calcified dermal carapace (`pa = 1..8`) offering positional bite defense, per-cell reef-abrasion shelter, and persistent Coral Shelf reef calcification (`out[4]`).
  - `B` **Brain** — expands CTRNN hidden neurons (`+2` per brain cell, unlocking the supraspinal reticulospinal rudder `out[7]` with gamma-efferent spindle co-activation and `O(H²)` synaptic upkeep for 3+ stacked brains).
  - `F` **Fin** — Lighthill/Gray-Hancock fin-fold blade extension inside implicit Galerkin RFT with wake shadowing and evolvable `(span 1..8, stiffness 1..8)`.
  - `T` **Toxin** — aposematic venom/nematocyst gland inflicting pre-bite jaw recoil + venom burn and emitting short-lived kin-immune allelopathic toxin plumes (`100% → Heat H`).
- **Biomes, Reefs & Shocks:** 3 smooth torus-periodic ocean biomes (**Pelagic Current Gyre**, **Sunlit Coral Shelf**, **Murky Abyssal Trench**), organism-secreted coral reefs confined to the Coral Shelf, and aperiodic recoverable environmental shocks (**Super-Storm**, **Chemical Upwelling**, **Reef Bleaching**).

---

## Repository Layout
- [`src/world.h`](src/world.h) & [`src/world.c`](src/world.c) — Core Galerkin RFT physics, `int64` chemistry, CTRNN, Kahan exact ledger, biomes, reefs, toxins, shocks, and evolution engine.
- [`src/frame_pack.h`](src/frame_pack.h) — Shared `EMB4` binary frame encoder used identically by native C and WASM builds.
- [`src/c_server.c`](src/c_server.c) — Zero-dependency POSIX HTTP + binary frame streaming server.
- [`src/wasm_bridge.c`](src/wasm_bridge.c) — Emscripten WebAssembly bridge powering GitHub Pages.
- [`web/c_viewer.html`](web/c_viewer.html) — Live HTML5 Canvas renderer, organism/CTRNN inspector, and ecological telemetry dashboard.
- [`src/test_suite.c`](src/test_suite.c) — 10/10 physics, conservation, and snapshot regression suite.
- [`src/bench_1m.c`](src/bench_1m.c) & [`src/bench_long.c`](src/bench_long.c) — `2M`- and `10M`-step evolutionary benchmark harnesses, 11-epoch time-shift competition matrices, and causal neural/organ knockout suites.
- [`run_c_viewer.sh`](run_c_viewer.sh) & [`Makefile`](Makefile) — Native build and launch scripts.
- [`DESIGN.md`](DESIGN.md) — Core physics, chemistry, and CTRNN specification.
- [`BENCHMARK_10M.md`](BENCHMARK_10M.md), [`BENCHMARK_2M.md`](BENCHMARK_2M.md) & [`REPORT_V5_FACTORIAL.md`](REPORT_V5_FACTORIAL.md) — `50M`-step (`v6.9.1` / `v6.9.3`) open-endedness campaign, `v1 → v6.9.1` evolutionary benchmark logs, forensic creature dossiers, and `32M`-step factorial report.
- [`TODO.md`](TODO.md) — Completed milestones and future open-endedness frontiers.
