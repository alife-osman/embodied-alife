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

- [x] **True Serial Multi-Hinge (`3H–5H`) Anguilliform Eels & Distributed Proprioception (v6.9–v6.9.1):**
  - Slender-body wake drafting (`0.42×` Stokes drag + `0.65×` tangential skin friction on inline interior spine vertebrae + Reynolds fineness thrust scaling `1.00–1.42×` for `2H → 5H`), distributed brain proprioception (`0.72·bend[0] + 0.28·bend[1]`), neural-gated lamprey spinal mechanosensory relay on midline posterior hinges (`act_hi >= 2`, exact `0.0 px` stillness at `u = 0`), Hox/mutation muscle phase staggering, size-structured predation gape/momentum (`(M_atk/M_vic)^0.38` capped `[0.50, 1.25]`), Kleiber's Law `M^0.78` soma maintenance + `M^0.25` allometric lifespan + sub-linear large-body egg provisioning, and `O(H²)` upkeep for 3+ stacked brains (`1H=1.0 px, 2H=343, 3H=555, 4H=705, 5H=820 px`, `dt/2 = 0.52%`; 3-seed `2M` benchmark verified `0.000e+00`–`9.64e-16` ledger, zero `1,440` cap-hitting, `s_rec = +1.431`, `3H–8H` eels & sharks).
- [x] **Strictly Positional Armor & Carrying-Capacity Calibration (v6.9–v6.9.1):**
  - Raised `pa = 1` armor above soft tissue (`mass = 1.03`, `drag = 1.21×`), shifted bite protection strongly positional (`2.35× local` plate vs `0.18× flank`), lowered streamlined tangential rod drag (`0.0045 * arm_pa`, new armor `pa = 2`), replaced the binary `!has_armor` reef VIP pass with per-cell reef crevice drag (`1 - 0.85·arm_frac`), narrowed Coral Shelf (`bw[1] > 0.30`, `mat/(mat+18)`), and nudged Kleiber `maint_base` (`0.045 → 0.052`) — achieving sustained `21–63%` armor polymorphism and zero `1,440` cap-hitting across `2M` steps.

## Future Frontiers — Next Qualitative Leaps in Complexity
- [ ] **Physical Latching, Symbiosis & Coloniality:**
  - Allow jaws or adhesive hook cells to form temporary physical spring-bonds onto reefs (anchored filter-feeders resisting Gyre currents/storms) or onto other organisms — unlocking **ectoparasites riding large swimmers**, **predatory grappling/constriction**, **cleaner-fish symbiosis**, and **emergent colonial super-organisms (siphonophores)**.
- [ ] **Active Bioluminescent Signaling, Deception & Sociality (`out[5]`):**
  - Let brains dynamically modulate a visual beacon/glow on their `surface_tag` channel (and/or emit chemical pheromones) — enabling **anglerfish lures, warning/distraction flashes, Batesian/Müllerian mimicry, and schooling or pack-hunting coordination** (giving `H = 6–8` brains genuinely game-theoretic tasks).
- [ ] **Lifetime Learning (Reward/Pain-Modulated Hebbian Synaptic Plasticity):**
  - Add lightweight neuromodulated Hebbian weight updates driven by feeding gain (`+dE`) and pain (`pain_accum`) with homeostatic decay toward the inherited genome weights — enabling within-lifetime associative learning (e.g., learning to avoid venomous mimics or track a shock-shifted upwelling nutrient tier, unlocking the **Baldwin effect**).
- [ ] **Optional Concave Reef-Raider Armor Curve & Late-Shock Extinction Guard:**
  - If desired for future tuning, test a mild concave reef-abrasion shield (`min(1, 2.5 * arm_frac)`) so 1–2 nose plates let armored sharks raid deep Coral Shelf refuges, plus a gentle unarmored-ocean shock buffer to prevent rare late `Rf = 0%` shock-predator overshoots (`v6.9.1 s101` at `t = 1.4M→1.6M`).

## Completed Interactions & Ecological Systems
- [x] **Selective Environmental Shocks / Catastrophes (Punctuated Equilibrium, v5.3 `V5_SHOCKS`):**
  - Aperiodic recoverable upheavals (`140k–300k` steps apart, lasting `18k–32k` steps) + live viewer trigger buttons (`⚡ Storm`, `🌋 Upwell`, `🪸 Bleach`, `Calm`) and HUD countdown:
    - **Super-Storm / Current Reversal:** `2.5×` reversed Gyre currents + scouring.
    - **Chemical Upwelling Shift:** Non-cradle inflow shifts `C0 → C1/C2` (exact `I` ledger).
    - **Reef Bleaching / Relocation:** Rapid coral dissolution (`100% → Heat H`) in one quadrant while blooming nutrients in the opposite quadrant.
