# DESIGN: `embodied-alife` — Compositional Embodied + CTRNN Physics World

**Goal:** A fast, visually rich, strictly energy-conserving 2D physics world of **multicellular spring-cell creatures controlled by evovable continuous-time recurrent neural networks (CTRNNs)**, engineered so every switch and evolutionary-exhaustion metric from the Lattice Metabolic World (**LMW**, `~/DESIGN_cheap_universe.md`) ports 1-to-1.

---

## 1. Architecture Overview (Option 1+ — Modular Body-Graph + Bilateral Symmetry + CTRNN)

Why this architecture:
1. **Zero endless tuning / forgiving fitness landscape:** Adding a sensor, thickening an armor plate, or mutating a synapse almost always produces a viable creature — unlike monolithic developmental GRNs where small mutations break morphogenesis.
2. **Compositional expressivity:** Bodies are spring-bonded graphs of differentiated cells (`GUT`, `MUSCLE`, `EYE`, `JAW`, `ARMOR`, `BRAIN`) with a **bilateral `mirror` flag** and **segment duplication** mutations, allowing paired fins, stereo eyes, pincer jaws, armored shells, and segmented swimmers to emerge in single mutations.
3. **Unmistakable, watchable behavior:** Stereo chemical/vision sensors feed into a recurrent CTRNN (autonomous central pattern generators + short-term memory) driving real physical angular-hinge & contractile muscles, jaw biting, and signaling.
4. **Exact 1-to-1 LMW switch parity:** Every LMW factor (`A2, A3, B1, B2, B3, C1, C2, C3, X1`, ecology ladder `E0/E0m/E1/E2`, deletion-immune zero-cost `MARK` neutral baseline, and establishment-dated structural `T_ex`) is an explicit independent switch.

---

## 2. Physical World & Conserved Energy Chemistry (`C3`)

### 2.1 Continuous Torus + Coarse Chemical Grid
- **Space:** Continuous 2D torus $[0, W) \times [0, W)$ (default $W = 640$, scalable for `C2`).
- **Chemical Grid:** $G \times G$ cells (default $G = 64$, cell width $10$ units) storing **exact integer molecule counts** $C[k, gx, gy] \in \mathbb{Z}_{\ge 0}$ for $K = 8$ chemical species with strictly decreasing potentials:
  $$g_k = (14, 12, 10, 8, 6, 4, 2, 0), \qquad k = 6 \text{ (detritus)}, \quad k = 7 \text{ (inert)}.$$
- **Exact Integer Diffusion (zero trapped residue):** Each grid cell sends $\lfloor C / 2^s \rfloor$ (`s = 3`) to each of its 4 neighbors, plus distributes the integer remainder $C \bmod 2^s$ stochastically (1 molecule each to random neighbors). Outflow $\lfloor C \delta \rfloor$ goes to `Sink`. Exact conservation holds at every step.

### 2.2 Rate–Yield Metabolic Chemistry (Fixes the LMW `ENZ(0 → 7)` Trap!)
Each `GUT` cell expresses an enzyme `ENZ(a → b, rate)` ($g_a > g_b$, unless exploit `X1` is ON).
Let $\Delta = b - a \ge 1$. To prevent a single enzyme `0 → 7` from monopolizing all 14 quanta and starving cross-feeders (`B3`), every reaction obeys a thermodynamic **rate–yield trade-off**:
- Captured energy per molecule:
  $$e_{\text{cap}}(a \to b) = \begin{cases} g_a - g_b = 2 & \Delta = 1 \text{ (100\% yield)} \\ 3 & \Delta = 2 \text{ (75\% yield, 1 quantum to Heat)} \\ 3 & \Delta \ge 3 \text{ (excess }(g_a - g_b - 3)\text{ to Heat)} \end{cases}$$
