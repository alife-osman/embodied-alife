# `embodied-alife` — 10-Million-Step Open-Endedness & Equilibrium Benchmark (`v6.9.1` & `v6.9.3`)

**Question:** Does `embodied-alife` settle into a static evolutionary equilibrium over deep time, or does it sustain open-ended Red-Queen novelty? And do the `v6.9.2 / v6.9.3` living-reef and carrying-capacity fixes break the `1,440` population-cap lock-in without starving the primordial `1G` nursery?

**Protocol ([`src/bench_long.c`](src/bench_long.c)):**
- **Horizon:** `10,000,000` steps per run (`51` checkpoints every `200,000` steps, world snapshots saved every `2,000,000` steps).
- **Metrics tracked per checkpoint:**
  - Ecology & morphology: `N`, generations `G`, mean cells `c`, mean hidden neurons `H`, active hinge depth (`AH1 / AH2 / AH3+`), all 7 specialized organs (`CIL, MUS, EYE, JAW, ARM, BRN, FIN, TOX`), 6-tier chemical partition (`C0/1/2/3+/6`), predator & obligate-carnivore fraction (`Pr%, Ob%`), coral reef coverage (`Rf%`), CPG fraction (`CPG%`).
  - Open-endedness & equilibrium: Shannon clade diversity `H_sh`, Bray–Curtis / L1 turnover vs. previous 200k checkpoint (`D_prev`) and vs. 1M steps earlier (`D_1M`), Bedau–Packard adaptive novelty (`Nov`: cumulative count of brand-new body-plan signatures reaching `>= 3%` population share), and consecutive dominant-clade reign (`Age`).
  - Conservation: exact Kahan ledger `rel|dE|`.
- **End-of-run assays:** 5-era equilibrium table (`2M` steps per era), **11-epoch (`1M`-spaced) time-shift competition matrix** (`T = 3,500`, 3 reps per pair, measuring `DIRECTIONAL+`, `COEXISTENCE`, and `REVERSAL!`), and **final causal knockouts** (`SELF` negative control, `REC` recurrent CPG knockout, `EYE` vision blinding, `BRN` extra hidden-neuron `h2+ = 0` knockout).

---

## Executive Summary (50 Million Simulated Steps)

Across **five completed 10M-step runs** (`3 × v6.9.1` + `2 × v6.9.3`, plus `1` logged `v6.9.3` early predator-wave extinction on `s702`), the engine exhibits **multi-basin Red-Queen dynamics** rather than a single dead equilibrium — and maintains **`rel|dE| = 2.4 × 10⁻¹⁶` to `1.4 × 10⁻¹⁵`** across `36M+` total births and `18.9M+` predation kills:

| Run | Engine | Seed / Init | Steps | Final `G` | `rel\|dE\|` | Unique Clades (`>=3%`) | Era 5 `NewSigs` | Era 5 `D_1M` | ADJ `Rev / Dir / Coex` | Headline Causal Knockout @ 10M | Dynamical Regime |
|---|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| **`s404`** | `v6.9.1` | De novo `404` | `10.0M` | `6,675` | `1.03e-15` | `69` | `+8` | `0.507` | `3 / 2 / 1` | **`REC = +1.328`** (`SELF=-0.024`) | Macro-stationary (`c≈5.5`) with relentless Red-Queen turnover |
| **`s505`** | `v6.9.1` | De novo `505` | `10.0M` | `7,650` | `2.58e-16` | `28` | `+11` | `0.266` | `1 / 2 / 2` | **`REC = +0.567`** (`SELF=+0.182`) | Deep `1G2M1A(2H)` reef attractor (`Age=50`) that re-awakened in Era 5 |
| **`cont645`** | `v6.9.1` | Resume `t=645k` | `+10.0M` (`10.65M`) | `8,357` | `2.42e-16` | **`104`** | **`+15`** | **`0.584`** | **`5 / 2 / 1`** | **`BRN = +0.784`** (`SELF=+0.004`, `n=80`) | High-complexity (`3H–11H`, `H=4.5`) open-ended arms race |
| **`s701`** | `v6.9.3` | De novo `701` | `10.0M` | `9,402` | `5.15e-16` | `45` | `+5` | `0.199` | `4 / 2 / 0` | **`REC = +0.520`** (`SELF=-0.163`) | Cap-free (`N≈640`) breathing-reef world (`Rf 3↔27%`, `Ob` predators) |
| **`s702`** | `v6.9.3` | De novo `702` | `1.503M` *(extinct)* | `1,320` | `2.14e-16` | `8` | — | — | `0 / 1 / 0` | `REC = +0.131` *(at 1M)* | Over-predation collapse during half-completed `1G → 2H` transition |
| **`s703`** | `v6.9.3` | De novo `703` | `10.0M` | **`10,265`** | `1.42e-15` | `74` | `+2` | `0.762` | `3 / 2 / 0` | **`EYE = +0.349`** (`SELF=+0.125`, `n=67`) | Cap-free de novo multi-organ radiation (`c=9.1, H=4.1, EYE 98%, BRN 98%, FIN 97%`) |