- [x] **Creature-Emitted Toxins & Aposematic Warning Colors (Chemical Defense / Venom / Allelopathy, v5.3 `V5_TOXIN` / `CELL_TOXIN`):**
  - Energy-conserving short-lived toxin plume (`TOXIN_POT = 2`, ~24-step decay `100% → Heat H`), voluntary (`out[4]`) + pain-reflex emission, pre-bite contact venom recoil, kin-tag immunity (`Hamming <= 2`), foreign-toxin sensory channel, and spiky aposematic nematocyst star viewer rendering.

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
- [x] **50M-step (`5 × 10M`) Open-Endedness & `v6.9.3` Equilibrium Benchmark (`BENCHMARK_10M.md`, `src/bench_long.c`):**
  - Completed `3 × v6.9.1` (`s404`, `s505`, `cont645`) and `2 × v6.9.3` (`s701`, `s703`, plus logged `s702` early predator-wave extinction) runs (`rel|dE| = 2.4e-16` to `1.4e-15`, up to `G = 10,265` generations, `104` unique clades, `5/10` adjacent Red-Queen reversals, `s_brn_ko = +0.784` via brain exaptation at `10.65M`, de novo `s_eye_ko = +0.349` at `10.0M`, and `v6.9.3` cap-free living-reef validation).

## Publication & Rigorous Validation Roadmap
- [ ] **Publishable Paper Package (Target: ALIFE Conference / *Artificial Life* Journal / GECCO OEE Track):**
  - **Reframed thesis (Causal Invariance, not Co-Design):** Rather than claiming "convergence" across co-designed engines, show that **toggling the exact same ecological/developmental law OFF within each substrate** produces the same directional causal effect across **three distinct physical substrates** (`LMW` abstract lattice + `embodied-alife` articulated rods + `C-F-L` continuous GPU PDE).
  - **Three Primary Pre-Registered Claims (`N = 15–20` held-out seeds per arm, same frozen binary & commit SHA, seed as the statistical unit, Mann–Whitney / permutation CI):**
    1. **Claim 1 (Trophic Bifurcation):** Convex physiological allocation (`α > 1` vs `α = 0`) causes bimodal guild separation across `embodied-alife`, `C-F-L`, and LMW (Factorial 2).
    2. **Claim 2 (Embodied Cognition & Invasion Barriers):** Evolved brains and vision are causally load-bearing (`s_eye_ko`, `s_brn_ko` median & 95% CI across `N` seeds) and depend causally on invasion-barrier synaptogenesis (`sw_gated_eyes` + zero-mean sprouts ON vs OFF).
    3. **Claim 3 (Sustained Non-Transitive Red Queen Dynamics):** Frame precisely as *"sustained non-transitive Red Queen dynamics with recurring functional innovation above neutral baselines"* (not overclaimed "open-ended evolution"), tested against **both** a **frozen-genome neutral-drift arm** (only neutral markers mutating at matched `N`/turnover) and a **static-environment control** (shocks + dynamic reefs OFF).
  - **Null Distributions & Progress Metric Validation:**
    - Build a replicated **self-vs-self null distribution** (fixing the `±0.18` noise overlap with `bench_long`'s `-0.10` reversal flag) and require mutual-invasion asymmetry outside the `95%` null before calling a reversal.
    - Validate every progress/novelty metric (`NewSigs`, reversal rate, C-F-L `STALL-TRACKER`) on **both** a **negative control** (neutral/frozen runs register `~0`) and a **positive control** (known ongoing directional adaptation is reliably detected).
  - **Pre-Registration & Robustness:** Write `PREREGISTRATION.md` with frozen git checksum, exact primary outcomes, power justification (`N ≥ 15–20` seeds per arm), decision rules, and an **exhaustive outcome-combination interpretation table** *before* launching held-out runs; pair with a `±20%` parameter sensitivity sweep (`maint_cell`, `α`, `inflow_interval`, `reef_weathering`) to rule out a knife-edge tuned point.
  - **Adversarial Physics Debugging (Exploit Audit Section):** Report discovered scaffold exploits as a primary scientific finding (Purcell `1H` Scallop exploits, `1G2B(0H)` Euler spring resonance, tail-fin eyes, `k_scull` pump, `C0→C6` fake carrion, `01+Pr` omnivore shortcut, concrete reef bunkers) and claim *"no known remaining exploits (verified by automated probe suite)"* rather than *"zero-exploit"*.
  - **Mechanistic Case Studies (Explicitly Separate from Multi-Seed Statistics):** Present `cont645`'s 3-stage brain exaptation (`EYE → 0%`, `h2–h3` repurposed into a food/reef-building state machine, `s_brn_ko = +0.784`), `Angler_13c`'s Hopf-bifurcation carrion switch, `s202`'s frozen trap-door stonefish, and the 3-way Rock–Paper–Scissors tournament as clearly labeled lineage case studies.
