# Embodied ALife — Project To-Do List

## Packaging & Sharing
- [x] **Compile `src/world.c` to WebAssembly (WASM)** via shared `src/frame_pack.h` + `src/wasm_bridge.c` + automatic GitHub Pages workflow (`.github/workflows/pages.yml`) so `web/c_viewer.html` runs standalone in any browser at native-C WASM speed with native `.emb` download/upload.

## Physics & Locomotion (v5 / v6)
- [x] **Fix `CELL_BRAIN`/`CELL_EYE` passive tail-splint keel & Euler spring-resonance exploits + add evolvable pure-RFT Stabilizer/Fin cell (`CELL_FIN`, v5.1–v5.2):**
  - Softened `CELL_EYE`/`CELL_BRAIN` passive hinge stiffness (`175 → 10`) & internal self-repulsion (`5.5 → 0.6`), plus CFL-stable mass-scaled spring stiffness & damping (`2B = 86 < 1H = 93`; `1G2B(0H)` resonance `117.4 → 3.6 px`).
  - Replaced artificial fin lift with **100% purely dissipative local-chord RFT drag** + CFL-stable viscoelastic fin-hinge damping and evolvable `(span 1..8, stiffness 1..8)` (`1H < 1H+F < 2H < 2H+F`, zero exploits; `7/7` tests PASS).
- [ ] **Replace `myo_w` + `k_scull` scaffolding with pure-physics emergent locomotion** (v5 Option A local stretch-reflex currently under test in overnight `2×2×2` factorial; next step: remove `k_scull` completely or test Option B):
  - **Option A — Local proprioceptive stretch-reflex (C. elegans / leech style):** Give each `CELL_MUSCLE` a local stretch-triggered contraction/recovery state so tonic neural drive `u` causes adjacent muscles to mechanically stretch each other through the springs and self-organize a traveling wave under pure Newton-3rd-law anisotropic drag (zero `k_scull`, zero `myo_w`, zero global `sin(0.15·t)` clock), while allowing the CTRNN brain to steer or override the gait directly.
  - **Option B — Separate `CELL_CILIA` (flagellum) from pure-RFT `CELL_MUSCLE`:** Let single-celled / early multicellular organisms evolve autonomous beating cilia first, and then evolve pure Newton-3rd-law undulatory muscles + neural CPGs on top of already-motile bodies.

## Interactions & Behavioral Coevolution (Future)
- [x] **Selective Environmental Shocks / Catastrophes (Punctuated Equilibrium, v5.3 `V5_SHOCKS`):**
  - Aperiodic recoverable upheavals (`140k–300k` steps apart, lasting `18k–32k` steps) + live viewer trigger buttons (`⚡ Storm`, `🌋 Upwell`, `🪸 Bleach`, `Calm`) and HUD countdown:
    - **Super-Storm / Current Reversal:** `2.5×` reversed Gyre currents + scouring.
    - **Chemical Upwelling Shift:** Non-cradle inflow shifts `C0 → C1/C2` (exact `I` ledger).
    - **Reef Bleaching / Relocation:** Rapid coral dissolution (`100% → Heat H`) in one quadrant while blooming nutrients in the opposite quadrant.
- [x] **Creature-Emitted Toxins & Aposematic Warning Colors (Chemical Defense / Venom / Allelopathy, v5.3 `V5_TOXIN` / `CELL_TOXIN`):**
  - Energy-conserving short-lived toxin plume (`TOXIN_POT = 2`, ~24-step decay `100% → Heat H`), active (`out[5]`) + pain-reflex emission, contact venom jolt on predation bite, kin-tag immunity (`Hamming <= 2`), foreign-toxin sensory channel (`sens[0]`), and neon-magenta viewer plume/cell rendering.
- [ ] **New organism-to-organism interactions (`out[5]` Bioluminescence & Parasitic/Reef Latching):**
  - **Bioluminescent signaling/lures (`out[5]`):** Let organisms actively modulate a visual beacon/glow on their `surface_tag` channel (enabling anglerfish lures, warning flashes, schooling signals, and active aggressive mimicry).
  - **Physical adhesion / latching:** Allow jaws or adhesive hooks to latch onto larger hosts (true ectoparasites riding whale-grazers!) or anchor onto coral reefs against currents.

## Future Architecture — Cross-Platform Synthesis
- [ ] **Combinatorial Flow-Lenia (Modular CTRNN-Modulated `porg`):** Combine Flow-Lenia's continuous soft-matter morphogenesis/individuality with `embodied-alife`'s combinatorial organ-graph + neural control:
  - Variable-length set of localized soft-matter "organ channels" (propulsive dipole kernel, shell membrane kernel, enzyme gland, sensory eye-spot) living in one continuous PDE fluid (organic deformation, crevice squeezing, emergent fission).
  - Decoupled lightweight expandable CTRNN signaling graph reading per-channel scalar/gradient summaries and modulating kernel weights $h_{ij}(t)$ and taxis gains in real time, so adding new organs/behaviors doesn't shatter the core locomotion soliton.
  - **Reproduction via Zygote Budding + Soft-Matter Embryogenesis:** Mature adults bud off a tiny conserved single-channel zygote droplet (`A_0`) carrying the mutated/recombined organ-graph genome; as the droplet feeds and grows, organ channels differentiate sequentially via mass/morphogen thresholds (core droplet → symmetry-breaking propulsion dipole → anterior eye-spot / outer armor mantle / enzyme glands), avoiding binary-fission mangling of asymmetric organs.
  - Pair with ecological & diagnostic ports: Ephemeral Wisps, Biofilm Matrix $B$, Gyre Biomes, Kin-Matched Recombination, and Time-Shift/Knockouts.

## Experiments & Analysis
- [x] **2M-step headless benchmarks (v3, v4, v4.1, v4.2 reefs/atolls, radial/seg)** with time-shift matrices, functional knockouts (`EYE`, `BRAIN`, `REC`), reflex-vs-CPG telemetry, and resumable `.emb` snapshots (see `BENCHMARK_2M.md`).
- [x] **Overnight v5 `2×2×2` Full Factorial (`32M` steps, `REPORT_V5_FACTORIAL.md`)** + v5.1 size-neutral recombination & `CELL_FIN` default build.
- [ ] **4M-step continuation benchmark:** Resume saved `t = 2M` snapshots to `4M` steps.
- [x] **Save / Load world state snapshots** (`world_save` / `world_load`, `/api/save` & `/api/load` in `c_server.c`, Save/Load UI in `web/c_viewer.html`, and `[save_path]`/`[resume_path]` in `bench_1m.c`).
- [x] **Selectable RNG seed (CLI + Viewer UI)** (`./run_c_viewer.sh --seed <N>`, startup banner seed printout, and Seed/Replay UI in `web/c_viewer.html`).
