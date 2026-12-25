# Embodied ALife — Project To-Do List

## Packaging & Sharing
- [x] **Compile `src/world.c` to WebAssembly (WASM)** via shared `src/frame_pack.h` + `src/wasm_bridge.c` + automatic GitHub Pages workflow (`.github/workflows/pages.yml`) so `web/c_viewer.html` runs standalone in any browser at native-C WASM speed with native `.emb` download/upload.

## Physics & Locomotion (v5 / v6)
- [x] **Fix `CELL_BRAIN`/`CELL_EYE` passive tail-splint keel & Euler spring-resonance exploits + add evolvable pure-RFT Stabilizer/Fin cell (`CELL_FIN`, v5.1–v5.2):**
  - Softened `CELL_EYE`/`CELL_BRAIN` passive hinge stiffness (`175 → 10`) & internal self-repulsion (`5.5 → 0.6`), plus CFL-stable mass-scaled spring stiffness & damping (`2B = 86 < 1H = 93`; `1G2B(0H)` resonance `117.4 → 3.6 px`).
  - Replaced artificial fin lift with **100% purely dissipative local-chord RFT drag** + CFL-stable viscoelastic fin-hinge damping and evolvable `(span 1..8, stiffness 1..8)` (`1H < 1H+F < 2H < 2H+F`, zero exploits; `7/7` tests PASS).
- [x] **Replace `myo_w` + `k_scull` scaffolding with pure-physics emergent locomotion (`Arm U+` / v6 `V6_PURE_RFT`):**
  - Strang-split symmetric implicit Galerkin slender-rod RFT (`g_par = 0.010, g_perp = 8.0`, 2 internal substeps, zero `k_scull`, zero `myo_w`, zero global clock), unclipped CFL-safe viscoelastic hinges (`k = 80/65`), slip-limited low-Re `CELL_CILIA` (`v_max = 0.65`, 1-mutation motility ramp from `1G`, clean Reynolds crossover), additive zero-tax stretch-reflex + proprioceptive `sens[0]` closed-loop CTRNN CPGs, plus active jaw-clamping metabolic & drag cost on `out[3]`.
- [x] **v6.7 Multi-Organ Radiation & Ecological Coexistence Campaign (`BENCHMARK_2M.md` Section 16):**
  - Diagnosed and resolved physical/ecological invasion barriers for all 5 specialized organs (`EYE`, `ARMOR`, `FIN`, `BRAIN`, `TOXIN`) without fake rewards or physics exploits:
    - **Vision + Supraspinal Brains (`CELL_EYE` + `CELL_BRAIN`):** Anatomical parent-segment gaze axis (fixes 84% backward-looking eyes on tail-first `2H` swimmers), invertible retinal opponent stereo basis (`sens[2..5]`: `eΔ, eΣ, tΔ, tΣ`), supraspinal reticulospinal rudder (`h[2..H-1] → w_out[7]`), and vertebrate gamma-efferent spindle co-activation (`bend0 - steer_bias`) so turning never stalls proprioceptive CPGs.
    - **Lighthill Fin-Fold Hydrodynamics (`CELL_FIN`):** Fin-fold blade extension inside implicit `galerkin_rod_pass` with wake shadowing (`cap 10.0`), obeying exact Scallop Theorem on `1H` (`real 2H vs 1H+FIN = +0.643`), zero `0H` exploit (`s = -0.026`), and `+137%` to `+244%` verified fin-fold speed boost on evolved `2H/3H` swimmers.
    - **Armor + Coral Shelf Washout Separation (`CELL_ARMOR`):** Removed lateral-bond parachute drag bug in `galerkin_rod_pass`, enforced Coral Shelf carbonate compensation cap in `kill_organism` & `predation`, and separated reef diffusion trapping from chemical washout (eliminating `N = 1440 / Pr = 0%` reef lock-in).
    - **Nematocyst Venom (`CELL_TOXIN`):** Capped harmless kin-bump `pain_accum` at `1.0f` (`pain_tox > 2.20f`) and added pre-bite sting mitigation + Newton-3rd-law jaw recoil (`+0.957` verified causal venom Δ).
    - **Trophic Stability:** Added Lindeman trophic conversion (`spec_eff <= 0.62`), Holling Type II `e_max` predator satiation, apex `CELL_JAW` metabolic demand, and closed the `C0 → C6` fake-carrion fermentation shortcut.
  - Validated across 3 independent `2M`-step `2×` seeds (`101, 202, 303`): zero extinctions (`minN = 82–322`), zero reef lock-in, `AH2 = 92–98%`, pure neural CPG verified, all 5 organs `>= 15%` in at least `2/3` seeds, `10/10` unit tests PASS (`-Wall -Wextra` zero warnings).

- [ ] **True Serial Multi-Hinge (`3H–5H`) Anguilliform Eels & Distributed Proprioception:**
  - Branched `3H–5H` bodies (`4G2M(3H)`, `1G5M(3H)`, `2G2M2J1T(4H)`) already emerge organically in v6.7, but true long serial `3H+` travelling-wave eels rarely outcompete lean `2H` swimmers because `sens[0]` only reads the first active hinge and `2H` already nears the RFT speed ceiling on short bodies.
  - Explore per-segment local proprioceptive phase coupling (`out[0..2]` + posterior hinge stretch feedback) and/or Reynolds-number thrust scaling / larger prey niches where longer `3H–5H` undulating bodies gain a genuine cruising efficiency advantage over `2H`.
- [ ] **Strictly Positional Armor & Naked-Pelagic vs. Armored-Reef Split:**
  - In v6.7j, thin `pa = 1` armor is cheaper than soft tissue (`mass = 0.96`, `maint = 0.78×`) and a single armor cell flips `bulky_unarmored` (`!has_armor`) into a whole-body coral-reef abrasion exemption, driving `ARMOR` to ~`99%` (Devonian ostracoderm ocean).
  - Make armor strictly physical/positional rather than a whole-body buff: raise the `pa = 1` mass/maint/drag floor above soft tissue (`mass >= 1.15`, `maint >= 1.0×`, `drag >= 1.35×`), compute reef crevice drag per-cell or by armor fraction/thickness instead of binary `!has_armor`, and shrink or remove the `0.22 * org_armor` flank-bite spillover so unarmored tails remain genuinely vulnerable unless physically plated — opening a true naked pelagic gazelle vs. armored reef turtle polymorphism (`ARM ~ 40–65%`).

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
- [x] **4M-step continuation benchmark:** Resumed v5.2 `t = 2M` snapshots (`s101`, `s202`) to `4M` steps (`BENCHMARK_2M.md` Section 13; `rel|dE| < 1e-9`, organic `FIN = 16%` `1G1M2J1A1F(2H)` breakout, all 3 knockouts `+` at `4M` on `s202`, and clear stationary-world Red-Queen plateau motivating v5.3 Shocks & Toxins).
- [x] **Save / Load world state snapshots** (`world_save` / `world_load`, `/api/save` & `/api/load` in `c_server.c`, Save/Load UI in `web/c_viewer.html`, and `[save_path]`/`[resume_path]` in `bench_1m.c`).
- [x] **Selectable RNG seed (CLI + Viewer UI)** (`./run_c_viewer.sh --seed <N>`, startup banner seed printout, and Seed/Replay UI in `web/c_viewer.html`).
