# Embodied Alife — 2,000,000-Step Benchmark Report (Engine v3)

**Date:** 2026-12-23  
**Seeds:** `101`, `202` (`2 × 2,000,000 = 4,000,000` steps; `~2,241–2,283` generations per seed)  
**Config:** `ECO_E2`, `1280×1280` (`128×128` grid, `max_orgs = 1440`), `Many Faint Wisps` (`mode = 2`), `sw_alloc_alpha = 1.40`, `sw_gated_eyes = true`, Kleiber maintenance (`0.045 + 0.011·cells`), Pfeiffer/Schuster rate–yield chemistry (`Δ=1: 2.0 E/mol`, `Δ≥2: 1.5 E/mol`), whole-prey fatal ingestion, free `node 0` mutation, structural-only active hinges.  
**Resumable Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_s101_t2000k.emb` (`8.6 MB`)
- `snapshots/bench2m_s202_t2000k.emb` (`8.6 MB`)

---

## 1. Executive Summary: Does Evolution Plateau by 2,000,000 Steps?

**Honest answer: Directional optimization plateaus around `t ≈ 800k–1,000k`, transitioning into sustained Red Queen cycling and episodic morphological radiations — neither static stasis nor unbounded directional escalation.**

| Metric (at `t = 2,000,000`) | Seed 101 | Seed 202 | Notes |
|---|---:|---:|---|
| Wall time / Throughput | `1470.2 s` (`1360 st/s`) | `1542.9 s` (`1296 st/s`) | Exact energy conservation `rel\|dE\| ≈ 1.0–1.3 × 10⁻⁹` |
| Generations / Total Deaths / Pred Kills | `2,241` / `1.29M` / `878k` | `2,283` / `1.32M` / `944k` | `68–71%` of all mortality is active predation! |
| Adjacent `200k` Time-Shift (`dir / coex / rev`) | `6 / 2 / 2` of `10` | `3 / 0 / 1` of `10` | Active reversals up to `t = 1800k` |
| Long Span `2000k vs 0k` (`s50` / `s_ij`) | `+0.569` / `+0.720` | `+0.573` / `+0.813` | Large net adaptation over primordial founders |
| Late Span `2000k vs 1200k` (`s50`) | **`-0.111`** (`s_ji = +0.668`) | **`-0.062`** | Late block is non-transitive / neutral (Red Queen!) |
| Dominant Guilds (`t = 2M`) | `2G1M(1H): 80%`, `1G1M1J(1H): 14%` | `2G1M(1H): 71%`, `1G1M1J(1H): 19%`, `2G1M2E(1H): 3%` | Locked in `1H` (`c ≈ 3.0–3.4`) across both seeds |
| Chemical Cascade (`C0 / C1 / C2 / C3+ / C6`) | `42 / 37 / 14 / 0 / 7%` | `47 / 35 / 7 / 1 / 11%` | Stable **4-tier** web (`C0→C1→C2` + `C6` carrion) |
| Peak `EYE` / Final `EYE` | `2%` / `0%` | **`25%`** (`1600k`) / `3%` | `1G1M2E1J(1H)` held `11–18%` for `600k` steps! |
| Functional `REC` Knockout (`s_rec`) | **`+0.201`** | **`+0.354`** | Recurrent CTRNN dynamics strongly causal |
| Functional `EYE` Knockout (`s_eye_ko`) | n/a (`n = 0`) | **`+0.116`** (`n = 4`) | Evolved stereo vision is causally useful! |

---

## 2. Full 0k → 2,000k Trajectories

### Seed 101 (`bench_2m_logs/s101.log`)
| Step | N | Gen | Cells | MUS | AH1 | AH2 | EYE | JAW | ARM | BRN | `C0/C1/C2/C3+/C6` (%) | `Pr (Ob / NoG)` | Top 3 Body Plans |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| `0k` | 192 | 0 | 1.0 | 0% | 0% | 0% | 0% | 0% | 0% | 0% | `100 / 0 / 0 / 0 / 0` | `0% (0/0)` | `1G(0H):100%` |
| `200k` | 660 | 153 | 2.1 | 88% | 15% | 2% | 2% | 0% | 0% | 0% | `65 / 26 / 9 / 0 / 0` | `0% (0/0)` | `1G1M(0H):72%`, `1G2M(1H):14%`, `1G(0H):10%` |
| `400k` | 420 | 370 | 3.0 | 100% | 95% | 3% | 0% | 19% | 0% | 0% | `69 / 18 / 11 / 0 / 3` | `16% (10/0)` | `2G1M(1H):52%`, `1G2M(1H):26%`, `1G1M1J(1H):14%` |
| `600k` | 617 | 602 | 3.0 | 99% | 95% | 0% | 0% | 19% | 0% | 1% | `40 / 49 / 8 / 0 / 2` | `15% (3/0)` | `2G1M(1H):77%`, `1G1M1J(1H):18%` |
| `800k` | 438 | 813 | 3.0 | 99% | 96% | 1% | 0% | 23% | 0% | 0% | `46 / 35 / 5 / 1 / 13` | `18% (1/0)` | `2G1M(1H):66%`, `1G1M1J(1H):21%`, `1G2M(1H):8%` |
| `1000k` | 495 | 1072 | 3.0 | 100% | 96% | 0% | 1% | 26% | 1% | 0% | `48 / 37 / 0 / 0 / 15` | `20% (2/0)` | `2G1M(1H):70%`, `1G1M1J(1H):24%` |
| `1200k` | 480 | 1329 | 3.0 | 99% | 95% | 1% | 0% | 22% | 1% | 1% | `53 / 36 / 1 / 0 / 11` | `16% (1/0)` | `2G1M(1H):74%`, `1G1M1J(1H):20%` |
| `1400k` | 392 | 1570 | 3.0 | 100% | 97% | 1% | 0% | **38%** | 1% | 1% | `48 / 28 / 0 / 0 / 23` | **`31% (12/0)`** | `2G1M(1H):59%`, `1G1M1J(1H):36%` |
| `1600k` | 470 | 1796 | 3.0 | 99% | 94% | 0% | 1% | 24% | 1% | 0% | `54 / 23 / 9 / 0 / 14` | `17% (1/0)` | `2G1M(1H):69%`, `1G1M1J(1H):23%` |
| `1800k` | 507 | 2022 | 3.0 | 98% | 95% | 0% | 1% | 23% | 0% | 1% | `43 / 25 / 19 / 0 / 13` | `18% (0/0)` | `2G1M(1H):71%`, `1G1M1J(1H):21%` |
| `2000k` | 649 | 2241 | 3.0 | 97% | 94% | 1% | 0% | 14% | 0% | 1% | `42 / 37 / 14 / 0 / 7` | `13% (1/0)` | `2G1M(1H):80%`, `1G1M1J(1H):14%` |

### Seed 202 (`bench_2m_logs/s202.log`)
| Step | N | Gen | Cells | MUS | AH1 | AH2 | EYE | JAW | ARM | BRN | `C0/C1/C2/C3+/C6` (%) | `Pr (Ob / NoG)` | Top 3 Body Plans |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| `0k` | 192 | 0 | 1.0 | 0% | 0% | 0% | 0% | 0% | 0% | 0% | `100 / 0 / 0 / 0 / 0` | `0% (0/0)` | `1G(0H):100%` |
| `200k` | 748 | 170 | 1.8 | 39% | 37% | 1% | 2% | 10% | 2% | 0% | `54 / 18 / 20 / 0 / 9` | `8% (3/0)` | `1G(0H):57%`, `1G2M(1H):16%`, `2G1M(1H):11%` |
| `400k` | 495 | 344 | 3.0 | 100% | 96% | 2% | 1% | 10% | 0% | 0% | `58 / 32 / 0 / 0 / 10` | `8% (0/0)` | `1G2M(1H):86%`, `1G1M1J(1H):9%`, `1G3M(2H):2%` |
| `600k` | 619 | 539 | 3.0 | 99% | 95% | 1% | 0% | 23% | 1% | 0% | `42 / 28 / 17 / 1 / 12` | `17% (3/0)` | `2G1M(1H):73%`, `1G1M1J(1H):20%` |
| `800k` | 692 | 792 | 3.0 | 99% | 95% | 1% | 0% | 21% | 0% | 1% | `36 / 33 / 20 / 1 / 11` | `17% (3/0)` | `2G1M(1H):75%`, `1G1M1J(1H):18%` |
| `1000k` | 437 | 1041 | 3.2 | 99% | 97% | 0% | **11%** | 15% | 0% | 1% | `53 / 32 / 7 / 0 / 8` | `12% (1/0)` | `2G1M(1H):81%`, **`1G1M2E1J(1H):11%`** |
| `1200k` | 502 | 1289 | 3.3 | 99% | 95% | 2% | **14%** | 15% | 0% | 1% | `47 / 31 / 13 / 1 / 8` | `12% (0/0)` | `2G1M(1H):80%`, **`1G1M2E1J(1H):14%`** |
| `1400k` | 422 | 1552 | 3.4 | 98% | 92% | 2% | **19%** | 19% | 0% | 0% | `41 / 34 / 14 / 0 / 11` | `15% (0/0)` | `2G1M(1H):73%`, **`1G1M2E1J(1H):18%`** |
| `1600k` | 507 | 1813 | 3.4 | 98% | 94% | 1% | **25%** | 19% | 0% | 0% | `43 / 44 / 3 / 0 / 10` | `14% (4/0)` | `2G1M(1H):69%`, **`1G1M2E1J(1H):18%`**, **`2G1M1E(1H):7%`** |
| `1800k` | 792 | 2047 | 3.0 | 98% | 94% | 1% | 1% | 12% | 0% | 1% | `49 / 29 / 15 / 0 / 6` | `10% (0/0)` | `2G1M(1H):82%`, `1G1M1J(1H):11%` |
| `2000k` | 555 | 2283 | 3.1 | 97% | 94% | 1% | 3% | 19% | 1% | 0% | `47 / 35 / 7 / 1 / 11` | `17% (1/0)` | `2G1M(1H):71%`, `1G1M1J(1H):19%`, **`2G1M2E(1H):3%`** |

---

## 3. Time-Shift Competition Dynamics (`T = 3,500`, 3 reps per pair)

### Seed 101
- **0k → 1000k (Directional + Coexistence):** `200k vs 0k (+0.309)`, `400k vs 200k (+0.127)`, `600k vs 400k (+0.338, COEX)`, `800k vs 600k (+0.179, COEX)`, `1000k vs 800k (+0.195)`. Net `1000k vs 0k = +0.640` (`s_ij = +1.069`).
- **1000k → 2000k (Red Queen Cycling):** `1200k vs 1000k` NEUTRAL (`-0.021`), **`1400k vs 1200k` REVERSAL (`-0.334`, `s_ji = +0.536`)**, `1600k vs 1400k` DIRECTIONAL+ (`+0.381`), **`1800k vs 1600k` REVERSAL (`-0.168`)**, `2000k vs 1800k` NEUTRAL (`-0.092`).
- **Late Spans:** `2000k vs 800k` (`s50 = -0.108`, mutual rare-invasion `s_ij = +0.238, s_ji = +0.462`), `2000k vs 1200k` (`s50 = -0.111, s_ji = +0.668`), `2000k vs 1600k` (`s50 = -0.009`).

### Seed 202
- **0k → 800k (Directional Climb):** `200k vs 0k (+0.293)`, `600k vs 400k (+0.637)`, `800k vs 600k (+0.172)`. Net `1000k vs 0k = +0.583`.
- **800k → 2000k (Sensory Radiation + Reversal):** Mostly neutral adjacent shifts while `1G1M2E1J(1H)` held `11–18%` for `600k` steps, then a sharp **`1600k vs 1400k` REVERSAL (`-0.430`)** right before the eyed predator clade collapsed at `1800k` (`EYE: 25% → 1%`), followed by `2000k vs 1600k` recovering (`+0.185`).

---

## 4. Key Scientific Takeaways & Barrier Diagnostics

1. **Macroevolutionary contingency across seeds (why `s101`/`s202` stayed `1H` while the live seed radiated to `2H`/`3H` armored vipers):**
   - Both `s101` and `s202` converged tightly into the 3-cell `1H` equilibrium (`2G1M(1H)` + `1G1M1J(1H)`), whereas the live viewer seed (exact same engine!) hit a lucky same-enzyme `3G1M(2H)` snake transition early, which unlocked a completely different evolutionary trajectory (`2H` snakes → `3H` `3G2M` → `3H` `2G1M2J` vipers → `2G1M2J1A` armored monsters).
   - **Why `1H → 2H` is a stochastic barrier:** Adding a 4th cell to `2G1M(1H)` raises `min_rep` by `+25%` (`84.5 → 105.5 E`) and, if it is a `GUT` with a different enzyme, immediately incurs a `~24%` `x^1.4` guild-split penalty. Only a mutant that *both* avoids guild-splitting (same enzyme or `JAW`/`ARMOR`) *and* attaches directly to `M` or its child unlocks `2H`.
2. **Evolved stereo vision works — and collapses under violent turnover:**
   - In `s202`, stereo-eyed `1G1M2E1J(1H)` predators persisted for `600,000` steps (`~770` generations), reaching `25%` total `EYE` at `t = 1600k`, and at `t = 2000k` the `EYE` knockout confirmed **`s_eye_ko = +0.116`** (real causal visual utility).
   - Yet eyes still died back (`25% → 1%`) during predator–prey turnover — matching the exact collapse observed live! (Note: the hand-grafted `EYE pre-wired` assay at `t = 2M` scored `-0.496` / `-1.261` because blindly overwriting `h[1]` disrupted the residents' evolved recurrent CPG oscillator, which itself carries **`s_rec = +0.201 / +0.354`**!)
3. **Why `CELL_BRAIN` (`BRN = 0–1%`) and gutless predators (`NoG = 0%`) never took over:**
   - **`BRN` upfront cost:** `s_brn_cost = -0.178` (`s101`) and `-0.524` (`s202`). Even with zeroed `w_out`, paying `+6.0` build energy, `+10.5` extra yolk, and `+1` cell of drag before a second mutation wires `w_out` is too steep a valley.
   - **Obligate predation (`Ob` up to `12%`, `NoG = 0%`):** `1G1M1J(1H)` relies on its single `GUT` both as the 3rd structural cell forming a `1H` hinge *and* as a `C6` carrion / backup energy buffer during Volterra prey busts.
4. **The `1M → 3H` single-muscle hub exploit (identified from live observation):**
   - In `org_grow_next_cell`, every structural `(gp, parent, child)` triple touching `MUSCLE` gets full `k_scull = 1.25` thrust with no per-muscle power cap, allowing a single `1M` hub with 3+ branches (`2G1M2J1A`) to generate `3–4×` thrust from `1M`. Capping mechanical thrust **per `MUSCLE` cell** is the cleanest next physics upgrade to force genuine multi-muscle (`2M`, `3M`) undulation.

---

## 5. How to Resume or Inspect the Saved 2M Snapshots

- **Load directly into the live viewer** (restart `./run_c_viewer.sh` to pick up the new `/api/save` & `/api/load` buttons, then select either snapshot in the dropdown — or launch directly):
  ```bash
  ./embodied_server 8765 snapshots/bench2m_s202_t2000k.emb
  ```
- **Resume either run headlessly from `t = 2,000,000` to `t = 4,000,000`:**
  ```bash
  ./bench_1m 202 2000000 2 1.40 snapshots/bench4m_s202_t4000k.emb snapshots/bench2m_s202_t2000k.emb
  ```

---

## 6. Engine v4 Comparison (2,000,000 Steps, Same Seeds `101` & `202`)

**v4 changes tested:** Per-muscle power conservation (`mus_scale = min(1, n_mus / n_act_hng)` on torque & thrust, closing the `1M → 3H` hub exploit while boosting true `2M 2H` to `225–369 px`), plus streamlined flush form drag & lower mass for `CELL_EYE` (`0.35×` drag, `0.22` mass) and `CELL_BRAIN` (`0.25×` drag, `0.25` mass).  
**Resumable Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_v4_s101_t2000k.emb` (`8.6 MB`)
- `snapshots/bench2m_v4_s202_t2000k.emb` (`8.6 MB`)