> **Key takeaways:**
> 1. **No static equilibrium in open-ocean or dynamic-reef regimes:** Every surviving 10M run generated new `>=3%` clades in Era 5 (`8M–10M`), exhibited genuine non-transitive time-shift **reversals** (`1/10` to `5/10` adjacent `1M` pairs), and even the deepest armored-reef quasi-equilibrium (`s505`, `NewSigs = 0` for 4M steps in Eras 2–3) spontaneously woke back up in Era 5 (`+11` new clades, `10M vs 9M = -0.368` reversal).
> 2. **Load-bearing cognition & vision survive 10M steps:** At `t = 10.645M`, `cont645` recorded **`s_brn_ko = +0.784`** (`n = 80`, `SELF = +0.004`) on its `H = 4.5` double-brained armored swimmers; at `t = 10.0M`, `s703` recorded **`s_eye_ko = +0.349`** (`n = 67`) on stereo-eyed, brained, finned swimmers evolved entirely de novo from `1G(0H)`.
> 3. **`v6.9.3` eliminates population-cap lock-in & concrete reefs:** Both surviving `v6.9.3` runs (`s701`, `s703`) stayed below the `1,440` hard cap at every single checkpoint across `10M` steps — including `s703` during predator-free Era 5 (`N = 1,330–1,397`) and `s701` inside the exact `1G2M1A(2H)` reef basin that previously pinned `s505` at `1,337`.

---

## 1. Direct A/B Validation of `v6.9.2 / v6.9.3`: `s505` vs `s701`

In `v6.9.1`, armored reef ecosystems could calcify into permanent `27%` concrete bunkers and pin population against the `1,440` hard cap, starving predators and suppressing turnover. `v6.9.2` (`bada973`) and `v6.9.3` (`3b96069`) introduced:
- Randomized `step_ecology` birth-slot scan order (`scan_rot`) so low slot indices never monopolize freed slots.
- Living-reef rebalance (`~3.5×` faster weathering, `100% → 35%` passive armor-death calcification, saturating crevice cover `2.65×` max, `2×` faster coral-cracking jaws).
- `1G`-neutral carrying-capacity scaling: kept `inflow_interval = 32` and `1G` upkeep sum identical (`0.052 + 0.011 = 0.063` → `0.038 + 0.025 = 0.063`) with Kleiber `M^0.82` allometry so adult multicellular biomass equilibrates naturally below `1,440` without starving the `1G` nursery.

Because `v6.9.3 s701` entered the **exact same `1G2M1A(2H)` armored-reef attractor** as `v6.9.1 s505`, Eras 3–5 provide a clean apples-to-apples test:

| Metric (Eras 3 / 4 / 5) | `v6.9.1 s505` | `v6.9.3 s701` | Observed Change |
|---|---:|---:|---|
| **Mean Population (`N`)** | `1,242.5 / 1,337.2 / 985.4` | **`663.1 / 606.9 / 661.7`** | **~2× lower; zero `1,440` cap lock-in** |
| **Predator Fraction (`Pr%`)** | `4.0% / 3.1% / 5.4%` | **`8.7% / 9.5% / 8.5%`** | **~2.3× healthier sustained predation** |
| **Reef Coverage (`Rf%`)** | Locked at `27–28%` | **Breathing `3% ↔ 27%`** | Active reef erosion & regrowth cycles |
| **Unique Clades (`>= 3%`)** | `28` (`0` new in Eras 2–3) | **`45`** (`NewSigs > 0` every era) | **`+61%` higher clade turnover** |
| **Max Dominant Reign (`Age`)** | `50 / 50` (never dethroned) | **`17`** (dethroned by finned `1G2M1A1F`) | Monoculture broken |
| **ADJ Time-Shift Reversals** | `1 / 10` | **`4 / 10`** (`+2/10` dir) | Persistent Red-Queen cycling |

---

## 2. Per-Run Deep Dives

### `cont645` (`v6.9.1`, Resume from `snap_t645k_slow_preds.emb`, `t = 645k → 10.645M`)
- **Totals:** `8,091,649` births (`893,650` recombinations), `4,550,062` predation kills, `41` shocks, `N ∈ [90..1440]`, `104` unique clades, `rel|dE| = 2.419e-16`.
- **Era Progression:**