- Reaction product goes to $C[b, gx, gy]$ when `B3` is ON (enabling multi-step cross-feeding `0 → 1 → 2 → ... → 7`), or to `Sink` when `B3` is OFF.
- **Exploit `X1` ("uphill bug"):** When enabled, `ENZ` ignores $g_a > g_b$ and gains $|g_a - g_b|$ quanta (logged strictly in ledger `X`).

### 2.3 Exact Energy Ledger (`C3` Invariant)
Every cell in a body has an explicit structural biomass energy $E_{\text{build}}$ (`12` quanta/cell). At every step:
$$\sum_{k,x,y} g_k C[k,x,y] + \sum_{p} \left( E_p + n_{\text{cells}}(p) E_{\text{build}} \right) + H + S - I - R - X = \text{const}$$
Asserted to exact integer/double precision (`< 1e-6`) on every log step:
- Inflow patches add $\rho$ molecules of $k=0$ (or alternating $k=0/1$ in `E0m`) $\Rightarrow I \mathrel{+}= \rho g_k$.
- Maintenance, muscle actuation work, jaw activation, and genome copy cost $\Rightarrow H$.
- Death returns $\lfloor (E_p + n_{\text{cells}} E_{\text{build}}) / g_6 \rfloor$ detritus molecules to $C[6]$ (if `B3` ON, else `S`), remainder $\Rightarrow H$.

---

## 3. Embodied Spring-Cell Physics & Locomotion

### 3.1 Cell Roles (6 Differentiated Types)
| Type | Physical Role | Maintenance | Special Mechanics |
| :--- | :--- | :---: | :--- |
| **`GUT`** | Chemical digestion (`ENZ(a→b, r)`) | Low | Converts local $C[a] \to C[b]$ into organism energy $E_p$ |
| **`MUSCLE`** | Locomotion & articulation | Med | Drives attached bond contraction + angular hinge torque (plus weak ciliary drift for 1–2 cell pioneers); work costs energy $\to H$ |
| **`EYE`** | Stereo vision & chemotaxis | Low | Casts forward proximity/color ray ($r_{\text{vis}} = 75$) + measures local chemical gradient |
| **`JAW`** | Contact predation (`B1`) | Med | When `u_jaw > 0` and touching a foreign cell ($d < r_i + r_j$), transfers energy/biomass with efficiency $\eta = 0.70$ (rest to detritus + heat) |
| **`ARMOR`** | Physical shield | Med | High stiffness; attenuates incoming `JAW` bite damage by $1/(1 + 4 h_{\text{armor}})$ and reflects recoil cost onto attacker |
| **`BRAIN`** | Neural capacity | Low | Unlocks additional recurrent hidden neurons (`+2` per `BRAIN` cell when `A2` is ON) |

### 3.2 Real Anisotropic Fluid Swimming (Newton's 3rd Law)
- Every cell $i$ has position $\mathbf{x}_i$, velocity $\mathbf{v}_i$, radius $r_i = 4.0$, mass $m_i$.
- **Soft-sphere collision:** Spatial hash grid ($O(N_{\text{cells}})$) resolves overlaps with Hertzian repulsion $\mathbf{F}_{\text{rep}} = k_{\text{rep}} (r_i + r_j - d) \hat{\mathbf{n}}_{ij}$.
- **Spring-damper bonds:** Maintain rest length $L_{ij}(t) = L_0 (1 + 0.28 u_{\text{stretch}})$ with velocity damping.
- **Angular hinge muscles (zero net force / zero net torque):** On any bonded triplet $(a - b - c)$ where $b$ is a `MUSCLE` cell, the CTRNN output $u_b \in [-1, 1]$ sets target hinge angle $\theta_{\text{target}} = \theta_0 + 0.85\, u_b$, applying equal-and-opposite bending torques to $a, b, c$.
- **Anisotropic viscous drag (Resistive Force Theory):** On each bond $(i, j)$ with unit tangent $\hat{\mathbf{t}}$ and normal $\hat{\mathbf{n}}$, perpendicular drag is $3\times$ parallel drag ($\gamma_\perp = 3.0 \gamma_\parallel$). Thus a phase-lagged traveling wave down a 3–5 cell body or paired mirror fins **physically propels and steers the organism forward through the fluid**.