### Side-by-Side: v3 vs. v4 (`0k → 2,000k`)

| Metric | `s101` v3 | **`s101` v4** | `s202` v3 | **`s202` v4** |
|---|---:|---:|---:|---:|
| Mean / Peak `AH2` (`2H+` swimmers) | `0–3%` | **`48–80%`** (all 2M!) | `0–2%` | `0–1%` (stayed `1H`) |
| Dominant Grazer (`t = 2M`) | `2G1M(1H): 80%` | **`2G2M(2H): 47%`** + `2G1M(1H): 28%` | `2G1M(1H): 71%` | `2G1M(1H): 72%` |
| Predators & Armor Waves | `1G1M1J(1H)`, `ARM ≤ 1%` | **`1G1M2J1A(2H): 17%`**, **`1G1M3J(2H): 24%`**, **`ARM = 20%`** | `1G1M2E1J(1H): 18%`, `ARM ≤ 2%` | **`1G1M1A(1H)` armored prey `18%`**, `1G1M1J(1H): 21%` |
| Peak `EYE` / Peak `BRN` | `2%` / `1%` | **`15%`** / **`5%`** (`1400k`) | `25%` / `1%` | `11%` (`2G1M1E`) / `1%` |
| Deep Chemistry `C3+` Peak | `1%` | **`21%`** (`600k`, 5-tier web!) | `1%` | `0%` (4-tier `C0/1/2/6`) |
| `REC` Knockout (`t = 2M`) | `+0.201` | `-0.087` (myogenic `2G2M`!) | `+0.354` | **`+0.429`** (`s_self = +0.033`) |
| Exact Energy Ledger `rel\|dE\|` | `1.33 × 10⁻⁹` | **`3.13 × 10⁻¹⁰`** | `1.02 × 10⁻⁹` | **`4.27 × 10⁻¹⁰`** |