| Era | `meanN` | `mean_c` | `mean_H` | `AH3+` | `Pr%` | `H_sh` | `D_prev` | `D_1M` | `NewSigs` | `MaxDomAge` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Era 1/5 | 1439.8 | 6.44 | 2.19 | 96.2% | 0.4% | 2.31 | 0.498 | 0.834 | 18 | 4 |
| Era 2/5 | 1218.9 | 7.33 | 3.08 | 96.7% | 3.1% | 2.73 | 0.626 | 0.788 | 22 | 2 |
| Era 3/5 | 822.3 | 8.74 | 4.41 | 95.7% | 8.5% | 2.61 | 0.730 | 0.932 | 30 | 2 |
| Era 4/5 | 673.8 | 7.26 | 4.12 | 95.2% | 8.0% | 2.04 | 0.461 | 0.693 | 13 | 8 |
| Era 5/5 | 547.8 | 8.07 | 4.24 | 94.8% | 8.8% | 2.06 | 0.426 | 0.584 | 15 | 11 |

- **Notable evolutionary phases:**
  - `t = 4.65M–5.85M`: Open-ocean cognitive/sensory explosion peaking at **`c = 11.0, H = 5.8, EYE = 96%, BRN = 100%, FIN = 93%`** (`2G3M2E2B3F(3H)`, `2G3M5E1B1F(3H)`).
  - `t = 6.05M–8.65M`: Armored-brain radiation (`2G3M1A1B(4H)`, `2G2M1A1B(3H)`) hunted by `7H–8H` multi-jawed armored sharks (`2G5M3J2A1B1T(8H)`, `2G3M4J1A1B(8H)`).
  - `t = 9.05M–10.65M`: Eyes resurged to `43%` (`2G2M3E1A1B(3H)`) alongside `16–20`-cell leviathans (`4G3M5J2A2B(11H)`, `4G3M3J3A4B3F(7H)`), finishing with double-brained `2G2M1A2B(3H)` (`23%`) hunted by zero-gut obligate brained armored carnivores `2M2J1A1B(3H)` (`Ob = 6%`).
- **Time-Shift & Knockouts:** `ADJ: dir=2/10, coex=1/10, rev=5/10` (`10.65M vs 9.65M = -0.742`, `10.65M vs 6.65M = -0.905`, `10.65M vs 8.65M = +0.350`). Final knockouts: `SELF = +0.004`, `REC = +0.162`, **`BRN = +0.784` (`n = 80`)**.

---

### `s703` (`v6.9.3`, De Novo `seed=703`, `t = 0 → 10M`)
- **Totals:** `6,360,901` births (`774,616` recombinations), `2,914,650` predation kills, `40` shocks, `N ∈ [17..1440]` (survived a near-extinction predator crash to `N = 17` and recovered), `74` unique clades, `G = 10,265`, `rel|dE| = 1.417e-15`.
- **Era Progression:**

| Era | `meanN` | `mean_c` | `mean_H` | `AH3+` | `Pr%` | `H_sh` | `D_prev` | `D_1M` | `NewSigs` | `MaxDomAge` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Era 1/5 | 257.4 | 1.84 | 2.08 | 0.2% | 0.0% | 1.10 | 0.343 | 0.407 | 15 | 10 |
| Era 2/5 | 446.7 | 5.81 | 2.35 | 75.6% | 11.9% | 1.73 | 0.673 | 0.988 | 25 | 3 |
| Era 3/5 | 825.3 | 10.28 | 5.89 | 94.4% | 5.6% | 1.67 | 0.526 | 0.866 | 15 | 5 |
| Era 4/5 | 488.4 | 8.38 | 4.01 | 92.1% | 13.1% | 2.00 | 0.645 | 0.880 | 16 | 6 |
| Era 5/5 | 1316.6 | 8.77 | 4.03 | 97.6% | 0.5% | 1.75 | 0.386 | 0.762 | 2 | 7 |

- **Notable evolutionary phases:**
  - `t = 0 → 2.0M`: Ciliary `1G1C` nursery broke out into `3G2M(2H)` swimmers at `t = 2.0M`, then `3H` armored swimmers + `5H` predators (`2G2M3J(5H)`) by `2.8M`.
  - `t = 4.0M → 6.2M`: Full de novo multi-organ radiation peaking at **`c = 11.3, H = 6.3, EYE = 100%, BRN = 100%, FIN = 98%`** (`2G3M2E2B1F(3H)` + `2G3M2E2J2B1F(5H)`).
  - `t = 6.4M → 8.4M`: Predators surged to **`Pr = 34%`** (`2G3M1J1F(4H)`, `2G2M3J1A1B(6H)`), crashing `N` from `1,233 → 209` and driving rapid clade cycling (`D_1M = 0.91–1.00`).
  - `t = 8.6M → 10.0M`: Re-radiated into stereo-eyed, brained, finned `3H` swimmers (`2G3M2E1B1F(3H): 70%`, `3G2M2E1B1F(3H): 13%`) equilibrating naturally at **`N = 1,330–1,397 < 1,440`** even with `Pr = 0%`.
