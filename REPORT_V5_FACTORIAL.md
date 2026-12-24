# Embodied ALife v5 — Overnight `2×2×2` Full Factorial Report (`32,000,000` Steps)

**Date:** 2026-12-24  
**Design:** Full `2×2×2 = 8`-arm factorial × `2` seeds (`101, 202`) × `2,000,000` steps each (`16` runs, `32,000,000` total steps, `1280×1280` `2×` Many Faint Wisps world, `α = 1.40`, `gated = 1`, `niche = 1`, `rad = 1`).  
**Factors Tested (Independent Toggle Switches in `WorldConfig.sw_v5_flags`):**
- **`R` (`V5_RECOMB`, bit 0):** Modular kin-matched recombination (at `50%` of births, scans `≤ 48 px` for a mature mate with `Hamming(tag) ≤ 2`, splices 1–2 organ nodes + whole-neuron CTRNN row crossover).
- **`S` (`V5_STRETCH`, bit 1):** Purely local proprioceptive stretch-fatigue oscillator (zero global clock) with capped reflex stroke (`1.15` vs `1.85` CPG) and `2.4×` work tax on `2H+` reflex mode (`1.0×` in neural CPG mode).
- **`B` (`V5_BIOMES`, bit 2):** 3 smooth torus-periodic ocean biomes (Pelagic Current Gyre `46%`, Sunlit Reef Shallows `27%`, Murky Abyssal Trench `27%`) + mid-density reef sweet-spot (`erode_p: 40 → 18`, grazer biofilm `sec > 0.24` every 15 steps).

**Verification & Conservation:**
- Pre-flight unit suite: **`7/7 PASSED`** (`stretch_reflex = +132.9 px` vs `CPG = +455.8 px`, `3.43×`; `v3_dE = 0.0`).
- Energy ledger conservation across all `16` runs (`32M` steps): **`max rel|dE| = 3.08 × 10⁻⁹`** (exact double-precision conservation).
- Resumable v3 binary snapshots saved for all `16` runs at `snapshots/v5_fac_f{0..7}_s{101,202}_t2000k.emb`.

---

## 1. Executive Verdict: What Helped, What Hurt, What To Ship Next