### Key Insights from v4
1. **True `2M 2H` (`2G2M(2H)`) broke out immediately on `s101` (`52%` by `200k`, peaking at `80%` `AH2` at `1200k`)** and persisted for all 2,000,000 steps — unlocking `ARM = 20%` (`1G1M2J1A`), triple-jawed `1G1M3J` (`24%`), deep `C3+ = 21%` chemistry, and a `15% EYE + 5% BRN` pulse at `1400k`!
2. **Armored prey (`1G1M1A(1H): 18%`) also evolved independently on `s202`** (`800k–1200k`), temporarily suppressing predators from `24% → 11%` before another predator/eye cycle took over.
3. **Why `s202` still stayed `1H` (and why `s101`'s `2G2M` had `s_rec = -0.087`):** Confirmed the exact `1H → 2H` steering-cable discontinuity — `1H` steered on `out[1]` (`k_steer = 0.28`), while `2H` dropped `k_steer = 0.00` and switched steering to `out[2]`. `s101` crossed to `2G2M` early (`< 200k`) before `1H` perfected `out[1]` steering; `s202` perfected `1H` steering first and was then locked out of `2H`.
4. **v4.1 steering-continuity fix applied immediately after this benchmark:** `2H`/`3H` now preserve `1H`'s evolved steering channel (`out[(first_hm+1)%4]`) and smooth `k_steer = 0.28 · myo_w / n_act_hng` during myogenic mode, fading cleanly to `0` as multi-phase neural CPG swimming (`myo_w → 0`) takes over.

---

## 7. Engine v4.1 Reflex-vs-CPG Telemetry Benchmark (2,000,000 Steps, Seeds `101` & `202`)

**v4.1 changes tested:** `1H → 2H → 3H` steering-channel continuity (`steer_sig = out[(first_hm+1)%4]`, `k_steer = 0.28·myo_w / n_act_hng`), duplicated-muscle anti-C-curl guard (`!has_multi_phase => myo_w = 1`), and strictly monotonic `du` ramp (`myo_w = 1 - 10·du`, `stroke = myo_w·1.20·|u| + clamp(16·du, 0, 1.65)`), plus 40-step cycle-averaged reflex-vs-CPG telemetry (`mp%`, `myo`, `CPG%`, `du`).  
**Resumable Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_v41_s101_t2000k.emb` (`8.6 MB`)
- `snapshots/bench2m_v41_s202_t2000k.emb` (`8.6 MB`)

### Verdict on Reflex Mode: Do They Ever Move Off `myo_w = 1`?
**No — `CPG = 0%` and `myo = 0.99–1.00` (`du = 0.000–0.012`) across every snapshot of both 2M-step runs.**

| Metric | `s101` v4.1 | `s202` v4.1 |
|---|---:|---:|
| `AH2` (`2H+` swimmers) | `16–61%` (`61%` at `t = 2M`) | `0–8%` (`8%` at `t = 2M`) |
| Multi-phase `2H+` (`mp%`) | `52%` at `400k` → **`0–1%`** (`600k–2M`) | `0%` (`50%` transient at `1200k`) |
| Mean `myo_w` / `CPG%` (`myo < 0.75`) | **`0.99–1.00` / `0%`** | **`1.00` / `0%`** |
| Mean `2H+` motor slew `du` | `0.000–0.003` | `0.000–0.012` |
| Peak / Final `BRN` (`CELL_BRAIN`) | **`12%`** at `t = 2M` (`s_brn_ko = +0.025`) | **`24%`** (`1G1M1J2B` held `13–23%` for `1M` steps! `s_brn_cost = -0.023`) |
| Peak `EYE` | **`28%`** (`2G1M1E1J(2H): 20%` at `1600k`) | **`12%`** (`1G1M2E1J: 11%` at `400k`) |
| `REC` Knockout (`t = 2M`) | **`+0.301`** (recovered from v4's `-0.087`!) | **`+0.135`** (`s_self = -0.024`) |
| Total Kills / Ledger `rel\|dE\|` | `997,280` / `9.37 × 10⁻¹⁰` | `1,015,771` / `4.02 × 10⁻¹⁰` |

### Key Conclusions
1. **Reflex mode is a global evolutionary attractor:** Even with a strictly positive gradient in `du` (`+4.0·du`) and `52%` multi-phase `2G2M` at `400k`, evolution kept `myo_w = 1.00` (`CPG = 0%`) across all `4,000,000` steps — riding the free metachronal wave while using its recurrent CTRNN (`s_rec = +0.301 / +0.135`) for steering, memory, and sensory modulation instead of motor oscillation.
2. **v4.1 fixed steering & unlocked persistent `CELL_BRAIN` lineages:** `s101` reached `61% AH2` *with* positive `s_rec = +0.301` (plus `28% EYE` at `1600k` and `12% BRN` at `2M`), and `s202` sustained **double-brained `1G1M1J2B` predators (`13–23%`) for 1,000,000 straight steps** (`s_brn_cost = -0.023`, neutral entry barrier achieved!).
3. **Next physics frontier (`TODO.md` v5):** To see genuine neural CPG swimming evolve, we need to remove the free `myo_w` global clock altogether (e.g., local proprioceptive stretch-reflex muscles or separate `CELL_CILIA` vs. pure-RFT `CELL_MUSCLE`).

---

## 8. Engine v4.2 Persistent Coral-Reef Niche Construction (2,000,000 Steps, Seeds `101` & `202`)

**v4.2 changes tested:** Persistent secreted biofilm/coral matrix (`sw_niche_struct = true`, `MATRIX_POT = 1`, `MATRIX_MAX = 24`) with nutrient trapping (`mat / (mat + 4)`), calcified `CELL_ARMOR` skeletons + predation battleground deposition, physical coral cover (`1 / (1 + 0.12·mat)` up to `3.88×`), crevice drag & dense wall bounce (`mat ≥ 10`), pure-breaking coral-chipping jaws (`0 E`), `sens[9]` reef sense + `CELL_EYE` wall detection/occlusion, plus anti-bumper/anti-catapult & mass-scaled `e_max` fixes.  
**Resumable v2 Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_reef_s101_t2000k.emb` (`8.7 MB`)
- `snapshots/bench2m_reef_s202_t2000k.emb` (`8.7 MB`)

### Side-by-Side: v4.1 (No Reefs) vs. v4.2 (Coral Reefs, Same Seeds `101` & `202`)

| Metric (over `0k → 2,000k`) | `s101` v4.1 | **`s101` v4.2 (Reefs)** | `s202` v4.1 | **`s202` v4.2 (Reefs)** |
|---|---:|---:|---:|---:|
| Reef Coverage `Mat%` / Dense `Rf%` | `0%` / `0%` | **`19–37%` / `3–17%`** | `0%` / `0%` | **`17–38%` / `2–10%`** |
| Organisms Sheltering in Reefs (`in%`) | `0%` | **`20–37%`** | `0%` | **`18–38%`** |
| Worst Crash Trough (`minN_trough`) | `~159` | **`335`** (`>2×` higher!) | `~159` | **`254`** |
| Peak / Final `EYE` (Stereo Vision) | `28%` / `1%` | `28%` / `1%` | `12%` / `0%` | **`99%` / `84%`** (**held `84–99%` for `1.2M` steps!!**) |
| Peak / Final `BRN` (`CELL_BRAIN`) | `12%` / `12%` | `9%` / `1%` | `24%` / `0%` | **`16%` / `16%`** (`2G1M2B` rising `600k→2M`!) |
| Peak `ARM` (Coral Builders) | `1%` | **`43%`** (`1G1M1A`) | `1%` | `1%` |
| Mean Adult Cells (`t = 2M`) | `3.8` | `3.0` | `3.1` | **`5.0`** (`2G1M2E` + `1G1M2E1J` + `2G1M2B`!) |
| Late Span `2000k vs 800k` / `vs 1200k` | `-0.334` / `-0.162` | `+0.416` / `-0.284` | `+0.063` / `-0.026` | **`+0.886` / `+0.182`** (sustained late gain!) |
| Adjacent `200k` Shifts (`dir/coex/rev`) | `3 / 1 / 3` | **`5 / 1 / 1`** (`+0.127` at `2M`!) | `3 / 1 / 2` | `1 / 2 / 4` |
| Knockouts at `t = 2M` (`REC` / `EYE` / `BRN`) | `+0.30` / `-0.04` / `+0.03` | **`+0.282`** / n/a / n/a | `+0.14` / n/a / `+0.06` | **`+0.094` / `+0.091` (`n=53`) / `+0.080` (`n=10`)** |
| Total Kills / Ledger `rel\|dE\|` | `997k` / `9.4e-10` | `1.10M` / `2.73e-09` | `1.02M` / `4.0e-10` | `934k` / `1.08e-09` |

### Key Conclusions
1. **Coral refugia solved the predator-crash novelty wipeout:** Both seeds maintained `17–38%` persistent matrix coverage (`20–38%` of organisms inside reefs) for all `2,000,000` steps, roughly **doubling the population crash floor** (`minN_trough = 254–335` vs. `159`).
2. **First-ever permanent fixation of stereo vision + co-evolving brain cells (`s202`):** With reef cover preventing predator wipeouts and coral walls creating genuine spatial navigation problems, **`EYE` fixed at `84–99%` for `1,200,000` straight steps** (`2G1M2E: 51%` + `1G1M2E1J: 27%`) while double-brained **`2G1M2B`** grazers steadily climbed to `15%`. At `t = 2,000,000`, **all three causal knockouts were simultaneously positive** (`s_rec = +0.094`, `s_eye_ko = +0.091`, `s_brn_ko = +0.080`), and late time-shifts stayed strongly positive (`2000k vs 800k = +0.886`, `2000k vs 1200k = +0.182`).
3. **Honest trade-off observed (`AH2 = 1%`):** Because crevice physics favored compact `n_struct ≤ 3` bodies (`2G1M2E`, `1G1M2E1J`, `2G1M2B` — 5 total cells, 3 structural!) over bulky `n_struct ≥ 4` unarmored cruisers (`2G2M`), both reef runs stayed `1H` (`95–96%`). Increasing the crevice threshold from `n_struct ≥ 4` to `n_struct ≥ 5` (or letting `2H` swimmers thrive in open-water corridors between slightly sparser reefs) is an easy future lever if we want open-ocean `2H` pelagic swimmers coexisting with compact `1H` reef-dwellers.

---

## 9. Engine v4.2b Compact Coral Atolls — Bi-Biome Tuning (2,000,000 Steps, Seeds `101` & `202`)

**v4.2b changes tested:** Thin biofilm crumbs (`mat ≤ 3`) erode `6×` faster (`p = 40/1024`) while thick coral (`mat ≥ 4`) stays durable; casual unarmored deposition toned down (`shell_frac = 0.06`, `sec > 0.35`, `cap = 6`); bi-biome drag (`mat < 6` mild uniform `+0.03·mat`, crevice barrier only at `mat ≥ 6`).  
**Resumable v2 Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_atoll_s101_t2000k.emb` (`8.7 MB`)
- `snapshots/bench2m_atoll_s202_t2000k.emb` (`8.7 MB`)

### Results Summary
| Metric (`0k → 2,000k`) | `s101` v4.2b (Atolls) | **`s202` v4.2b (Atolls)** |
|---|---:|---:|
| `AH2` (`2H+` Pelagic Swimmers) | **`52–94%`** (`87%` at `2M`!) | **`24–58%`** (`48%` at `2M`, **exact 48/48 split with `1H`!**) |
| Reef Coverage `Mat%` / Dense `Rf%` | `0–9%` / `0–1%` (too sparse!) | `4–15%` / `0–1%` |
| `BRN` (`CELL_BRAIN`) / `H` | `0–5%` / `2.0` | **`41–73%`** (**held `41–73%` for `1.6M` steps! `H = 3.0–3.5`**) |
| Peak `EYE` / Deep `C3+` | `10%` / **`25%`** (`1200k`) | `17%` (`1G1M2E1J` at `1600k`) / `2%` |
| Worst Crash Trough (`minN_trough`) | `71` (predator takeover at `1600k`: `JAW = 100%`, `N = 91`) | **`206`** (stable all 2M steps!) |
| Knockouts at `t = 2M` (`SELF` / `REC` / `BRN`) | `-0.006` / `-0.167` / n/a | `-0.033` / `-0.335` / **`+0.132` (`n = 35`!!)** |
| Dominant Guilds (`t = 2M`) | `2G1M1J(2H): 58%`, `2G1M2J(2H): 26%` | **`2G1M2B(1H): 44%`**, **`1G1M2J(2H): 25%`**, **`2G2M(2H): 21%`** |

### Key Conclusions
1. **`2H` pelagic swimmers came roaring back on BOTH seeds (`87%` on `s101`, `48%` on `s202`),** and on `s202` achieved **1.4M-step bi-biome coexistence** between **`2G2M(2H)` + `1G1M2J(2H)`** open-ocean swimmers and double-brained **`2G1M2B(1H)` (`44%`)** specialists!
2. **Strongest causal `CELL_BRAIN` result yet (`s_brn_ko = +0.132`, `n = 35` vs. `s_self = -0.033`)** on `s202`, with `BRN = 41–73%` sustained for `1,600,000` straight steps!
3. **Clear calibration bracket for reef density:** Sprawling v4.2 reefs (`Mat = 20–38%, Rf = 4–17%`) suppressed `2H` (`1%`) while eliminating crashes (`minN = 254–335`) and fixing `EYE = 84–99%`; sparse v4.2b atolls (`Mat = 4–15%, Rf = 0–1%`) brought back `2H` (`48–87%`) and `BRN` (`48–73%`), but thinned `Rf` enough that `s101` experienced a late `JAW = 100%` cannibalistic crash (`N = 91`). The sweet spot sits right in between (`Rf ≈ 3–6%`, `Mat ≈ 12–18%`).

---

## 10. Engine v4.2b + Radial / Hox Segment Duplication (`sw_radial_seg = ON`, 2M Steps, Seeds `101` & `202`)

**Change tested:** Enabled `sw_radial_seg = true` (radial `3×`/`4×` rings + Hox-style straight spine segment duplication) on the exact same v4.2b compact coral-atoll physics.  
**Resumable v2 Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_rad_s101_t2000k.emb` (`8.7 MB`)
- `snapshots/bench2m_rad_s202_t2000k.emb` (`8.7 MB`)

### Results Summary
| Metric (`0k → 2,000k`) | `s101` (`rad = ON`) | **`s202` (`rad = ON`)** |
|---|---:|---:|
| `RAD%` (3×/4× radial rings) | `0–1%` (bilateral wins) | `0%` (bilateral wins) |
| `AH2` at `t = 200k` (breakout speed!) | **`25%`** (vs `0%` with `rad=OFF`!) | **`51%`** (`3G1M: 26%`, `1G3M: 19%`!) |
| `AH2` sustained (`200k → 2,000k`) | **`25–52%`** (`52%` at `2M`!) | **`23–58%`** (`25%` at `2M`) |
| Worst Crash Trough (`minN_trough`) | **`205`** (vs `71` with `rad=OFF`!) | **`264`** (zero crashes all 2M!) |
| Late Radiations (`1800k → 2000k`) | `2G1M(1H): 42%`, `3G1M(2H): 24%`, `1G1M2J(2H): 18%`, `ARM: 9%` | **`1G1M2E1A(1H): 38%`** (`EYE=40%, ARM=41%`), **`5G1M(2H): 20%`** (`1800k`), **`Rf=13%`, `N=1245`, `C3+=12%`!** |
| Knockouts at `t = 2M` (`REC` / `EYE`) | **`+0.574`** / **`+0.162`** (`n=2`) | `+0.085` / `+0.017` (`n=22`) |
| Exact Energy Ledger `rel\|dE\|` | `3.14 × 10⁻¹¹` | `4.35 × 10⁻¹⁰` |

### Key Conclusions
1. **Hox segment duplication (`Seg`) is a massive accelerator (`2/2` seeds):** Cut `2H` emergence time from `600k–1M` down to **`< 200k`** on both seeds, enabled `5G1M(2H)` multi-segment mega-grazers & `1G3M(2H)` spines, eliminated `s101`'s late predator collapse (`minN_trough: 71 → 205`), and drove **`s_rec = +0.574`** (highest causal recurrence measured in the project!).
2. **Bi-biome coexistence achieved at `t = 2M` on `s202`:** Stereo-eyed armored coral-builders (**`1G1M2E1A(1H): 38%`**, `Rf = 13%`, `Mat = 22%`, `N = 1,245`, `C3+ = 12%`) thrived right alongside fast `2H` pelagic swimmers (`3G1M(2H): 22%`) and `2G1M(1H): 31%`.
3. **Radial rings (`RAD = 0–1%`)** did not outcompete streamlined bilateral swimmers under directional fluid drag.

---

## 11. Engine v4.3 Decoupled Structural Mutation + Ohno Duplication (`rad = ON` Default, 2M Steps, Seeds `101` & `202`)

**Changes tested:** Made Hox segment duplication (`sw_radial_seg = true`) default, decoupled ~1.8× faster structural mutations (`add 1.50μ`, `dup 0.65μ`, `del 1.05μ`, `flip 0.95μ`) while holding neural `p_syn` at the Eigen optimum (~1/birth), and added Ohno duplication–divergence (50% of new `CELL_GUT` cells copy an existing parent enzyme).  
**Resumable v2 Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_v43_s101_t2000k.emb`
- `snapshots/bench2m_v43_s202_t2000k.emb`

### Results Summary
| Metric (`0k → 2,000k`) | `s101` (v4.3) | `s202` (v4.3) |
|---|---:|---:|
| Peak / Final `EYE%` | **`49%`** (`2G1M1E: 30%`, `1G1M2E1J: 15%`) | **`42%`** (`1600k`: `1G1M2E1J: 26%`, `2G1M1E: 13%`) → `1%` |
| Peak / Final `BRN%` (`H`) | `11%` (`1200k`) → `1%` (`H = 2.0`) | **`23%`** (`400k`: `2G1M2B: 10%`, `1G1M1J1B: 9%`; `11%` at `1800k`) → `3%` |
| Peak / Final `AH2%` (`2H+`) | `21%` (`1200k`: `3G1M1J(3H): 10%`) → `2%` | `11%` (`2000k`: `1G2M1J(2H): 9%`) |
| Reef `Mat%` / Dense `Rf%` | `4–30%` / `0–2%` | `5–11%` / `0–1%` |
| Reflex vs. CPG (`myo_w` / `CPG%`) | `1.00` / **`0%`** (all 10 snaps) | `0.98–1.00` / **`0%`** (all 10 snaps) |
| Worst Crash Trough (`minN_trough`) | **`225`** (zero crashes!) | **`254`** (zero crashes!) |
| Time-Shift Adjacent (`dir / coex / rev`) | `2 / 0 / 2` | `2 / 2 / 0` |
| Knockouts at `t = 2M` (`REC` / `EYE`) | `+0.066` / `+0.053` (`n = 31`) | **`+0.317`** / `+0.029` (`n = 1`) |
| Exact Energy Ledger `rel\|dE\|` | `9.89 × 10⁻¹⁰` | `2.38 × 10⁻¹⁰` |

### Key Conclusions (Motivating the v5 `2×2×2` Factorial)
1. **Zero ecological crashes on 2/2 seeds (`minN = 225, 254`),** and rapid repeated radiations of stereo `EYE` (`42–49%`), `BRN` (`11–23%`), and `2H/3H` predators (`11–21%`).
2. **Three remaining structural ceilings revealed cleanly:**
   - **Clonal interference:** `EYE`, `BRN`, and `2H` repeatedly evolved in *separate* clonal waves and turned over before ever combining into a single lineage (motivating **Module A: Kin-Matched Recombination**).
   - **Zero CPG graduation (`CPG = 0%`, `myo_w = 0.98–1.00`):** The free global myogenic reflex leaves zero selection pressure to recruit `CELL_BRAIN` for neural swimming rhythms (motivating **Module B: Capped/Costly Local Proprioceptive Stretch-Reflex**).
   - **Too-sparse reefs (`Rf = 0–2%`):** `erode_p = 40` kept dense reefs near zero, limiting spatial niche segregation (motivating **Module C: 3 Smooth Ocean Biomes + Mid-Density Reef Sweet-Spot**).

---

## 12. Engine v5.2 Size-Neutral Recombination + 3 Biomes + Pure-RFT Evolvable `CELL_FIN` (2M Steps, Seeds `101` & `202`)

**Changes tested (now default `sw_v5_flags = 5`, `R1 S0 B1`):**
- Fixed v5.0's additive recombination bloat (`c = 12.2 → EXTINCT` on `f=5 s202`) with **size-neutral homologous subtree swap** (`80%` equal-size swap / `10%` bounded grow / `10%` bounded prune, rate `0.18`).
- Softened `CELL_EYE`/`CELL_BRAIN` passive hinges (`k = 10`) & CFL-damped springs (closing the `2G1M2B` tail-splint keel & `1G2B(0H)` Euler-resonance exploits).
- Replaced artificial fin lift with **100% purely dissipative local-chord RFT hydrofoil drag** + CFL-capped viscoelastic fin-hinge damping and freely evolvable `(span 1..8, stiffness 1..8)`.

**Resumable v3 Snapshots Saved at `t = 2,000,000`:**
- `snapshots/bench2m_v52_s101_t2000k.emb`
- `snapshots/bench2m_v52_s202_t2000k.emb`

### Results Summary
| Metric (`0k → 2,000k`) | `s101` (v5.2 `R+B`) | `s202` (v5.2 `R+B`) | Compare v5.0 `f=5` (`R+B` bloat) |
|---|---:|---:|---:|
| Worst Crash Trough (`minN_trough`) | **`195`** (zero crashes!) | **`281`** (highest v5 floor!) | `202` / **`0` (EXTINCT at `1200k`!)** |
| Mean Body Size (`c`, cells) | **`4.1–4.7`** (lean, zero bloat) | **`3.1–4.0`** (lean, zero bloat) | `4.8` / `12.2` (fatal bloat) |
| `AH2` (`2H+` Pelagic Swimmers) | **`87–91%`** (`400k → 2M`!) | `1–38%` (`2G2M1A(3H): 16%`) | `7%` / `19%` |
| Peak / Final `ARM%` (Armor) | **`17%`** (`1200k`: `3G1M1A(2H)`) → `10%` | **`39%`** (`800k`) → **`24%`** (`2M`) | `1%` / `60%→0%` |
| Peak / Final `BRN%` (`H`) | **`25%`** (`1800k`: `3G1M1J1B(2H)`) → `2%` | **`11%`** (`1000k`) → **`8%`** (`2M`) | `43%` / `21%→0%` |
| Peak `EYE%` / Deep `C3+%` | `9%` / `1%` | **`16%`** (`2G1M2E: 13%`) / **`21%`** (`800k`) | `22% / 0%` |
| Reef `Mat%` / Dense `Rf%` | `8–41%` / `0–9%` (`5%` at `2M`) | `6–56%` / `0–44%` (`5%` at `2M`) | `0.3%` / `17%→0%` |
| `FIN%` (Pure-RFT Evolvable Fins) | `0–2%` | `0–1%` | n/a |
| Adjacent `200k` Shifts (`dir/coex/rev`) | **`4 / 0 / 3`** (strong late bursts!) | `1 / 1 / 2` (`2M/1800k`: `COEX`) | `7/0/2` / extinct |
| Late Spans (`2M vs 800k / 1200k / 1600k`) | `-0.237 / -0.229 / -0.528` (Red Queen) | **`+0.199 / +0.311 / +0.163`** (all `+`!) | `+0.62/+0.06` / extinct |
| Knockouts (`SELF / REC / BRN`) | `-0.165 / +0.015 / -0.097 (n=1)` | `-0.217 / -0.140 / +0.079 (n=6)` | `+0.16 / +0.36` |
| Exact Energy Ledger `rel\|dE\|` | `3.92 × 10⁻¹⁰` | `3.95 × 10⁻⁹` | `1.1 × 10⁻⁹` |

### Key Conclusions
1. **Size-neutral recombination completely eliminated the bloat extinction (`minN: 0 → 281` on `s202`, `195` on `s101`),** keeping body sizes crisp (`3.1–4.7` cells) while preserving rich multi-organ radiations (`3G1M1A(2H)`, `3G1M1J1B(2H)`, `2G2M1A(3H)`, `2G1M2E(1H)`).
2. **Genuine multi-regime ecology & sustained late adaptation:** `s101` locked into a high-speed `2H` pelagic Red-Queen arms race (`AH2 = 87–91%`, `4/10` directional shifts, armored `2H` grazers breaking out at `1.0M–1.2M` and brained `2H` predators surging to `25%` at `1.8M`), while `s202` cycled through a massive `N = 1,440` coral-reef + deep-chemistry boom (`C3+ = 21%`, `Rf = 44%`, `ARM = 39%`, `3H` armored builders), a predator-driven collapse at `1.2M`, and a full secondary reef/armor rebound (`ARM = 24%`, `BRN = 8%`) with **strictly positive late time-shift spans across all horizons (`2M vs 0k..1600k`)**.
3. **Honest pure-RFT `CELL_FIN` stayed rare (`0–2%`):** Without artificial lift, a fin only yields net propulsion when placed cleanly behind the rear swimming segment (`angle ≈ 0`); random attachment angles elsewhere add wetted drag/mass/upkeep, and Hox-duplicated `2H` spines (`195 px`) already outrun `1H+1F` (`185 px`). Fins remain a clean, exploit-free part of the body-plan repertoire that may see stronger selection under heavier currents (e.g., Super-Storm shocks) or lower fin upkeep/drag.

---

## 13. Engine v5.2 First 4,000,000-Step Continuation Benchmark (`t = 2M → 4M`, Seeds `101` & `202`)

**Protocol:** Resumed the saved v5.2 `t = 2,000,000` snapshots (`snapshots/bench2m_v52_s{101,202}_t2000k.emb`, `R1 S0 B1`) for an additional `2,000,000` steps (`t = 4,000,000`, `4,349–4,561` generations) to test whether open-ended adaptation continues or plateaus past `2M` steps in a stationary environment.  
**Resumable v3 Snapshots Saved at `t = 4,000,000`:**
- `snapshots/bench4m_v52_s101_t4000k.emb`
- `snapshots/bench4m_v52_s202_t4000k.emb`

### Results Summary (`t = 2,000k → 4,000k`)
| Metric (`2M → 4M`) | `s101` (v5.2 `2M → 4M`) | `s202` (v5.2 `2M → 4M`) |
|---|---:|---:|
| Final Generation `MaxG` / Births / Kills | `4,561` / `2.34M` / `1.65M` | `4,349` / `2.96M` / `1.77M` |
| Worst Crash Trough (`minN_trough`) | **`167`** (zero crashes over 4M!) | **`337`** (rock-solid over 4M!) |
| Body Plan Basin (`AH2%` vs `AH1%`) | Locked **`AH2 = 84–94%`** (all 4M!) | Locked **`AH1 = 82–90%`** (`AH2 = 1–4%`) |
| Peak `ARM%` / `EYE%` / `FIN%` | `19%` / `8%` / **`16%`** (`3.6M`: `1G1M2J1A1F(2H)`) | **`26%`** / `12%` (`3.0M`: `1G1M2E1J`) / `3%` |
| Notable Late Clades (`2M → 4M`) | `4G1M(2H):33%`, **`1G1M3J1A(2H):17%`**, **`1G1M2J1A1F(2H):9%`** | `2G1M(1H):50%`, `1G1M1A(1H):22%`, `1G1M2E1J(1H):9%` |
| Adjacent `200k` Shifts (`dir / coex / rev`) | `1 / 0 / 3` (Red-Queen cycling) | `2 / 0 / 1` (incumbent lock-in) |
| Long Span `4M vs 2M` / `4M vs 3.2M` | `+0.145` / `+0.058` (`s_ij = +0.506`) | `-0.113` / `-0.037` |
| Knockouts at `t = 4M` (`SELF / REC / EYE / BRN`) | `-0.082 / +0.004 / n/a / n/a` | **`-0.018 / +0.099 / +0.186 / +0.092`** (all 3 `+`!) |
| Exact Energy Ledger `rel\|dE\|` (4M total!) | **`9.97 × 10⁻¹⁰`** | **`5.59 × 10⁻¹⁰`** |

### Key Conclusions
1. **First organic pure-RFT `CELL_FIN` breakout (`s101`, `t = 3.6M`):** Finned armored dual-jaw `2H` apex predators (**`1G1M2J1A1F(2H): 9%`**, `FIN = 16%` with compact evolved hydrofoils `span = 1.5, stiff = 3.8`) emerged completely organically without any fake lift, alongside triple-jaw armored hunters (`1G1M3J1A(2H): 17%`) and 5-cell `4G1M(2H): 33%` mega-grazers.
2. **All three causal knockouts simultaneously positive at `t = 4,000,000` (`s202`):** `s_rec = +0.099`, `s_eye_ko = +0.186`, `s_brn_ko = +0.092` against a dead-center `s_self = -0.018`, with `minN = 337` and `rel|dE| = 5.59 × 10⁻¹⁰` across 4 million steps.
3. **Clear stationary-environment plateau between `2M` and `4M`:** Both seeds exhibited persistent historical contingency (`s101` locked in `2H` pelagic vs. `s202` locked in `1H` reef-grazer basins) and settled into Red-Queen cycling (`dir = 1–2/10`, `4M vs 2M = +0.145 / -0.113`) rather than unbounded directional climb — directly motivating **v5.3 Selective Environmental Shocks (`V5_SHOCKS`)**, **Creature-Emitted Toxins & Aposematism (`V5_TOXIN`)**, and active predatory/locomotor costs to break late-stage incumbent lock-in.

---

## 14. Engine v6.3 Pure-Physics Locomotion & De Novo Neural CPG Benchmark (`V6_PURE_RFT`, Seeds `101` & `202`)

**Protocol:** Clean pure-locomotion test (`v5_flags = 37`: Recombination + 3 Biomes + Pure Galerkin RFT, shocks & toxins OFF) from `192` 1-cell `1G` primordial protocells in the `2×` (`1280×1280`, `N_max = 1440`, `α = 1.40`, `μ = 0.02`, Many Faint Wisps) ocean. Engine v6.3 replaces legacy `k_scull`, `myo_w`, and global clock with:
- Strang-split symmetric implicit Galerkin slender-rod RFT (`g_par = 0.010, g_perp = 8.0`, exact Purcell Scallop Theorem `1H = 1.48 px`, `u = 0` stillness `0.0 px`, `dt/2 = 2.29%`) running `3` coupled `(sens[0] + RK2 CTRNN + 2-substep Galerkin)` cycles per ecological tick at `dt_mech = 1.25 * dt` (`3.75×` mechanical-to-ecological clock so pure-RFT swimmers cruise at `~0.9–1.9 px/step`),
- Slip-limited low-Re `CELL_CILIA` (`v_max = 0.12`, slip-limited asymmetric steering `0.21 rev`),
- Zero-tax additive myogenic stretch-reflex + proprioceptive `sens[0]` closed-loop CTRNNs,
- Active jaw-clamping metabolic cost (`0.014 · out[3]²` → `H`) + `+45%` open-jaw form drag.

### Results Summary
| Metric | `s202` (`t = 0 → 2,000,000`, completed) | `s101` (`t = 0 → 600,000`, stopped early at `N=1440` reef lock-in) |
|---|---|---|
| Ediacaran Ciliate Phase | `t = 0 → 1.0M` (`1G1C(0H): 42–54%`) | `t = 0 → <200k` |
| Cambrian Breakout (`CIL → 0%`) | `t = 1.2M`: `AH2=48%, JAW=29%, Pr=21%, k=42k` | **`t = 200k`: `MUS=100%, FIN=50% (2G1M1F:39%), EYE=46%, BRN=20%, Ob=20%, k=11.7k`** |
| Peak Predation / Arms Race | `t = 1.6M–1.8M`: `AH2=88%, JAW=48%, Pr=36%, BRN=35–49%, EYE=13%`, **`469,936` kills!** | `t = 200k`: `2M3E2J(2H):9%`, `1G3M2E1B(2H):11%` |
| Final Reef Convergence | `t = 2.0M`: **`N=1440, AH2=95%, ARM=100%, Rf=100%`**, `1G2M1A(2H):78%` | `t = 400k–600k`: **`N=1440, AH2=97%, ARM=95%, Rf=100%`**, `1G2M1A(2H):84%` |
| Chemical Trophic Tiers (`C0/1/2/3+/6`) | **`19 / 17 / 14 / 37 / 13%`** (all 6 tiers!) | **`17 / 15 / 13 / 39 / 15%`** (all 6 tiers!) |
| Adjacent `200k` Shifts (`dir / coex / rev`) | `3 / 3 / 3` | — |
| Causal Recurrent Knockout (`s_rec`) | **`+0.919` (all-time record!)** (`s_self = -0.116`) | — |
| Invasion (`s_fswim` / `s_fpred`) | **`-0.092` / `-0.921`** (evolved `2M` beats hand-tuned Founders!) | — |
| Exact Energy Ledger `rel\|dE\|` | **`6.68 × 10⁻¹⁰`** (`minN_trough = 120`, `857k` births) | `< 1e-10` |

### Forensic Proof of De Novo Pure Neural CPGs (`s202`, `t = 2,000,000`, 40 Sampled Swimmers)
- **`37/40` (`92%`) swim `> 100 px` in 500 calm-water steps with BOTH stretch-reflex (`out[5] = -1`) AND cilia (`out[6..7] = 0`) disabled** (`5/40` exceed `300 px`).
- **Population means (500 steps):** Full intact = **`786.5 px`** (`1.57 px/step`, `3.0×` over stretch-reflex alone `260.3 px`) · Pure Neural CPG (stretch OFF) = **`213.5 px`** · Pure CPG + `Pr` (`sens[0]`) KO = **`1.0 px` (`-99.5%` collapse!)** · Pure CPG + `w_rec` KO = **`128.2 px`**.
- **Champion (`id=855523`, `gen=2093`, `[0:ARMOR]→[1:MUS]→[2:GUT(6→7)]→[3:MUS]`):** Full = **`+985.7 px`** (`1.97 px/step`) · Pure Neural CPG = **`+433.8 px`** → **`+2.4 px`** (`-99.4%`) on `sens[0]` KO · Evolved coupled Hopf + proprioceptive CTRNN (`w_rec = [[+2.27, +0.36], [-2.74, +1.72]]`, `w_in[*][Pr] = [+4.31, -3.18]`).
- **Key Ecological Insight:** Without Reef Bleaching shocks (`V5_SHOCKS = OFF`), both seeds independently converged onto an unbreakable **`Rf = 100%`, `ARM = 100%`, `N = 1,440`** coral-reef fortress that drove predators to `0%` — motivating our next benchmark with **`V5_SHOCKS` + `V5_TOXIN`** re-enabled on top of v6.3!

---

## 15. Engine v6.4 Full Feature Benchmark (`V6_PURE_RFT + V5_SHOCKS + V5_TOXIN + Brain Fix`, Seeds `101` & `202`)

**Protocol:** `2,000,000`-step runs (`v5_flags = 61`: Recomb + Biomes + Toxins + Shocks + Pure RFT v6.3 + `CELL_BRAIN` head-hammer fix `7c15e35`) with safe `75%/25%` Chemical Upwelling.

### Results Summary (`t = 0 → 2,000,000`)
| Metric | `s101` (`v6.4`, 2M) | `s202` (`v6.4`, 2M) |
|---|---:|---:|
| Births / Kills / Generations | `818k` / `190,087` / `1,487` | **`1.59M` / `1,106,772` / `3,157`** |
| Shocks Survived / `minN_trough` | `8` / `40` (zero extinctions!) | **`9` / `153`** (zero extinctions!) |
| Peak Pelagic Phase | `t=800k–1M`: `1G3M(2H):55%`, `1G2M2J(3H):17%` | `t=400k`: **`2G2M1E(2H):43% (EYE=51%)`**; `t=1.6M`: **`1G2M1A:47%` + `1G2M1J:36%`** |
| Reef Lock-In Onset (`Rf = 100%`) | `t = 1.2M` (`800k` predator-free reef steps!) | `t = 1.8M` (`200k` reef steps) |
| Adjacent `200k` Shifts (`dir / coex / rev`) | `2 / 2 / 3` | **`4 / 1 / 3`** (`t=0→800k` 4 consecutive `+`!) |
| Knockouts at `t = 2M` (`REC / EYE / BRN`) | `-0.508 / -0.072 / +0.202` (`s_brn_ko = +0.202`!) | **`+0.644 / +0.117 / -0.195`** |
| Calm-Water Swim (`Mean Full / Max PureCPG`) | `10.5 px / 10.2 px` (devolved into sessile reef polyps!) | **`513.5 px / 549.7 px`** (`Sens0KO = 1.6 px`!) |
| Exact Energy Ledger `rel\|dE\|` | `1.36 × 10⁻⁹` | `1.75 × 10⁻⁹` |

### Key Conclusions
1. **Zero shock extinctions & richer dynamics:** Both seeds survived `8–9` aperiodic shocks cleanly, and `s202` achieved **`4/10` consecutive directional time-shift wins**, **`1.11M` kills**, **`s_rec = +0.644`**, **`s_eye_ko = +0.117`**, and a **`549.7 px` pure neural CPG champion**.
2. **Predation is what maintains neural swimming (Darwinian regression test!):** Spending `800k` predator-free steps inside `Rf = 100%` on `s101` caused `1G2M1A(2H)` to **actively devolve its swimming speed to `10.5 px`** (becoming nearly sessile coral-dwelling grazers, while keeping `s_brn_ko = +0.202`), whereas `s202` under active predation maintained `513–550 px` pure neural CPGs.
3. **Clear next architectural upgrade:** Confining dense calcified coral (`mat > 6`) to the **Coral Shelf biome** will prevent `1G2M1A` from paving the deep ocean (`180` bricks/step > 1-quadrant bleaching), guaranteeing permanent coexistence between armored reef dwellers and pelagic swimmers/predators/venomous `CELL_TOXIN` clades.


---

## 16. Engine v6.7 Multi-Organ Radiation & Ecological Coexistence Campaign (`V6_PURE_RFT + V5_SHOCKS + V5_TOXIN`, 3 Seeds × 2M)

**Date:** 2026-12-25  
**Objective:** Starting from v6.6 Pure RFT (`d319718`), identify physically honest, exploit-free settings where `2H` neural CPG swimmers and active predators reliably emerge de novo from `1G` protocells alongside frequent, causally verified emergence of **all five specialized organs** (`EYE`, `ARMOR`, `FIN`, `BRAIN`, `TOXIN`), with zero extinctions (`minN >= 50`), zero permanent `Pr = 0% / N = 1440` reef lock-in, `10/10` unit tests passing, and exact energy conservation.

### 16.1 Baseline (`v6.6`) & Quantitative Root-Cause Diagnoses
| Baseline Run (`v6.6`, 2M) | Outcome & Diagnosed Barriers |
|---|---|
| `s101` (`bench_2m_v66_logs/s101.log`) | Reached `AH2=84–89%, ARM=99–100%, Pr=13–33% (Ob=24%), EYE=21% (600k), BRN=16% (800k), FIN=0%, TOX=0–1%` before suffering a shock-predator extinction (`minN=0` at `t=900k` during `SHOCK_UPWELLING` + `Ob=24%` predation). |
| `s202` (`bench_2m_v66_logs/s202.log`) | Survived `2M` (`N=314, minN=57, AH2=81%, Pr=31%, CPG=99%, 1.20M kills, s_rec=+0.840, rel|dE|=4.38e-10`), but final organs collapsed to `EYE=2%, ARM=0%, BRN=0%, FIN=0%, TOX=0%` (`s_eye_raw=-0.937, s_eye_wired=-0.792, s_brn_cost=-0.499`). |

**Five Physical / Ecological Invasion Barriers Uncovered & Fixed:**
1. **`CELL_EYE` + `CELL_BRAIN` (84% Backward-Looking Eyes & Proprioceptive CPG Stall):**
   - *Diagnosis:* Real evolved `2H` CPG swimmers swim head-first or tail-first 50/50 (`s202` Screen 5: `fwd=44, bwd=238`), so hardcoding bilateral eyes to `+heading` forced 84% of eyes to point backward. Feeding vision into `H=2` wobbled the CPG (`s=-0.799`), and adding a supraspinal rudder bias without spindle co-activation shifted `bend0` in `sens[0]`, stalling proprioceptive CPGs (`s=-0.260`).
   - *Fix:* Anatomical parent-segment gaze axis (flips `180°` when `cos(bp_ang) < 0`), invertible retinal opponent stereo basis on `sens[2..5]` (`eΔ, eΣ, tΔ, tΣ`), wide 3-ray wisp fan (`0, ±0.22 rad`), supraspinal reticulospinal rudder (`h[2..H-1] → w_out[7] → 0.48*tanh`), and **vertebrate gamma-efferent spindle co-activation** (`o->sens[0] = tanhf(1.8 * (bend0 - steer_bias))`).
   - *Controlled Verification (real evolved `s202` `2H` CPG swimmers):* Unwired `bare_eye = -0.250` (honest cost), inverted sign = **`-1.000`** (steers away from wisps), correct sign `EYE+BRAIN` = **`+0.372`** (`+0.622` causal gain!).
2. **`CELL_FIN` (Jointed-Fin Catch-22 → Lighthill Fin-Fold Hydrodynamics):**
   - *Diagnosis:* Stiff passive caudal fins (`k=46..52`) turned `1H` scallops into cheap 2-DOF whips (`2G1M1F(1H) = 511 px > 2H = 328 px`, hijacking `AH1 = 93%`), while soft caudal fins (`k=6.5`) folded sideways on fast real `2H` swimmers (`net` dropped `656 → 60 px`).
   - *Fix:* **Lighthill/Gray-Hancock fin-fold hydrodynamics** inside implicit `galerkin_rod_pass` — each `CELL_FIN` extends its parent spine rod's normal blade area (`gn_d = (8.0 + 2.8 * fin_eff) * rm`, wake-shadowed cap `fin_eff <= 10.0`).
   - *Controlled Verification:* `1G2F(0H) vs 1G(0H) = -0.026` (zero `0H` exploit), `real 2H vs 1H+FIN(sp=8,st=8) = +0.643` (zero `1H` hijack), `real 2H+finfold vs real 2H = +0.387` (`+107%` to `+560%` straight-line range boost, `dt/2 = 2.33%`).
3. **`CELL_TOXIN` (Suicidal Kin-Bump Bug & Post-Mortem Spite):**
   - *Diagnosis:* Harmless neighbor overlaps stacked `pain_accum += 0.3` past `pain_tox > 0.35`, causing grazers to dump `~90 E` into useless toxin plumes with zero predators; contact venom acted only after fatal bites.
   - *Fix:* Cap harmless bump `pain_accum` at `1.0f` (`pain_tox > 2.20f`, real bites/burns only); pre-bite nematocyst sting mitigation (`eff_venom = 0.35 + 0.18*pot`) + Newton-3rd-law jaw separation recoil + lightweight `0.30`-mass gland (`100%` speed preservation). Verified causal venom Δ = **`+0.957`** (`ON=+0.366` vs `OFF=-0.591`).
4. **`CELL_ARMOR` & Coral Reefs (Lateral Parachute Bug & `7×` Washout Lock-In):**
   - *Diagnosis:* Lateral/bilateral `CELL_ARMOR` bonds entered `galerkin_rod_pass` perpendicular to motion (`g_perp = 8.0`), dropping `2H+2ARM` speed `96%` (`328 → 14 px`). Meanwhile, `kill_organism` & `predation` bypassed the Coral Shelf biome cap, and `step_chemistry` skipped both diffusion AND washout `85.7%` of the time at `mat = 24`, turning the Coral Shelf into a `7×` nutrient compost pile that locked `N = 1440 / Pr = 0%`.
   - *Fix:* Exclude `cb->side != 0` & off-axis armor from perpendicular rod drag, enforce `world_matrix_cap_at` (`0` outside Coral Shelf, `1..24` inside) in all 3 matrix writers, and separate reef **diffusion** trapping (`mat / (mat + 12)`) from chemical **washout** (always runs at exact `1/2048`).
5. **Trophic Stability & Machine-Epsilon Kahan Ledger:**
   - Added Holling Type II predator satiation (`atk->E >= atk_e_max`), Lindeman trophic conversion (`spec_eff <= 0.62`, `raw_dmg = 18 + 22*bite`), realistic apex jaw metabolism (`maint = 2.4×`, `jaw_work = 0.028`), closed the `C0 → C6` fake-carrion fermentation shortcut (`prod_b = (b == 6 && a < 5) ? 7 : b`), moderated `SHOCK_UPWELLING` (`25%` of non-cradle wisps at `2×`), matched `root_build_e` to `(double)(float)cell_type_mass_val(...)`, and added runtime Kahan compensated summation (`ledger_H_comp`, `ledger_S_comp` outside `EnergyLedger` → zero `.emb` format change) eliminating floating-point absorption drift at `H ~ 3×10⁸` (`rel_d = 1.53 × 10⁻¹⁶` over `100k` steps / `89,343` births!).

### 16.2 Iterative Ablation Log (`v6.7` Campaign)
| Iteration | Key Change Tested | Outcome / Finding |
|---|---|---|
| `Screens 1–4` (`1M`) | Bare `g_par` & `out[7]` rudder sweeps | High `g_par >= 0.05` & `H=2` `b_out[7]` drift stalled `2H`; fixed by `g_par=0.012` & `H>2`-only rudder. |
| `Screen 5` (`1M`) | Fixed `TOXIN` kin-bump + `FIN` `gn_d=1.45*sp` | `AH2=78–89%` (3/3), `TOX=45%`, `BRN=24–30%`, `FIN=93%` (`s303`), `ARM=15%`; exposed 84% backward-eye bug. |
| `v6.7a–c` (`2M` partial) | Anatomical gaze + gamma-efferent + stiff `FIN` / cheap `ARM` | Gamma-efferent flipped `EYE+BRAIN` to `s=+0.372`; stiff `FIN` caused `1H+FIN` hijack (`AH1=93%`); cheap `ARM` + uncapped `kill_organism` caused `N=1440 / Rf=76%` lock-in. |
| `v6.7d–e` (`2M` full 3-seed) | Biome cap on calcification + midpoint `ARM`/`FIN` + zero-DC `BRAIN` | **Zero extinctions (`3/3`)**, **`s202` de-novo visual tectum (`EYE=70%, BRN=71%, s_eye_ko=+0.347, s_brn_ko=+0.409`)**, `s303` `EYE=88%`, `ARM=98%`, `FIN` genuine (`+123.7%` speed, `s=+0.178`), `s101` 16-cell `0→6+6→7` whales (`minN=19`, `TOX Δ=+0.957`). |
| `v6.7f–i` (`2M` partial) | Washout separation + Lighthill fin-fold + `0→6` fix + Lindeman `spec_eff` | Eliminated `N=1440` reef lock-in (`s202: ARM=79%, N=315, Pr=14%`) and unlocked `2H` fin-fold (`s202: FIN=49%, 4G2M2F(2H):25%`); early `1G` predator overshoot on `s303` diagnosed & fixed by apex `CELL_JAW` metabolism (`2.4×`). |
| **`v6.7j` (Final 3-Seed 2M)** | **All fixes combined (`world.c` final)** | **All 3 seeds survive `2M` (`minN = 82–322`), zero reef lock-in, `AH2 = 92–98%`, all 5 organs `>= 15%` in `>= 2/3` seeds, `10/10` unit tests PASS.** |

### 16.3 Final 3-Seed × 2,000,000-Step Validation Results (`v6.7j`)
| Metric (`2,000,000` steps, `2×`, `v5_flags = 61`) | Seed `101` (`bench_2m_v67j_logs/s101.log`) | Seed `202` (`bench_2m_v67j_logs/s202.log`) | Seed `303` (`bench_2m_v67j_logs/s303.log`) |
|---|---:|---:|---:|
| Survival / `minN_trough` / Final `N` | **Zero ext.** / `minN = 168` / `N = 1440` | **Zero ext.** / `minN = 82` / `N = 698` | **Zero ext.** / `minN = 322` / `N = 883` |
| Generations / Births / Predation Kills | `1,587` / `1.56M` / `672,197` | `2,520` / `1.75M` / `1,182,413` | `1,859` / `1.67M` / `1,052,704` |
| Shocks Survived / Reef Cover `Rf` | `8` / `26%` (capped to Coral Shelf) | `8` / `29%` (capped to Coral Shelf) | `7` / `29%` (capped to Coral Shelf) |
| Final `AH2` / `CPG` | **`98%`** / **`100%`** | **`92%`** / **`98%`** | **`92%`** / **`100%`** |
| Active Predation `Pr` (range / final) | `1–7%` (`Ob` up to `6%`) / `1%` | **`7–24%`** (`Ob` up to `9%`) / **`9.5%`** | **`4–15%`** (`Ob` up to `3%`) / `1.5%` |
| **`EYE` (peak / wave)** | **`17%`** (`400k`), **`16%`** (`1.8M`), `10%` (`1M`) | **`26%`** (`600k`), **`23%`** (`400k`), `8%` (`1.6M`) | **`16%`** (`1.4M`, `2G2M2E1A(2H):12%`) |
| **`ARMOR` (peak / final)** | **`99%`** / **`99%`** | **`99%`** / **`99%`** | **`100%`** / **`99%`** |
| **`FIN` (peak / final)** | **`49%`** (`1.4M`), **`38%`** (`1.2M`) / `5%` | **`10%`** (`200k`), `6%` (`1.2M`) / `4%` | **`24%`** (`1.8M`, `2G2M1A1F(2H):22%`) / `2%` |
| **`BRAIN` (peak / final)** | **`42%`** (`2M`, `H = 2.9`) / **`42%`** | **`29%`** (`600k`), `13%` (`1.6M`) / `1%` | `9%` (`1.2M`) / `4%` |
| **`TOXIN` (peak / final)** | **`59%`** (`2M`), `19%` (`1M`) / **`59%`** | **`34%`** (`2M`), `19%` (`1.4M`) / **`34%`** | **`25%`** (`1.2M`), `20%` (`400k`) / **`15%`** |
| Adjacent `200k` Shifts (`dir / coex / rev`) | `3 / 0 / 2` (`2M vs 0k = +0.245`) | `2 / 0 / 4` (`2M vs 0k = +0.712`) | `4 / 3 / 2` (`2M vs 0k = +0.233`) |
| Causal Knockouts (`s_rec` / `PureCPG → Sens0KO`) | `champ 125.5 → 0.0` (`∞` drop) | **`s_rec=+0.527`**, `s_brn_ko=+0.125`, `s_eye_wired=+0.019`, **`281.0 → 24.0` (`783.7 → 14.5`)** | **`s_rec=+0.538`**, **`132.5 → 55.6` (`RecKO 27.7`, champ `752.9`)** |
| Forensic `FIN` Ablation (Intact vs Finless) | **`53.3 vs 22.5 px (+136.9%, n=72)`** | **`437.5 vs 127.2 px (+243.9%, n=26, u=0: 0.022)`** | `n=14` (`u=0: 0.018`) |
| Exact Energy Ledger `rel\|dE\|` (`2M` steps) | **`6.79 × 10⁻¹⁰`** | **`5.35 × 10⁻¹⁰`** | `4.17 × 10⁻⁹` pre-Kahan; post-Kahan **`rel_d = 1.53 × 10⁻¹⁶`** (`-1.19e-7` over `100k` steps / `89,343` births!) |

### 16.4 Forensic Dossier: Most Interesting Evolved Creatures (`v6.7e` & `v6.7j`)
1. **De-Novo Approach-Food / Flee-Predator Visual Brain (`v6.7e s202`, `Org #2134168`, Gen `3,849`, `2G2M2E1B(2H)` — `57%` of population):**
   - *Snapshot:* `snapshots/bench2m_v67e_s202_t2000k.emb` (`N = 406, minN = 68, Pr = 14%, EYE = 70%, BRN = 71%, TOX = 21%, rel|dE| = 3.70e-10`).
   - *Body Plan (`7` cells, `H = 4`):* `[0:MUS] → [1:MUS] → [2:2×GUT(0→1)] + [3:2×EYE(pb=95, ang=+0.99)] + [4:BRN]`.
   - *Evolved Circuit:* Clean division of labor between a spinal proprioceptive CPG on `h[0..1]` (`Pr = -3.96 / +3.46`, `H0 = +1.69, H1 = +2.89`; `PureCPG = 963.9 px → Sens0KO = 8.1 px`, `119×` drop) and a **supraspinal optic tectum in `h[3]`**: opponent proximity `eΔ = -3.10` + opponent wisp/tag `tΔ = +2.30` driving the reticulospinal rudder `Rd = -2.06` (`274/274` = `100%` wired, `mean |w_eye| = 12.74, mean |w_rd| = 2.50`). Steers *toward* food wisps (`tΔ > 0`) and *hard away* from approaching foreign predators (`eΔ > 0, tΔ < 0`).
   - *Causal Proof:* Live ecosystem knockouts **`s_eye_ko = +0.347`**, **`s_brn_ko = +0.409`**, **`s_rec = +0.809`** (plus solo `BRAIN H2-KO = +0.155`), coexisting with venomous `4H` predators (`2G2M2J1T(4H): 15%`).
2. **Armored Venomous Two-Stage-Gut Leviathan Whales (`v6.7e s101`, `Org #198760`, Gen `1,384`, `4G2M1E3J2A1F3T(2H)` — `83%` of population):**
   - *Snapshot:* `snapshots/bench2m_v67e_s101_t2000k.emb` (`N = 35, c = 16.0, rel|dE| = 1.14e-11`).
   - *Anatomy & Trophic Engine:* A `16`-cell armored, venomous omnivore-predator wearing two heavy armor plates (`pa = 4, 6`), three toxin glands (`pot = 2, 2, 6`; causal venom Δ = **`+0.957`**), three jaws, and an internal **two-stage digestive tract**: one `GUT(0→6)` fermentation shortcut excreting `C6` straight onto its own tile, immediately consumed by three `GUT(6→7)` carrion guts sharing the `gkey = 64` carnivore pool (`meanChemE = 550.4, meanPredE = 79.6, meanAge = 909`). Verified `PureCPG = 142.9 → Sens0KO = 23.2` (`6.2×` drop); inspired the `v6.7f` fix routing plant fermentation shortcuts to inert `C7` waste instead of fake carrion `C6`.
3. **Armored Fin-Fold Venomous "Manta Ray" (`v6.7j s202`, `Org #1748398`, Gen `2,507`, `8` cells, `age = 2,546`):**
   - *Snapshot:* `snapshots/bench2m_v67j_s202_t2000k.emb` (`N = 698, minN = 82, AH2 = 92%, Pr = 9.5%, ARM = 99%, TOX = 34%`).
   - *Body Plan:* Armored ostracoderm head shield (`n0: ARM pa=1`) flanked by paired Lighthill fin-folds (`n4: 2×FIN`), muscular spine (`n1: MUS`) carrying bilateral `C1→C2` cross-feeding guts (`n2: 2×GUT`) and paired `pot = 7` venom glands (`n3: 2×TOX`), swimming at `437.5 px` intact vs `127.2 px` finless (**`+243.9%` fin-fold speed boost**, `u = 0: 0.022`).
4. **Armored Reef Shark (`v6.7j s202`, `Org #1748310`, Gen `2,295`, `5` cells, `ePred = 962.9, eChem = 1078.0`):**
   - *Body Plan:* Armored nose shield (`n0: ARM pa=4`) → muscular neck (`n1: MUS`) → forward jaw (`n2: JAW pb=5`) → bilateral carrion-scavenging guts (`n3: 2×GUT(6→7)`), hunting armored reef dwellers inside `Rf = 29%` Coral Shelf reefs while staying immune to reef drag (`bulky_unarmored = false`).
5. **Brainy + Venomous `3H` Armored Cruiser (`v6.7j s101`, `Org #1551324`, Gen `1,534`, `7` cells, `H = 4, age = 3,472`):**
   - *Snapshot:* `snapshots/bench2m_v67j_s101_t2000k.emb` (`AH2 = 98%, ARM = 99%, TOX = 59%, BRN = 42%`).
   - *Body Plan:* Armored head (`n0: ARM`) → twin serial muscles (`n1: MUS, n2: MUS`, `5` hinges) → bilateral `C3→C4` deep cross-feeding guts (`n3: 2×GUT`), midline `CELL_BRAIN` (`n4`), and `pot = 5` toxin gland (`n5`), living `3,472` steps (`eChem = 1,154 E`).

---

## 17. Engine v6.9 Scale & Morphology (`3H–5H` Anguilliform Eels, Positional Armor & Carrying Capacity)

**Date:** 2026-12-25  
**Motivation:** Following a 3-arm Shock A/B/C screen (`SHK=STRONG` triggered mass extinction on `s101` while still allowing `N > 1,000` reef packing on `s202/s303`, whereas unarmored `off_s202` at `N = 453` erupted into `EYE = 46%, BRN = 82%, FIN = 35%, TOX = 67%`), we implemented three pure-physics Scale & Morphology upgrades alongside positional armor & carrying-capacity calibration:

1. **Slender-Body Wake Drafting & Reynolds Fineness (`galerkin_rod_pass` + Stokes drag):** Interior inline spine vertebrae (`nb_cnt == 2, cos < -0.45`) pay streamlined skin friction (`0.42×` Stokes drag, `0.65×` inline `g_par`) and gain modest slender-body normal thrust scaling (`1.00×` on `1H/2H` up to `1.42×` on `5H`).
2. **Distributed Multi-Hinge Proprioception & Lamprey Spinal Relay:** `sens[0]` blends anterior + mid-body bends (`0.72·bend[0] + 0.28·bend[1]`) on `3H+` bodies; midline posterior hinges (`act_hi >= 2`) relay upstream curvature (`0.62·tanh(2.6·prev_act_bend)`) strictly gated by upstream neural drive (`u = 0 → 0.0 px` exact stillness); `CELL_MUSCLE` additions/flips reset `mirror = 0` and stagger phase channels.
3. **Size-Structured Predation & Allometric Scaling:** Bite momentum/gape scales smoothly by `(M_atk / M_vic)^0.45` (`[0.45, 1.75]`); Kleiber's Law (`M^0.78` cell maintenance, `M^0.25` lifespan up to `1.5×`, sub-linear large-body egg threshold above `5` cells) enables larger `6–14`-cell bodies without stalling r-selection.
4. **Positional Armor & Carrying Capacity:** `pa = 1` armor floor (`mass = 1.01`, `drag = 1.20×`), positional bite protection (`2.35× local` plate vs `0.16× flank`), per-cell reef crevice drag (`1 - 0.80·arm_frac`), narrower Coral Shelf (`bw[1] > 0.30, mat/(mat+18)`), and `maint_base = 0.052`.

### Hydrodynamic Verification (`500` steps, Pure Neural CPG) & `1M` De-Novo Screening
| Serial Body Plan | Displacement | Efficiency | Ledger / Invariants |
|---|---:|---:|---|
| `1H` (`3` cells) | `1.0 px` | `0.02 px/E` | Exact Purcell Scallop Theorem (`0.00e+00`) |
| `2H` (`4` cells) | `343.1 px` | `6.66 px/E` | `dt/2 = 0.52%`, `10/10` unit tests PASS |
| `3H` (`5` cells) | **`555.1 px`** (`+62%`) | **`9.59 px/E`** | `4.37 × 10⁻¹¹` |
| `4H` (`6` cells) | **`704.6 px`** (`+105%`) | **`11.04 px/E`** | `0.00e+00` (`u = 0`: **`0.0 px`**) |
| `5H` (`7` cells) | **`820.3 px`** (`+139%`) | **`11.81 px/E`** | `1.46 × 10⁻¹⁰` |

- **`v6.9 s101` (`1M`, `bench_v69_logs/s101.log`):** Zero `1,440` cap-hitting (`N = 116–439`), evolved `c = 7.1`-cell **`2G4M(3H): 35%`, `2G4M1T(3H): 17%`, and `2G4M2J1T(5H): 11%`** (`FIN` peaked `89%`, `TOX = 49%`, `6/10` directional shifts, **`PureCPG = 1,173.1 px → Sens0KO = 20.7 px`**, **`rel|dE| = 0.000e+00`**).
- **`v6.9b s101` (`1M`, `bench_v69_logs/v69b_s101.log`):** Peaked at **`N = 405, c = 7.6, H = 2.9, EYE = 89%, BRN = 45%, FIN = 47%, TOX = 34%, Pr = 12%`** (`2G2M2E2F1T(2H): 26%`, `2G2M2E1B(2H): 23%`, `2G1M2E1J1B(2H): 7%`), finishing at `N = 601, FIN = 82%, s_eye_ko = +0.229`, beating both hand-tuned founders (`s_fswim = -0.652, s_fpred = -0.632`), **`rel|dE| = 1.72 × 10⁻¹⁶`**.

### 17.1 Formal 3-Seed × `2,000,000`-Step Validation (`v6.9.1`)
Hotfixes added over `v6.9` before full 3-seed validation: capped predator gape boost (`[0.50, 1.25]`, excluding apex `CELL_JAW` from Kleiber discount), lowered `galerkin_rod_pass` tangential armor drag (`0.011 → 0.0045 * arm_pa`, new armor starts `pa = 2`), and added quadratic `O(H²)` upkeep for 3+ stacked brains (`0.25 + 0.35·k²`, eliminating neutral `H = 12` brain spam).

| Metric (`2,000,000` steps, `2×`, `v5_flags = 61`) | Seed `101` (`bench_2m_v691_logs/s101.log`) | Seed `202` (`bench_2m_v691_logs/s202.log`) | Seed `303` (`bench_2m_v691_logs/s303.log`) |
|---|---:|---:|---:|
| Survival / `minN` / Final `N` / Max `N` | Extinct `1.4M→1.6M` (Shock #7, `Rf=0%`) / max `590` | **Zero ext.** / `minN = 301` / `N = 765` (max `1,285`) | **Zero ext.** / `minN = 76` / `N = 419` (max `548`) |
| Generations / Births / Kills | `2,138` (`1.4M`) / `898k` / `676,393` | `2,826` / `2.11M` / **`1,166,840`** | `2,077` / `992k` / `514,213` |
| `1,440` Cap-Hitting / Peak `c` / Peak `H` | **Never** / `c = 7.7` / `H = 2.9` | **Never** / `c = 3.5` (`8H` shark!) / `H = 2.3` | **Never** / **`c = 9.0`** / **`H = 5.1`** |
| Peak `AH2` / `Pr` (range) | **`91%`** / `10–25%` (`Ob` up to `7%`) | `57%` / `3–7%` (`Ob` up to `3%`) | **`96%`** / `2–17%` (`Ob` up to `7%`) |
| **`EYE` / `ARMOR` / `FIN`** (peaks) | **`85%`** / **`37%`** / **`27%`** | `8%` / **`37–63%`** (sustained!) / `6%` | `7%` / **`21%→99%`** / **`36%`** |
| **`BRAIN` / `TOXIN`** (peaks) | **`43%`** / **`69%`** | `16%` / **`24%`** | **`86%`** / **`76%`** |
| Notable Evolved Clades | `4G3M(5H):9%`, `2G3M1T(3H):28%`, `2G2M2E1J2A(4H):28%` | `1G2M1A(2H)+1G+1G2M1A1T`, **`2G3M1E5J1A1F(8H):4%`** | `5G2M1T`, `4G2M1A1F`, `3G2M1A1B1T`, `6G2M2B1T` |
| Adjacent `200k` Shifts (`dir / coex / rev`) | `3 / 3 / 4` (over `0 → 1.4M`) | `1 / 1 / 3` | **`5 / 2 / 3`** (all 5 long spans `> 0`!) |
| Knockouts & CPG (`s_rec` / `PureCPG → Sens0KO`) | `CPG = 98–100%` through `1.4M` | **`s_rec=+0.180`**, **`s_brn_ko=+0.037`**, `75.9→3.8` (champ `124.0→3.5`) | **`s_rec=+1.431` (record!)**, `216.6→15.6` (champ `579.4→23.6`) |
| Beats Hand-Tuned Founders (`s_fswim / s_fpred`) | — | **`-0.110 / -0.950`** | **`-0.324 / -1.081`** |
| Exact Energy Ledger `rel\|dE\|` (`2M` steps) | **`0.000e+00`** | **`9.636 × 10⁻¹⁶`** | **`0.000e+00`** |

- **Key Takeaways:** Zero `1,440` cap-hitting across all 30 checkpoints (`max N = 1,285`, `s303` stayed `296–548`), exact machine-epsilon energy conservation (`0.000e+00` to `9.64e-16`), genuine naked-vs-armored polymorphism (`21–63%`), larger `6–13`-cell `3H–8H` eel/shark body plans, and an all-time record `s_rec = +1.431` on `s303` — with one remaining edge case (`s101` Shock #7 extinction during a brief `Rf = 0%`, `ARM = 1%` unarmored eel phase at `t = 1.4M→1.6M`).