- **Time-Shift & Knockouts:** `ADJ: dir=2/10, coex=0/10, rev=3/10` (`10M vs 0k = +1.246`, `10M vs 2M = +0.836`, `10M vs 8M = -0.350`). Final knockouts: `SELF = +0.125`, `REC = +0.063`, **`EYE = +0.349` (`n = 67`)**, `BRN = +0.079` (`n = 63`).

---

### `s404` (`v6.9.1`, De Novo `seed=404`, `t = 0 → 10M`)
- **Totals:** `6,460,559` births, `3,622,182` kills, `41` shocks, `N ∈ [182..1440]`, `69` unique clades, `G = 6,675`, `rel|dE| = 1.034e-15`.
- **Dynamics:** Remarkably stationary macro-statistics (`meanN ≈ 602–789`, `mean_c ≈ 5.43–5.57`, `Pr ≈ 4.8–7.4%`) masking continuous micro-evolutionary turnover (`D_1M = 0.484–0.607`, `+20` brand-new clades across Eras 4–5). Finished at `1G2M2A(2H): 51%` + finned `1G2M2A1F(2H): 26%` + armored `2G2M3J3A(2H)` predators.
- **Time-Shift & Knockouts:** `ADJ: dir=2/10, coex=1/10, rev=3/10` (`10M vs 6M = -0.696` reversal, `10M vs 0k = +0.463`). Final knockouts: `SELF = -0.024`, **`REC = +1.328`**.

---

### `s505` (`v6.9.1`, De Novo `seed=505`, `t = 0 → 10M`)
- **Totals:** `8,741,216` births, `4,106,762` kills, `38` shocks, `N ∈ [208..1440]`, `28` unique clades, `G = 7,650`, `rel|dE| = 2.581e-16`.
- **Dynamics:** Entered a deep `1G2M1A(2H)` armored-reef basin (`Age = 50/50`, `NewSigs = 0` throughout Eras 2–3 with `meanN = 1,243–1,378`), then spontaneously destabilized in Era 5 (`+11` new clades, `meanN` dropping to `985`, `TOX` and `FIN` re-emerging, and a `10M vs 9M = -0.368` time-shift reversal).
- **Time-Shift & Knockouts:** `ADJ: dir=2/10, coex=2/10, rev=1/10`. Final knockouts: `SELF = +0.182`, **`REC = +0.567`**.

---

### `s701` (`v6.9.3`, De Novo `seed=701`, `t = 0 → 10M`)
- **Totals:** `6,533,111` births, `3,694,493` kills, `41` shocks, `N ∈ [82..1440]`, `45` unique clades, `G = 9,402`, `rel|dE| = 5.152e-16`.
- **Dynamics:** Broke out of `1G/1G1C` at `t = 3.4M` straight into `1G2M1A(2H)` armored swimmers + `2M1J1A(2H)` pure zero-gut obligate predators. Under `v6.9.3` physics, `meanN` held at `607–663` (zero cap lock-in), `Rf` breathed between `3%` and `27%`, finned grazers (`1G2M1A1F(2H)`) temporarily dethroned `1G2M1A(2H)` at `t = 6.6M` (`FIN = 70%`), and triple-jawed finned venomous hunters (`1G2M3J1F1T(2H)`) emerged at `t = 10M`.
- **Time-Shift & Knockouts:** `ADJ: dir=2/10, coex=0/10, rev=4/10` (`10M vs 9M = +0.402`, `9M vs 8M = -0.755`, `10M vs 4M = -0.457`). Final knockouts: `SELF = -0.163`, **`REC = +0.520`**.

---

### `s702` (`v6.9.3`, De Novo `seed=702`, Extinct at `t = 1.503M`)
- **Outcome:** Reached `3G1M1F(2H)` / `2G2M1F(2H)` swimmers at `t = 1.0M` while `1G(0H)` still held `63–66%` of the population; an aggressive `4H` twin-jawed predator wave (`2G2M2J1F(4H)`) wiped out the mixed population at `t = 1.503M` (`rel|dE| = 2.144e-16`). Included for full multi-seed transparency (`2/3` de novo `v6.9.3` runs survived all `10M` steps; `5/6` total runs across `v6.9.1 + v6.9.3`).

---

## Reproducing a 10M-Step Run

```sh
/Library/Developer/CommandLineTools/usr/bin/clang -O3 -std=c11 -Wall -Wextra \
  src/bench_long.c src/world.c -o bench_long -lm

# De novo 10M-step run (checkpoint every 200k, snapshot every 2M):
./bench_long 703 10000000 200000 snaps_s703 -

# Resume +10M steps from any saved .emb snapshot:
./bench_long 0 10000000 200000 snaps_cont snapshots/snap_t645k_slow_preds.emb
```