| Factor | Verdict | What It Helped (8 ON vs 8 OFF) | What It Hurt / Failure Mode | Recommendation |
|---|---|---|---|---|
| **`R` (Kin-Matched Recomb)** | **HIGHEST UPSIDE, NEEDS BLOAT FIX** | **Massive morphological & neural breakthrough:** `c: 3.88 → 5.21` (`+1.33`), `EYE: +13.1%`, `BRN: +17.2%`, `ARM: +8.3%`, `Rf: +2.2%`, **`Adj Dir: 3.62 → 4.62/10`** (`f=1` hit `6.5/10` + `coex 2.0/10`!), **`2M/1200k` span: `-0.24 → +0.01`** (`R+S`: `+0.66, +0.51`). First-ever simultaneous multi-organ assembly (`4G2M1E1J1A(4H)`, `1G1M2E1J1A3B`). | **70% additive-grafting bias caused severe body bloat** (`c = 10–12`, `7–8B`, `5E`), slashing crash floor **`minN: 164 → 90` (`-75`)**, bottlenecking `f=1` to `N = 30–40`, and driving **`f=5 s202` (`5G4M5E1A3B`) to extinction (`N = 0` at `1200k`)**. | **KEEP — fix in v5.1:** switch from 70% additive grafting to **size-neutral homologous subtree swap** (`50/50` exchange, never net-growing by default) and reduce rate from `0.50` to `0.18`. |
| **`B` (3 Biomes + Reef Sweet-Spot)** | **CLEAR WIN (KEEP!)** | **Hit the exact reef target (`Rf: 1.85% → 5.01%`)**, **doubled deep chemistry (`C3+: 1.21% → 2.43%`)**, **boosted `2H+` pelagic swimming (`AH2: 19.4% → 33.1%`; pure `f=4` hit `91%` & `87%`!)**, improved late span `2M/800k` (`+0.20`), and raised `minN` (`123 → 150` excluding `f=5` recomb-bloat extinction). | Lowered mean `EYE` (`-12.0%`) and `BRN` (`-18.1%`) because murky Abyssal Trenches (`0.35×` eye range) penalized vision across 27% of the map while Gyres favored lean `3G1M(2H)` sprinters. | **KEEP AS DEFAULT** (optionally soften Abyssal eye attenuation from `0.35×` to `0.50×` so vision isn't over-penalized). |
| **`S` (Capped/Taxed Local Stretch-Reflex)** | **FAILED CPG GOAL — HURT `2H+`** | Side-effect of suppressing `2H`: higher `1H` `EYE` (`+20.7%`), `C3+` (`+2.4%`), and produced the **strongest pure neural brain knockout in project history** (`f=2 s202`: **`s_brn_ko = +0.50 / 1k`**, `96.6%` strongly wired!). | **Zero CPG graduation (`Max CPG% = 0%` across all 8 `S=1` runs!)**, **crushed `AH2` (`42.9% → 9.7%`, `-33.2%`!)**, hurt `Adj Dir` (`-1.00`), `ARM` (`-5.2%`), and `2M/800k` span (`-0.42`). The `2.4×` work tax on `2H` reflex let `1H` (`1.0×` work) outcompete `2H` before `2H` could evolve a CPG. | **DROP THE `2.4×` TAX ON `2H` REFLEX** (keep the clock-free local proprioceptive oscillator *only* if zero-tax / speed-matched to `1H`, or test `CELL_CILIA` Option B from `TODO.md`). |

---

## 2. Full 16-Run Summary Table (`t = 400k → 2,000k` Means + Final `t = 2M` Metrics)

| Arm (`f`) | Seed | `c` | `H` | `AH2` | `EYE` | `BRN` | `ARM` | `C3+` | `Rf%` | `CPG` | `minN` | `Dir/Cox/Rev` | `2M/800k` | `2M/1200k` | `s_rec` | `s_eye (n)` | `s_brn (n)` | Top Clades at `t = 2M` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|---:|---:|---:|---|
| `0` Base (`000`) | 101 | 3.5 | 2.0 | 24% | 10% | 2% | 0% | 0% | 0.1 | 0% | 211 | `2 / 0 / 3` | +0.12 | +0.12 | +0.00 | +0.03 (2) | -0.03 (2) | `2G1M(1H):53% 1G1M1J(1H):22% 3G1M(2H):13%` |
| `0` Base (`000`) | 202 | 3.5 | 2.0 | 3% | 25% | 3% | 1% | 0% | 0.0 | 0% | 242 | `4 / 0 / 1` | -0.16 | -0.48 | +0.29 | +0.09 (28) | +0.00 (0) | `2G1M(1H):47% 2G1M2E(1H):28% 1G1M1E1J(1H):13%` |
| **`1` Recomb (`R`)** | 101 | 5.5 | 2.8 | 16% | **51%** | **34%** | 9% | 1% | **8.8** | 1% | *40* | **`6 / 2 / 0`** | -0.21 | +0.24 | +0.05 | **+0.19 (50)** | -0.22 (30) | `2G1M2E(1H):25% 2G1M1A1B(1H):19% 1G1M2E1J(1H):15%` |
| **`1` Recomb (`R`)** | 202 | **8.0** | 3.6 | **96%** | 4% | **44%** | **45%** | 0% | 1.7 | 0% | *30* | **`7 / 2 / 2`** | **+0.81** | -0.86 | +0.04 | -0.15 (14) | +0.00 (0) | **`4G2M1J1A(4H):53% 4G2M1E1J1A(4H):19%`** |
| `2` Stretch (`S`) | 101 | 4.0 | 3.1 | 2% | 30% | **56%** | 1% | 1% | 0.1 | 0% | 129 | `6 / 0 / 1` | -0.62 | -0.12 | -0.04 | -0.32 (6) | +0.15 (40) | `2G1M1B(1H):52% 1G1M1J(1H):23% 1G1M2E1J(1H):8%` |
| `2` Stretch (`S`) | 202 | 3.7 | 2.4 | 3% | 32% | 20% | 1% | 1% | 0.3 | 0% | 131 | `2 / 1 / 4` | -0.05 | -0.20 | +0.10 | +0.07 (36) | **+0.50 (28)** | `1G2M1E(1H):59% 1G1M1J1B(1H):25%` |
| `3` `R+S` | 101 | 6.9 | **6.7** | 4% | **55%** | **81%** | 5% | 4% | 1.6 | 0% | 88 | `5 / 2 / 5` | -0.59 | **+0.66** | **+0.34** | +0.01 (63) | **+0.29 (75)** | `2G1M2E(1H):37% 1G1M1J2B(1H):34% 2G1M3E(1H):8%` |
| `3` `R+S` | 202 | 4.5 | 2.3 | 8% | **72%** | 9% | 5% | 2% | 2.2 | 0% | 117 | `3 / 0 / 1` | +0.20 | **+0.51** | **+0.30** | -0.09 (50) | +0.00 (35) | `2G1M1E(1H):47% 1G1M1J2B(1H):15%` |
| **`4` Biomes (`B`)** | 101 | 4.4 | 2.0 | **91%** | 5% | 1% | 6% | 0% | 1.1 | 1% | 137 | **`6 / 1 / 3`** | **+0.59** | -0.01 | **+0.24** | -0.03 (2) | +0.06 (1) | **`3G1M(2H):60% 1G1M2J(2H):21% 2G1M1J(2H):6%`** |
| **`4` Biomes (`B`)** | 202 | 4.5 | 2.2 | **87%** | 3% | 11% | 1% | 0% | 0.0 | 0% | 147 | `3 / 1 / 4` | +0.19 | -0.58 | -0.12 | +0.00 (0) | -0.01 (27) | **`3G1M(2H):39% 3G1M1B(1H):34% 1G1M4J(2H):9%`** |
| `5` `R+B` | 101 | 4.8 | 3.1 | 7% | 22% | **43%** | 1% | 0% | 0.3 | 0% | **202** | **`7 / 0 / 2`** | **+0.62** | +0.06 | +0.16 | -0.01 (1) | **+0.36 (84)** | `2G1M2B(1H):43% 2G1M4B(1H):16% 1G1M1J2B(1H):14%` |
| `5` `R+B` | 202 | 3.7* | 1.6* | 19%* | 27%* | 21%* | 17%* | 2%* | 5.7* | 0% | **0** | `2 / 0 / 2` | — | — | — | — | — | **EXTINCT at `1200k`** (after `c=12.2` `5G4M5E1A3B` bloat) |
| `6` `S+B` | 101 | 3.3 | 2.1 | 7% | 12% | 5% | 3% | 1% | 0.9 | 0% | 163 | `4 / 4 / 3` | +0.14 | -0.51 | +0.16 | -0.07 (12) | -0.03 (13) | `2G1M(1H):40% 2G1M1E(1H):33% 1G2M1J1B(2H):8%` |
| `6` `S+B` | 202 | 4.1 | 2.2 | 2% | **60%** | 10% | 14% | **6%** | **16.1** | 0% | 154 | `2 / 1 / 2` | -0.37 | -0.18 | -0.01 | -0.06 (35) | -0.04 (2) | `2G1M(1H):30% 1G1M1E1A(1H):27% 2G1M1E(1H):16%` |
| `7` `ALL` (`R+S+B`) | 101 | 3.9 | 2.1 | 43% | 2% | 3% | 5% | 0% | 1.7 | 0% | 105 | `4 / 1 / 2` | +0.45 | -0.11 | +0.14 | +0.03 (2) | +0.00 (0) | `2G1M(1H):48% 1G1M2J(1H):20% 3G1M(2H):9%` |
| `7` `ALL` (`R+S+B`) | 202 | 4.3 | 2.3 | 9% | **50%** | 10% | 7% | **9%** | **14.3** | 0% | 135 | `3 / 0 / 5` | -0.55 | -0.40 | +0.09 | +0.09 (165) | -0.01 (35) | `2G1M3E(1H):26% 2G1M4E(1H):16% 2G1M5E(1H):7%` |

*\*`f=5 s202` averages include post-extinction zeros from `1200k–2000k`; prior to extinction (`200k–1000k`) it reached `c = 12.2`, `EYE = 99%`, `ARM = 60%`, `BRN = 59%`, `Rf = 17%`, `C3+ = 27%`.*

---

## 3. Orthogonal Main Effects (`8 ON` vs `8 OFF` Across All 16 Runs)

| Metric | `Recomb` (`R=1 − R=0`) | `Stretch` (`S=1 − S=0`) | `Biomes` (`B=1 − B=0`) |
|---|---:|---:|---:|
| Mean Body Size (`c`, cells) | **`+1.33`** (`3.88 → 5.21`) | `-0.42` (`4.75 → 4.34`) | `-0.83` (`4.96 → 4.13`) |
| Mean Brain Size (`H`, hidden) | **`+0.78`** (`2.27 → 3.05`) | `+0.46` (`2.43 → 2.89`) | `-0.92` (`3.12 → 2.20`) |
| Multi-Hinge Swimmers (`AH2%`) | `-2.07%` (`27.3 → 25.3%`) | **`-33.24%`** (`42.9 → 9.7%`) | **`+13.71%`** (`19.4 → 33.1%`) |
| Vision (`EYE%`) | **`+13.07%`** (`22.3 → 35.4%`) | **`+20.71%`** (`18.5 → 39.2%`) | `-11.99%` (`34.8 → 22.8%`) |
| Brain Cells (`BRN%`) | **`+17.17%`** (`13.5 → 30.7%`) | `+4.39%` (`19.9 → 24.3%`) | `-18.06%` (`31.1 → 13.1%`) |
| Armor (`ARM%`) | **`+8.32%`** (`3.5 → 11.9%`) | `-5.15%` (`10.3 → 5.1%`) | `-1.46%` (`8.4 → 7.0%`) |
| Deep Food Web (`C3+%`) | `+1.06%` (`1.29 → 2.35%`) | **`+2.44%`** (`0.60 → 3.04%`) | **`+1.22%`** (`1.21 → 2.43%`) |
| Dense Reefs (`Rf%`) | `+2.19%` (`2.33 → 4.53%`) | `+2.44%` (`2.21 → 4.65%`) | **`+3.17%`** (`1.85 → 5.01%`) |
| Max Neural CPG (`CPG%`) | `0.00%` | **`-0.25%` (`0.00%` everywhere!)** | `0.00%` |
| Crash Floor (`minN_trough`) | **`-74.6`** (`164.3 → 89.6`) | `+1.6` (`126.1 → 127.8`) | `+6.9` (`123.5 → 130.4`)* |
| Adjacent Directional (`dir / 10`) | **`+1.00`** (`3.62 → 4.62`) | `-1.00` (`4.62 → 3.62`) | `-0.50` (`4.38 → 3.88`) |
| Adjacent Coexistence (`coex / 10`) | `-0.12` (`1.00 → 0.88`) | `+0.38` (`0.75 → 1.12`) | `+0.12` (`0.88 → 1.00`) |
| Late Span `2000k vs 800k` | `+0.11` (`-0.02 → +0.09`) | `-0.42` (`+0.25 → -0.17`) | **`+0.20`** (`-0.06 → +0.13`) |
| Late Span `2000k vs 1200k` | **`+0.26`** (`-0.24 → +0.01`) | `+0.14` (`-0.19 → -0.04`) | `-0.20` (`-0.02 → -0.22`) |

*\*Excluding `f=5 s202`'s recombination-bloat extinction, `Biomes = ON` averaged `minN = 149.0` vs `123.5` OFF.*

---

## 4. Forensic Snapshot Dissections (Auditing Neural Function vs. Exploits)

Because we caught a physical `CELL_BRAIN` tail-splint keel exploit earlier in `snap_t266k_smart_swimmers.emb`, we directly inspected the saved `t = 2M` snapshots of the strongest `BRN` and multi-organ arms:

1. **`f=2 (Stretch) s202` — Genuine 4-Neuron Sensorimotor Control (`s_brn_ko = +0.50 / 1k`, `n = 28`):**
   - `s_brn_ko` silences **only** `h[2..H-1]` while keeping the physical `CELL_BRAIN` cells intact — so `+0.50 / 1k` is **100% pure neural computation** (cannot be a physical splint!).
   - **`84/87` (`96.6%`)** of brain-bearing organisms were strongly wired (`mean max |w| = 0.750`).
   - Exemplar `id = 1412224` (`JAW → GUT(6→7) → MUS + 2 BRN + 2 EYE`, carrion-eating stereo predator): `h[2]` (`tau = 1.64`) computes a **symmetric stereo visual difference** (`tL = +0.26, tR = -0.26`) combined with `Food = +0.57`, `Reef = +0.88`, `Pain = -0.62`, and drives `o0..o4`, while `h[3]` (`tau = 2.23`) integrates `Pain = -1.02` & `Reef = +1.33` into steering and jaw control!
2. **`f=5 (R+B) s101` — Pure Neural Computation + Additive-Bloat Side-Effect (`s_brn_ko = +0.36 / 1k`, `n = 84`):**
   - **`342/342` (`100.0%`)** of organisms strongly wired `h[2], h[3]` (`mean max |w| = 1.990`), with slow temporal memory (`h[0]: tau = 5.32`) coupled to fast reflex (`h[1]: tau = 0.67`) and `h[3]` (`Food = +2.30, Pain = +1.05 → o2 = +2.85, o4 = -0.81`).
   - **Honest bloat audit:** On `H = 6` (`4B`) individuals created by additive recombination grafting, `h[4]` and `h[5]` were completely zeroed (`0.00`) — confirming that recombination's additive bias over-grew redundant brain cells beyond what selection actually wired.
3. **`f=1 (Recomb) s202` — First-Ever 9-Node, 4-Hinged Armored Eyed Predators (`4G2M1E1J1A(4H)`):**
   - Exemplar `id = 383959` assembled a complete multi-organ chain: front `JAW` (root) → `GUT(0→1)` → `MUS` (+ lateral `EYE`) → `GUT(6→7)` → `ARM(h=6)` → `GUT(6→7)` → `GUT(6→7)` → `MUS`, sustaining `AH2 = 96%, ARM = 100%, EYE = 32%` through `t = 2M` — **but** additive bloat pushed `N` down to `30–57` (near-collapse cannibalistic leviathan regime).
4. **Why `f=5 (R+B) s202` Went Extinct at `t = 1,200k`:**
   - Recombination's `70%` additive-grafting vs `30%` leaf-replacement bias created a relentless upward body-size ratchet (`c: 5.4 → 7.1 → 12.2` by `800k`, peaking at `5G4M5E1A3B(5H)` 18-cell monsters!). Those high-maintenance chimeras depressed population to `N = 119` and then crashed completely to `N = 0` between `1000k` and `1200k`.

---

## 5. Clear Next Steps (v5.1 Cleanup & Recommended Default)

1. **Fix `V5_RECOMB` into Size-Neutral Homologous Recombination (v5.1):**
   - Replace `70%` additive grafting with **size-neutral subtree swap** (only replace an existing leaf/branch of equal node count, or balance `50%` swap / `25%` graft / `25%` prune!) and lower recombination probability from `0.50` to `0.18`. That keeps the huge combinatorial breakthrough (`+13% EYE`, `+17% BRN`, `+8% ARM`, `+1.0 Dir`) while eliminating the `c = 12` bloat extinction!
2. **Keep `V5_BIOMES` ON by default** (nailed `Rf = 5.0%`, doubled `C3+`, boosted `AH2` by `+13.7%` and `f=4` to `89%` `2H+`), softening Abyssal eye range from `0.35×` to `0.50×` so eyes stay competitive across all biomes.
3. **Turn `V5_STRETCH` (`2.4×` tax) OFF by default:** Taxing `2H` reflex crushed `AH2` by `-33%` without producing a single neural CPG (`0%` across 8 runs). Revisit pure-physics CPG graduation later via `CELL_CILIA` + pure-RFT `CELL_MUSCLE` (Option B in `TODO.md`), alongside the `CELL_BRAIN` tail-splint fix and dedicated `CELL_FIN` stabilizer cell!