---

## 4. Genome, Bilateral Symmetry, CTRNN & Mutations

### 4.1 Modular Body-Graph Genome
- List of `n_nodes <= N_MAX` (default 12, expandable to 24 when `A2` is ON) blueprint nodes:
  `(parent_node, attach_angle, rest_len, cell_type, param_a, param_b, mirror_flag)`.
- When `mirror_flag = 1` on a non-spine node (`attach_angle != 0, π`), development automatically spawns a symmetric twin at `-attach_angle` with mirrored sensor/actuator wiring — enabling paired stereo eyes, symmetric pectoral fins, and pincer jaws in one mutation!
- Organisms start from a 1-cell zygote (or minimal founder) and **physically grow** their remaining body-graph cells as they accumulate $E_{\text{build}}$ energy, reproducing once mature and $E_p \ge \theta_{\text{rep}}$.
- **Surface Tag:** 8-bit heritable color/signature `surface_tag` sensed by foreign `EYE` cells (enabling kin recognition, predator avoidance, and mimicry).
- **Neutral Control Bank (`MARK`):** 4 fixed, **zero-cost, deletion-immune** integer/float neutral markers mutated identically to expressed parameters (primary within-run baseline for `T_ex`).

### 4.2 Continuous-Time Recurrent Neural Network (CTRNN)
- **9 embodied sensory inputs:** `(chemo_L, chemo_R, prox_L, prox_R, tag_match_L, tag_match_R, energy_norm, pain_touch, bias=1)`.
- **`H` recurrent hidden neurons** (`H = 6`, up to `16` with `BRAIN` cells when `A2` ON):
  $$\tau_i \frac{dh_i}{dt} = -h_i + \tanh\!\left(\sum_j W^{\text{in}}_{ij} s_j + \sum_k W^{\text{rec}}_{ik} h_k + b_i\right)$$
  Evovable time constants $\tau_i \in [0.4, 8.0]$ make autonomous swimming oscillators (CPGs) and short-term pursuit/escape memory effortless to evolve.
- **Actuator outputs:** `(muscle_drive[0..M-1], jaw_bite, turn_bias)` mapped from hidden state via `W_out`.

### 4.3 Exact LMW Switch Mapping
| LMW Switch | Embodied World Equivalent |
| :--- | :--- |
| **`A2` (Fixed vs. Expandable)** | Fixed body graph & hidden count vs. add/dup/delete cells, mirror limbs, enzymes, and hidden neurons |
| **`A3` (Entanglement / Pleiotropy)** | `eps = 0`: independent modular body & CTRNN weights; `eps > 0`: local/shared developmental coupling between body params & synapse weights |
| **`B1` (Predation)** | `JAW` contact biting disabled vs. enabled (with physical `ARMOR` geometry defense) |
| **`B2` (Depletable fields)** | Clamped chemical grid (difference logged to `R`) vs. depletable chemical grid |
| **`B3` (Cross-feeding / waste)** | Reaction products & corpses routed to `Sink` vs. released into chemical grid |
| **`C1` (`μ`, `h`)** | Per-birth mutation rate `μ` and contact horizontal gene transfer probability `h` |
| **`C2` (Scale)** | World size $W$ and carrying capacity |
| **`C3` (Ledger)** | Exact asserted energy conservation invariant |
| **`X1` (Exploit)** | Uphill enzymatic loop toggle (logged in `X`) |
| **`E0 / E0m / E1 / E2`** | Clamped static / clamped moving patches / depletable + cross-feeding / depletable + cross-feeding + predation |
| **`T_ex` Activity** | Establishment-dated (`abundance >= 0.05`) structural components (body-graph topology hash, metabolic edge set, trophic role) vs. `MARK` 95% band |
