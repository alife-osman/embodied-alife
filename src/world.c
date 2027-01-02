#include "world.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

const int64_t CHEM_POT[CHEM_K] = { 14, 12, 10, 8, 6, 4, 2, 0 };

static inline float clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline uint32_t xorshift32(unsigned int *s) {
    uint32_t x = *s;
    if (x == 0) x = 2463534242u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float rand01(unsigned int *s) {
    return (float)(xorshift32(s) & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

static float randn(unsigned int *s) {
    float u1 = rand01(s) + 1e-7f;
    float u2 = rand01(s);
    return sqrtf(-2.0f * logf(u1)) * cosf(6.28318530718f * u2);
}

static inline float wrap_pos(float x, float W) {
    while (x < 0.0f) x += W;
    while (x >= W)   x -= W;
    return x;
}

static inline float wrap_delta(float d, float W) {
    float half = 0.5f * W;
    if (d >  half) d -= W;
    if (d < -half) d += W;
    return d;
}

static inline uint64_t splitmix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

// =========================================================================
// Genome Hashes & Presets
// =========================================================================
void genome_compute_hashes(Genome *g) {
    uint64_t bh = 0x517cc1b727220a95ULL ^ (uint64_t)g->n_nodes;
    uint64_t mh = 0x2545f4914f6cdd1dULL;
    for (int i = 0; i < g->n_nodes; i++) {
        const BlueprintNode *n = &g->nodes[i];
        int abin = (int)lroundf((n->angle + 3.14159f) * 2.5f) & 15;
        uint64_t token = ((uint64_t)(n->parent + 2) << 16) | ((uint64_t)n->type << 12) |
                         ((uint64_t)n->mirror << 10) | ((uint64_t)abin << 4);
        bh = splitmix64(bh ^ token);
        if (n->type == CELL_GUT) {
            uint64_t edge = ((uint64_t)n->param_a << 8) | (uint64_t)n->param_b;
            mh ^= splitmix64(edge + 0x1000ULL);
        }
    }
    g->body_hash = bh;
    g->met_hash  = mh;
}

WorldConfig world_default_config(EcologyMode eco, unsigned int seed) {
    WorldConfig c;
    memset(&c, 0, sizeof(c));
    c.W = 640.0f;
    c.grid_n = 64;
    c.dt = 0.12f;
    c.max_orgs = 360;

    c.sw_A2_expandable = true;
    c.sw_A3_pleiotropy = 0.0f;
    c.sw_B1_predation  = (eco == ECO_E2);
    c.sw_B2_depletable = (eco >= ECO_E1);
    c.sw_B3_crossfeed  = (eco >= ECO_E1);
    c.sw_C1_mu         = 0.06f;
    c.sw_C1_h_mix      = 0.0f;
    c.sw_X1_exploit    = false;
    c.moving_patches   = (eco == ECO_E0M);
    c.seasonal_blooms  = (eco >= ECO_E1);
    c.sw_radial_seg    = true;
    c.sw_alloc_alpha   = 1.40f;
    c.sw_inflow_mode   = 0;
    c.sw_gated_eyes    = true;
    c.sw_niche_struct  = true;
    c.sw_v5_flags      = V5_RECOMB | V5_BIOMES | V5_TOXIN | V5_SHOCKS | V6_PURE_RFT;

    c.inflow_rho       = 1;
    c.inflow_interval  = (eco >= ECO_E1) ? 32 : 44;
    c.e_build          = 12.0f;
    c.pred_eff         = 0.70f;
    c.maint_base       = 0.050f; // Exact 1G sum (0.050 + 0.013 = 0.063) keeps 1G->1G1M(+24%) Cambrian breakout <200k,
    c.maint_cell       = 0.013f; // while active hinge ATP work below keeps adult carrying capacity cleanly below MAX_ORGS=1440!
    c.copy_cost        = 1.5f;
    c.max_age          = 3600;
    c.seed             = seed ? seed : 20261221u;
    return c;
}

WorldConfig world_config_scaled(EcologyMode eco, int scale, unsigned int seed) {
    WorldConfig c = world_default_config(eco, seed);
    if (scale >= 2) {
        // 2x linear = 4x area (1280x1280, 16 orbiting islands, 4x population) + 3x lower mu (smooth selection, high N*mu!)
        c.W        = 1280.0f;
        c.grid_n   = 128;
        c.max_orgs = 1440;
        c.sw_C1_mu = 0.02f;
    }
    return c;
}

static void init_oscillator_ctrnn(Genome *g, unsigned int *rng) {
    g->n_hidden = 4;
    memset(g->w_in, 0, sizeof(g->w_in));
    memset(g->w_rec, 0, sizeof(g->w_rec));
    memset(g->bias, 0, sizeof(g->bias));
    memset(g->w_out, 0, sizeof(g->w_out));
    memset(g->b_out, 0, sizeof(g->b_out));
    for (int i = 0; i < MAX_HIDDEN; i++) g->tau[i] = 1.6f;

    // 2-neuron sinusoidal Hopf CPG oscillator on hidden units (0, 1): h[0] leads h[1] by +90 deg -> head-to-tail (+x) RFT swimming wave!
    g->tau[0] = 0.92f; g->tau[1] = 0.92f;
    g->w_rec[0][0] =  1.45f; g->w_rec[0][1] = -2.35f;
    g->w_rec[1][0] =  2.35f; g->w_rec[1][1] =  1.45f;
    // Hidden 2: Stereo EYE wisp-vision steering neuron (opponent sens[4] = tag_L - tag_R -> steer toward blooming wisps!)
    g->tau[2] = 0.8f;
    g->w_in[2][4] =  2.8f; // tag_L - tag_R
    g->w_in[2][5] =  0.0f;
    // Hidden 3: obstacle/prey proximity neuron (opponent sens[2] = prox_L - prox_R)
    g->tau[3] = 0.8f;
    g->w_in[3][2] =  1.8f; // prox_L - prox_R
    g->w_in[3][3] =  0.0f;

    // Out 0 & Out 1: phase-lagged tail/fin hinges + steering bias from hidden 2 (negative bias turns LEFT toward food!)
    g->w_out[0][0] =  1.40f; g->w_out[0][2] = -0.85f;
    g->w_out[1][1] =  1.40f; g->w_out[1][2] = -0.60f;
    // Out 2: pectoral fin / secondary muscle
    g->w_out[2][0] = -0.80f; g->w_out[2][1] =  0.80f;
    // Out 3: jaw bite gate (fires when close to foreign org!)
    g->w_out[3][2] =  0.0f;  g->w_out[3][3] =  0.0f;
    g->b_out[3]    = -0.5f;

    if (rng) {
        for (int i = 0; i < 4; i++) g->bias[i] += 0.05f * randn(rng);
    }
    for (int m = 0; m < N_MARKS; m++) g->marks[m] = 0.0f;
}

// Minimal 1-cell primordial protocell: [1 GUT (0->1)] + tiny 2-neuron CTRNN (H=2); CELL_BRAIN adds +2 zero-init neurons!
Genome genome_founder_protocell(unsigned int *rng) {
    Genome g;
    memset(&g, 0, sizeof(g));
    g.n_nodes = 1;
    g.nodes[0] = (BlueprintNode){ -1, CELL_GUT, 0, 0, 1, 0.0f, 9.0f };
    g.n_hidden = 2;
    for (int i = 0; i < MAX_HIDDEN; i++) g.tau[i] = 1.2f;
    if (rng) {
        for (int i = 0; i < 2; i++) {
            g.bias[i] = 0.25f * randn(rng);
            for (int j = 0; j < MAX_SENS; j++) {
                // Keep eye channels (2..5) cleanly zero until CELL_EYE evolves!
                g.w_in[i][j] = (j >= 2 && j <= 5) ? 0.0f : (0.20f * randn(rng));
            }
            for (int k = 0; k < 2; k++) g.w_rec[i][k] = 0.20f * randn(rng);
        }
        for (int o = 0; o < MAX_OUTS; o++) {
            g.b_out[o] = 0.20f * randn(rng);
            for (int i = 0; i < 2; i++) g.w_out[o][i] = 0.25f * randn(rng);
        }
        g.b_out[5] += 0.9f; // Mild default myogenic excitability (evolution can dial up or silence to -1!)
    }
    g.surface_tag = 0x2Au;
    g.theta_rep   = 85.0f;
    genome_compute_hashes(&g);
    return g;
}

// 4-segment tadpole/fish grazer: [GUT(root) -> MUSCLE(hinge0) -> MUSCLE(hinge1) -> GUT(tail) + paired EYE + forehead BRAIN]
// Spine grows first so larvae swim immediately before developing stereo eyes & head ganglion!
Genome genome_founder_swimmer(unsigned int *rng) {
    Genome g;
    memset(&g, 0, sizeof(g));
    g.n_nodes = 6;
    // Node 0: root metabolic head (ENZ 0 -> 1, 100% thermodynamic yield!)
    g.nodes[0] = (BlueprintNode){ -1, CELL_GUT,    0, 0, 1,  0.0f,     9.0f };
    // Node 1: mid-body MUSCLE (hinge 0) directly behind head (pi)
    g.nodes[1] = (BlueprintNode){  0, CELL_MUSCLE, 0, 0, 1,  3.14159f, 9.0f };
    // Node 2: rear MUSCLE (hinge 1) behind node 1
    g.nodes[2] = (BlueprintNode){  1, CELL_MUSCLE, 0, 1, 1,  0.0f,     9.0f };
    // Node 3: tail fin / secondary GUT (ENZ 0 -> 1 pure primary grazer so alpha=2 allocation is 100% specialized!)
    g.nodes[3] = (BlueprintNode){  2, CELL_GUT,    0, 0, 1,  0.0f,     9.0f };
    // Node 4: bilateral stereo EYES at +-0.76 rad on front of head!
    g.nodes[4] = (BlueprintNode){  0, CELL_EYE,    1, 0, 75, 0.76f,    8.8f };
    // Node 5: compact head BRAIN ganglion tucked cleanly between eyes (unlocks H=4!)
    g.nodes[5] = (BlueprintNode){  0, CELL_BRAIN,  0, 0, 0,  0.0f,     8.6f };

    init_oscillator_ctrnn(&g, rng);
    g.surface_tag = 0x2Au; // Emerald/teal herbivore tag
    g.theta_rep   = 115.0f;
    genome_compute_hashes(&g);
    return g;
}

// Armed hunter: [GUT(root) -> MUSCLE -> MUSCLE -> ARMOR + head BRAIN -> front JAW + stereo EYE]
Genome genome_founder_predator(unsigned int *rng) {
    Genome g;
    memset(&g, 0, sizeof(g));
    g.n_nodes = 7;
    g.nodes[0] = (BlueprintNode){ -1, CELL_GUT,    0, 6, 7,  0.0f,     9.0f }; // digests detritus too
    g.nodes[1] = (BlueprintNode){  0, CELL_MUSCLE, 0, 0, 1,  3.14159f, 9.0f };
    g.nodes[2] = (BlueprintNode){  1, CELL_MUSCLE, 0, 1, 1,  0.0f,     9.0f };
    g.nodes[3] = (BlueprintNode){  2, CELL_GUT,    0, 6, 7,  0.0f,     9.0f }; // streamlined tail (digests carrion!)
    g.nodes[4] = (BlueprintNode){  0, CELL_JAW,    0, 0x2Au, 4, 0.0f,  8.6f }; // structural forward specialist jaw right on root!
    g.nodes[5] = (BlueprintNode){  0, CELL_BRAIN,  0, 0, 0,  1.57f,    8.0f }; // compact dorsal head ganglion (unlocks H=4!)
    g.nodes[6] = (BlueprintNode){  0, CELL_EYE,    1, 0, 90, 0.68f,    8.8f }; // wide stereo eyes

    init_oscillator_ctrnn(&g, rng);
    // Steer toward opponent proximity/foreign rays (chase!) and snap jaw when close (sens[3] = prox_L + prox_R)!
    g.w_in[2][2] =  2.8f; g.w_in[2][3] =  0.0f; // steer toward closest organism (prox_L - prox_R)
    g.w_in[2][4] =  0.0f; g.w_in[2][5] =  0.0f; // chase prey, not nutrient wisps!
    g.w_in[3][2] =  0.0f; g.w_in[3][3] =  3.2f; // total proximity (prox_L + prox_R) excites hidden 3!
    g.w_out[3][3] = 3.5f; g.b_out[3]   = -0.4f; // snap jaw when prey is close (saves clamping E while cruising!)
    g.surface_tag = 0xD5u; // Crimson predator tag
    g.theta_rep   = 130.0f;
    genome_compute_hashes(&g);
    return g;
}

// =========================================================================
// Cell Pool & Body Construction
// =========================================================================
static int alloc_cell(World *w) {
    if (w->n_free_cells <= 0) return -1;
    int idx = w->cell_slot_free[--w->n_free_cells];
    memset(&w->cells[idx], 0, sizeof(PhysCell));
    w->cells[idx].org_idx = -1;
    return idx;
}

static void free_cell(World *w, int idx) {
    if (idx < 0 || idx >= w->max_cells) return;
    w->cells[idx].org_idx = -1;
    w->cell_slot_free[w->n_free_cells++] = idx;
}

// Count total cells expanded with bilateral mirrors (1) and optional radial rings (3 or 4)
static int blueprint_total_cells(const Genome *g) {
    int count = 0;
    for (int i = 0; i < g->n_nodes; i++) {
        const BlueprintNode *n = &g->nodes[i];
        if (n->parent >= 0 && n->mirror >= 3) count += n->mirror;
        else if (n->parent >= 0 && n->mirror == 1 && fabsf(sinf(n->angle)) > 0.15f) count += 2;
        else count += 1;
        if (count >= MAX_BODY_CELLS) return MAX_BODY_CELLS;
    }
    return count;
}

static inline double cell_type_mass_val(int8_t type, uint8_t param_a) {
    if (type == CELL_ARMOR) {
        int pa = (param_a < 1) ? 3 : (param_a > 6 ? 6 : (int)param_a);
        return 0.92 + 0.11 * (double)pa; // Calcified dermal carapace (1.03 thin .. 1.58 heavy -> honest Turtle vs Gazelle!)
    }
    if (type == CELL_FIN) {
        int sp = (param_a < 1) ? 4 : (param_a > 8 ? 8 : (int)param_a);
        return 0.22 + 0.025 * (double)sp; // Streamlined cartilage & membrane fin (0.245 .. 0.42, CFL-clean dt/2!)
    }
    if (type == CELL_EYE)   return 0.08;
    if (type == CELL_BRAIN) return 0.08;
    if (type == CELL_TOXIN) return 0.30;
    if (type == CELL_CILIA) return 0.65;
    return 1.0;
}

static inline double org_struct_energy(const World *w, const Organism *o) {
    double s = 0.0;
    for (int k = 0; k < o->n_cells; k++) {
        s += (double)w->cfg.e_build * (double)w->cells[o->cell_ids[k]].mass;
    }
    return s;
}

// Add the next ungrown blueprint cell(s) to organism body, wiring bonds & hinges!
static bool org_grow_next_cell(World *w, int oi, bool free_growth) {
    Organism *o = &w->orgs[oi];
    if (o->n_cells >= o->target_cells || o->n_cells >= MAX_BODY_CELLS) return false;

    // Find which (bp_idx, side) pair to grow next (side: 0=spine, +1/-1=bilateral, 2..5=radial spokes)
    int cur = 0;
    int want_bp = -1, want_side = 0;
    for (int i = 0; i < o->g.n_nodes; i++) {
        const BlueprintNode *n = &o->g.nodes[i];
        if (n->parent >= 0 && n->mirror >= 3) {
            for (int s = 0; s < n->mirror; s++) {
                if (cur == o->n_cells) { want_bp = i; want_side = 2 + s; break; }
                cur++;
            }
            if (want_bp >= 0) break;
        } else {
            bool has_mir = (n->parent >= 0 && n->mirror == 1 && fabsf(sinf(n->angle)) > 0.15f);
            if (cur == o->n_cells) { want_bp = i; want_side = has_mir ? 1 : 0; break; }
            cur++;
            if (has_mir) {
                if (cur == o->n_cells) { want_bp = i; want_side = -1; break; }
                cur++;
            }
        }
    }
    if (want_bp < 0) return false;
    const BlueprintNode *bn = &o->g.nodes[want_bp];
    double build_e = (double)w->cfg.e_build * cell_type_mass_val(bn->type, bn->param_a);
    if (!free_growth && o->E < build_e + 4.0) return false;

    int cid = alloc_cell(w);
    if (cid < 0) return false;

    PhysCell *c = &w->cells[cid];
    c->org_idx = oi;
    c->bp_idx  = want_bp;
    c->side    = (int8_t)want_side;
    c->type    = bn->type;
    c->param_a = bn->param_a;
    c->param_b = bn->param_b;
    if (bn->type == CELL_FIN) {
        c->radius = 2.2f; // Thin hydrofoil membrane (span controls hydrodynamic drag, NOT solid boulder snowplowing!)
    } else {
        c->radius = (bn->type == CELL_ARMOR) ? 4.4f
                  : (bn->type == CELL_EYE)   ? 2.4f
                  : (bn->type == CELL_BRAIN) ? 2.8f
                  : (bn->type == CELL_TOXIN) ? 2.8f
                  : (bn->type == CELL_CILIA) ? 3.4f : 4.0f;
    }
    c->mass    = (float)cell_type_mass_val(bn->type, bn->param_a);

    int local_idx = o->n_cells;
    o->cell_ids[o->n_cells++] = cid;

    if (local_idx == 0) {
        // Root placed by caller
    } else {
        // Find parent local cell (matching side if parent was mirrored, else center, else first matching parent bp_idx)
        int p_local = -1;
        for (int k = 0; k < local_idx; k++) {
            PhysCell *pc = &w->cells[o->cell_ids[k]];
            if (pc->bp_idx == bn->parent && (pc->side == want_side || pc->side == 0)) {
                p_local = k; break;
            }
        }
        if (p_local < 0) {
            for (int k = 0; k < local_idx; k++) {
                if (w->cells[o->cell_ids[k]].bp_idx == bn->parent) { p_local = k; break; }
            }
        }
        if (p_local < 0) p_local = 0;
        PhysCell *pcell = &w->cells[o->cell_ids[p_local]];
        // Compute parent local orientation vector
        float p_ang = o->heading;
        if (p_local > 0) {
            // Find parent's own bond to orient spine smoothly backward
            for (int bi = 0; bi < o->n_bonds; bi++) {
                if (o->bonds[bi].b == p_local) {
                    PhysCell *gp = &w->cells[o->cell_ids[o->bonds[bi].a]];
                    float ddx = wrap_delta(pcell->x - gp->x, w->cfg.W);
                    float ddy = wrap_delta(pcell->y - gp->y, w->cfg.W);
                    if (ddx*ddx + ddy*ddy > 1e-4f) p_ang = atan2f(ddy, ddx);
                    break;
                }
            }
        }
        float a_off;
        if (want_side >= 2 && bn->mirror >= 3) {
            a_off = bn->angle + (float)(want_side - 2) * (6.2831853f / (float)bn->mirror);
        } else {
            a_off = (want_side < 0) ? -bn->angle : bn->angle;
        }
        float dir = p_ang + a_off;
        float rlen = (bn->type == CELL_EYE || bn->type == CELL_BRAIN || bn->type == CELL_TOXIN)
                   ? clampf(bn->rest_len, 7.2f, 9.2f) : clampf(bn->rest_len, 8.6f, 11.5f);
        c->x = wrap_pos(pcell->x + cosf(dir) * rlen, w->cfg.W);
        c->y = wrap_pos(pcell->y + sinf(dir) * rlen, w->cfg.W);
        c->vx = pcell->vx; c->vy = pcell->vy;

        if (o->n_bonds < MAX_BONDS) {
            int mout = (bn->type == CELL_MUSCLE) ? (bn->param_a % MAX_OUTS) : -1;
            float bk = (bn->type == CELL_FIN) ? 8.5f
                     : (bn->type == CELL_BRAIN || bn->type == CELL_EYE) ? 5.0f
                     : ((want_side == 0) ? 16.0f : 9.0f);
            o->bonds[o->n_bonds++] = (Bond){ p_local, local_idx, rlen, bk, mout };
        }
        // Wire angular hinge along any chain (gp_local -- p_local -- local_idx) where p_local > 0,
        // OR root-spanning spine hinge (other_child -- 0 -- local_idx) under V6_PURE_RFT!
        bool pure_rft = (w->cfg.sw_v5_flags & V6_PURE_RFT) != 0;
        if (o->n_hinges < MAX_HINGES && p_local > 0) {
            for (int bi = 0; bi < o->n_bonds - 1; bi++) {
                if (o->bonds[bi].b == p_local) {
                    int gp_local = o->bonds[bi].a;
                    if (gp_local >= 0 && gp_local != local_idx) {
                        PhysCell *gp = &w->cells[o->cell_ids[gp_local]];
                        float r1x = wrap_delta(gp->x - pcell->x, w->cfg.W);
                        float r1y = wrap_delta(gp->y - pcell->y, w->cfg.W);
                        float r2x = wrap_delta(c->x - pcell->x, w->cfg.W);
                        float r2y = wrap_delta(c->y - pcell->y, w->cfg.W);
                        float cross = -(r1x * r2y - r1y * r2x);
                        float dot   = -(r1x * r2x + r1y * r2y);
                        float rest_phi = atan2f(cross, dot);
                        int hm = -1;
                        bool has_soft_organ = (gp->type == CELL_EYE || gp->type == CELL_BRAIN || gp->type == CELL_TOXIN ||
                                               pcell->type == CELL_EYE || pcell->type == CELL_BRAIN || pcell->type == CELL_TOXIN ||
                                               c->type == CELL_EYE || c->type == CELL_BRAIN || c->type == CELL_TOXIN);
                        bool has_fin   = (gp->type == CELL_FIN || pcell->type == CELL_FIN || c->type == CELL_FIN);
                        bool has_cilia = (gp->type == CELL_CILIA || pcell->type == CELL_CILIA || c->type == CELL_CILIA);
                        if (!has_soft_organ && !has_fin && !has_cilia) {
                            if (pcell->type == CELL_MUSCLE && c->type != CELL_ARMOR) hm = pcell->param_a % 3;
                            else if (c->type == CELL_MUSCLE) hm = c->param_a % 3;
                            else if (gp->type == CELL_MUSCLE && c->type != CELL_ARMOR) hm = gp->param_a % 3;
                        }
                        float fin_stiff = 24.0f;
                        if (has_fin) {
                            uint8_t fb = (c->type == CELL_FIN) ? c->param_b : (pcell->type == CELL_FIN ? pcell->param_b : gp->param_b);
                            int st = (fb < 1) ? 3 : (fb > 8 ? 8 : (int)fb);
                            fin_stiff = pure_rft
                                ? 1.5f
                                : (5.0f + 1.65f * (float)(st - 1) * (float)(st - 1) + 4.0f * (float)(st - 1));
                        }
                        float struct_k = pure_rft ? (hm >= 0 ? 80.0f : 65.0f) : 175.0f;
                        float h_stiff = (gp->type == CELL_BRAIN || pcell->type == CELL_BRAIN || c->type == CELL_BRAIN ||
                                         gp->type == CELL_EYE   || pcell->type == CELL_EYE   || c->type == CELL_EYE) ? 0.8f
                                      : has_soft_organ ? 10.0f : (has_cilia ? 20.0f : (has_fin ? fin_stiff : struct_k));
                        o->hinges[o->n_hinges++] = (Hinge){ gp_local, p_local, local_idx, rest_phi, h_stiff, hm };
                    }
                    break;
                }
            }
        } else if (pure_rft && o->n_hinges < MAX_HINGES && p_local == 0 && want_side == 0 &&
                   c->type != CELL_EYE && c->type != CELL_BRAIN && c->type != CELL_TOXIN &&
                   c->type != CELL_FIN && c->type != CELL_CILIA) {
            float dx_n = wrap_delta(c->x - pcell->x, w->cfg.W);
            float dy_n = wrap_delta(c->y - pcell->y, w->cfg.W);
            float ln = sqrtf(dx_n*dx_n + dy_n*dy_n) + 1e-5f;
            for (int bi = 0; bi < o->n_bonds - 1; bi++) {
                if (o->bonds[bi].a != 0) continue;
                int ol = o->bonds[bi].b;
                if (ol == local_idx) continue;
                PhysCell *oc = &w->cells[o->cell_ids[ol]];
                if (oc->side != 0 || oc->type == CELL_EYE || oc->type == CELL_BRAIN ||
                    oc->type == CELL_TOXIN || oc->type == CELL_FIN || oc->type == CELL_CILIA) continue;
                float dx_o = wrap_delta(oc->x - pcell->x, w->cfg.W);
                float dy_o = wrap_delta(oc->y - pcell->y, w->cfg.W);
                float lo = sqrtf(dx_o*dx_o + dy_o*dy_o) + 1e-5f;
                float cos_op = (dx_n * dx_o + dy_n * dy_o) / (ln * lo);
                if (cos_op < -0.25f) {
                    float cross = -(dx_o * dy_n - dy_o * dx_n);
                    float dot   = -(dx_o * dx_n + dy_o * dy_n);
                    float rest_phi = atan2f(cross, dot);
                    int hm = -1;
                    if (pcell->type == CELL_MUSCLE) hm = pcell->param_a % 3;
                    else if (c->type == CELL_MUSCLE) hm = c->param_a % 3;
                    else if (oc->type == CELL_MUSCLE) hm = oc->param_a % 3;
                    o->hinges[o->n_hinges++] = (Hinge){ ol, 0, local_idx, rest_phi, hm >= 0 ? 80.0f : 65.0f, hm };
                    break;
                }
            }
        }
        // Structural triangulation bond between mirrored twins, radial ring spokes, & passive skull brace!
        if (want_side == -1 && o->n_bonds < MAX_BONDS) {
            for (int k = 0; k < local_idx; k++) {
                PhysCell *tw = &w->cells[o->cell_ids[k]];
                if (tw->bp_idx == want_bp && tw->side == 1) {
                    float ddx = wrap_delta(c->x - tw->x, w->cfg.W);
                    float ddy = wrap_delta(c->y - tw->y, w->cfg.W);
                    float d = sqrtf(ddx*ddx + ddy*ddy);
                    if (d > 4.0f && d < 20.0f) {
                        o->bonds[o->n_bonds++] = (Bond){ k, local_idx, d, 6.0f, -1 };
                    }
                    break;
                }
            }
        } else if (want_side >= 3 && bn->mirror >= 3 && o->n_bonds < MAX_BONDS) {
            // Link radial spoke to previous spoke (and close the polygon ring on the last spoke!)
            for (int k = 0; k < local_idx; k++) {
                PhysCell *sp = &w->cells[o->cell_ids[k]];
                if (sp->bp_idx == want_bp && sp->side == want_side - 1) {
                    float d = hypotf(wrap_delta(c->x - sp->x, w->cfg.W), wrap_delta(c->y - sp->y, w->cfg.W));
                    if (d > 4.0f && d < 24.0f && o->n_bonds < MAX_BONDS)
                        o->bonds[o->n_bonds++] = (Bond){ k, local_idx, d, 4.5f, -1 };
                    break;
                }
            }
            if (want_side == 2 + bn->mirror - 1 && o->n_bonds < MAX_BONDS) {
                for (int k = 0; k < local_idx; k++) {
                    PhysCell *sp0 = &w->cells[o->cell_ids[k]];
                    if (sp0->bp_idx == want_bp && sp0->side == 2) {
                        float d = hypotf(wrap_delta(c->x - sp0->x, w->cfg.W), wrap_delta(c->y - sp0->y, w->cfg.W));
                        if (d > 4.0f && d < 24.0f)
                            o->bonds[o->n_bonds++] = (Bond){ k, local_idx, d, 4.5f, -1 };
                        break;
                    }
                }
            }
        }
        // Symmetric brace between root-attached mirror pair (e.g. eyes) and first root-attached non-muscle spine cell!
        if (p_local == 0 && want_side == 0 && c->type != CELL_JAW && c->type != CELL_MUSCLE && c->type != CELL_BRAIN && c->type != CELL_EYE && o->n_bonds + 2 <= MAX_BONDS) {
            for (int k = 1; k < local_idx; k++) {
                PhysCell *ck = &w->cells[o->cell_ids[k]];
                if ((ck->side == 1 || ck->side == -1) && o->g.nodes[ck->bp_idx].parent == 0 && ck->type != CELL_MUSCLE && ck->type != CELL_BRAIN && ck->type != CELL_EYE) {
                    float ddx = wrap_delta(c->x - ck->x, w->cfg.W);
                    float ddy = wrap_delta(c->y - ck->y, w->cfg.W);
                    float d = sqrtf(ddx*ddx + ddy*ddy);
                    if (d > 4.0f && d < 22.0f && o->n_bonds < MAX_BONDS) {
                        o->bonds[o->n_bonds++] = (Bond){ k, local_idx, d, 1.5f, -1 };
                    }
                }
            }
        } else if (p_local == 0 && (want_side == 1 || want_side == -1) && c->type != CELL_MUSCLE && c->type != CELL_BRAIN && c->type != CELL_EYE && o->n_bonds < MAX_BONDS) {
            for (int k = 1; k < local_idx; k++) {
                PhysCell *ck = &w->cells[o->cell_ids[k]];
                if (ck->side == 0 && o->g.nodes[ck->bp_idx].parent == 0 && ck->type != CELL_JAW && ck->type != CELL_MUSCLE) {
                    float ddx = wrap_delta(c->x - ck->x, w->cfg.W);
                    float ddy = wrap_delta(c->y - ck->y, w->cfg.W);
                    float d = sqrtf(ddx*ddx + ddy*ddy);
                    if (d > 4.0f && d < 22.0f) {
                        o->bonds[o->n_bonds++] = (Bond){ k, local_idx, d, 1.5f, -1 };
                    }
                    break;
                }
            }
        }
    }

    if (!free_growth) o->E -= (double)w->cfg.e_build * (double)c->mass;
    return true;
}

// =========================================================================
// Lifecycle & Seeding
// =========================================================================
// Smooth torus-periodic 3-biome multiharmonic archipelago topography (v6.9.5, k=1..3):
//   out_w[0] = Pelagic Current Gyre (~48%): contour-aligned strait jets (divergence-free curl)
//   out_w[1] = Sunlit Coral Archipelago (~28%): 5 winding reef islands/ridges, clear optics, slower weathering
//   out_w[2] = Murky Abyssal Basins (~24%): 4 calm dark deep pockets, 0.35x eye range, slower C6 carrion washout
void world_biome_at(float W, float x, float y, float out_w[3], float *out_vx, float *out_vy) {
    float invW = 6.28318530718f / W;
    float u = x * invW;
    float v = y * invW;
    float a1 = u + 0.3f;
    float a2 = 2.0f * u - v + 0.5f;
    float a3 = u + 2.0f * v - 0.4f;
    float a4 = 3.0f * u + v + 1.1f;
    float a5 = 2.0f * u - 3.0f * v + 0.2f;
    float a6 = 3.0f * u - 2.0f * v - 0.8f;
    float z_raw = 0.20f * sinf(a1)
                + 0.38f * sinf(a2)
                + 0.34f * cosf(a3)
                + 0.32f * sinf(a4)
                + 0.28f * cosf(a5)
                + 0.18f * sinf(a6);
    float z = 1.106f * z_raw; // Matched std(z) = 0.56 -> preserves ~28% Shallows / ~48% Gyre / ~24% Abyss split
    float w_reef  = clampf((z - 0.10f) / 0.45f, 0.0f, 1.0f);
    float w_abyss = clampf((-z - 0.20f) / 0.45f, 0.0f, 1.0f);
    float w_gyre  = clampf(1.0f - w_reef - w_abyss, 0.0f, 1.0f);
    float s = w_gyre + w_reef + w_abyss;
    if (s > 1e-6f) { w_gyre /= s; w_reef /= s; w_abyss /= s; }
    if (out_w) { out_w[0] = w_gyre; out_w[1] = w_reef; out_w[2] = w_abyss; }
    if (out_vx && out_vy) {
        // Contour-aligned divergence-free strait jets: curl of psi = 0.65*z + 0.35*cos(u)*cos(v)
        float dz_du = 0.20f * cosf(a1) + 0.76f * cosf(a2) - 0.34f * sinf(a3)
                    + 0.96f * cosf(a4) - 0.56f * sinf(a5) + 0.54f * cosf(a6);
        float dz_dv = -0.38f * cosf(a2) - 0.68f * sinf(a3)
                    + 0.32f * cosf(a4) + 0.84f * sinf(a5) - 0.36f * cosf(a6);
        float su = sinf(u), cu = cosf(u), sv = sinf(v), cv = cosf(v);
        float dpsi_du = 0.65f * 1.106f * dz_du - 0.35f * su * cv;
        float dpsi_dv = 0.65f * 1.106f * dz_dv - 0.35f * cu * sv;
        *out_vx = -0.19f * w_gyre * dpsi_dv;
        *out_vy =  0.19f * w_gyre * dpsi_du;
    }
}

// Returns island state: 2 = orbiting Cradle Reef, 1 = blooming ephemeral oasis, 0 = dormant drought (-1 in Open-Ocean/Wisp modes)
int world_island_state(const World *w, int ix, int iy, float *out_wx, float *out_wy) {
    if (w->cfg.sw_inflow_mode != 0) {
        if (out_wx) *out_wx = 0.0f;
        if (out_wy) *out_wy = 0.0f;
        return -1;
    }
    int gn = w->grid_n, gmask = gn - 1;
    int tiles_per_side = gn / 32;
    int p_idx = iy * tiles_per_side + ix;
    float drift = w->cfg.moving_patches ? (float)(w->step_count / 100) : 0.0f;
    int ox = ((int)drift * 3) & gmask;
    int oy = ((int)drift * 2) & gmask;
    int bx = 12 + ix * 32, by = 12 + iy * 32;
    int state = 1;
    if (w->cfg.seasonal_blooms) {
        double orb_ang = 6.283185307 * ((double)w->step_count / 3000.0);
        bool is_cradle = (tiles_per_side == 2)
            ? (ix == 0 && iy == 0)
            : ((ix == 0 && iy == 0) || (ix == 2 && iy == 2));
        double dir = (((ix + iy) & 1) == 0) ? 1.0 : -1.0;
        double ph  = dir * orb_ang + (double)(p_idx & 3) * 1.5707963;
        double orb_r = is_cradle ? 7.5 : 6.0;
        ox = (ox + (int)lround(orb_r * cos(ph))) & gmask;
        oy = (oy + (int)lround(orb_r * sin(ph))) & gmask;
        if (is_cradle) {
            state = 2;
        } else if (w->step_count > 1600) {
            int n_isl = tiles_per_side * tiles_per_side;
            int slot_ph = (tiles_per_side == 2)
                ? ((((ix + iy) & 1) * 2) + ix)
                : ((((ix + iy) & 1) * 8) + ((ix * 2 + iy * 3) & 7));
            double b_ang = 6.283185307 * ((double)w->step_count / 6000.0 + (double)slot_ph / (double)n_isl);
            state = (sin(b_ang) >= 0.30) ? 1 : 0;
        }
    }
    if (out_wx && out_wy) {
        float half_p = w->cfg.seasonal_blooms ? 4.0f : 5.0f;
        *out_wx = fmodf((float)((bx + ox) & gmask) + half_p, (float)gn) * (w->cfg.W / (float)gn);
        *out_wy = fmodf((float)((by + oy) & gmask) + half_p, (float)gn) * (w->cfg.W / (float)gn);
    }
    return state;
}

// Solid-rock nutrient shadowing (v6.9.5 spur-and-groove coral atolls):
// Deflects inflow off dense calcified reef rock (mat >= 12) onto the nearest exposed coral rim/surge channel,
// starving buried reef interiors so they hollow out into navigable caves & ringed lagoons (exact I ledger!).
static inline void deposit_chem_shadowed(World *w, int chem, int gx, int gy, int64_t amount, bool record_ledger) {
    int gn = w->grid_n, gmask = gn - 1;
    int idx = gy * gn + gx;
    if (w->cfg.sw_niche_struct && w->matrix[idx] >= 12) {
        int best_idx = -1;
        int64_t best_mat = w->matrix[idx];
        static const int ox[8] = { -1, 1, 0, 0, -2, 2, 0, 0 };
        static const int oy[8] = { 0, 0, -1, 1, 0, 0, -2, 2 };
        for (int k = 0; k < 8; k++) {
            int nx = (gx + ox[k]) & gmask;
            int ny = (gy + oy[k]) & gmask;
            int ni = ny * gn + nx;
            if (w->matrix[ni] < best_mat) {
                best_mat = w->matrix[ni];
                best_idx = ni;
            }
        }
        if (best_idx < 0 || best_mat >= 12) return; // Buried solid-rock interior shadowed from inflow!
        idx = best_idx;
    }
    w->chem[chem][idx] += amount;
    if (record_ledger) w->ledger.I += (double)(amount * CHEM_POT[chem]);
}

static void apply_patch_inflow(World *w, bool record_ledger) {
    int gn = w->grid_n, gmask = gn - 1;
    int tiles_per_side = gn / 32; // 2 for 64 (4 islands), 4 for 128 (16 islands!)
    float drift = w->cfg.moving_patches ? (float)(w->step_count / 100) : 0.0f;
    int chem_idx = (w->cfg.moving_patches && ((w->step_count / 2000) & 1)) ? 1 : 0;
    int64_t rho = w->cfg.inflow_rho;

    // Open-Ocean Dispersed Modes (LMW F2 P3):
    //   mode 1 = Pure Uniform sparse phytoplankton rain
    //   mode 2 = Many Small Faint Ephemeral Wisps (3x3 faint drifting puffs -> zero dogpiles + crisp chemotaxis/eye gradients!)
    bool shock_upwell = (record_ledger && (w->cfg.sw_v5_flags & V5_SHOCKS) && w->shock_type == SHOCK_UPWELLING);
    bool shock_bleach = (record_ledger && (w->cfg.sw_v5_flags & V5_SHOCKS) && w->shock_type == SHOCK_BLEACH);
    int upwell_chem = (w->shock_param == 2) ? 2 : 1;
    int bleach_q = w->shock_param & 3;
    if (w->cfg.sw_inflow_mode == 1) {
        int n_tiles = gn * gn;
        if (record_ledger) {
            // Matched-I Uniform Dispersed Rain (C_eq ~ 1.35 mol/tile at 1/1024 washout -> stationary 1G barely hangs on, cruisers thrive!)
            int n_drops = (tiles_per_side * tiles_per_side) * 54 * (int)rho;
            for (int d = 0; d < n_drops; d++) {
                int gidx = (int)(xorshift32(&w->rng) % (uint32_t)n_tiles);
                int ck = (shock_upwell && (d & 3) != 0) ? upwell_chem : chem_idx;
                w->chem[ck][gidx] += 1;
                w->ledger.I += (double)CHEM_POT[ck];
            }
        } else {
            for (int i = 0; i < n_tiles; i++) {
                w->chem[chem_idx][i] += rho;
            }
        }
        return;
    }
    if (w->cfg.sw_inflow_mode == 2) {
        // Matched-I Many Small Faint Ephemeral Wisps: 16 wisps on 1x, 64 on 2x, each 4x4 tiles (~40% active),
        // spread every 160 px -> zero island dogpiles, crisp chemotaxis/visual gradients, exact matched total energy I (~838 vs 850)!
        int side_w = tiles_per_side * 2;
        int spacing = gn / side_w;
        int n_wisps = side_w * side_w;
        double orb_w = 6.283185307 * ((double)w->step_count / 2400.0);
        for (int wy_i = 0; wy_i < side_w; wy_i++) {
            for (int wx_i = 0; wx_i < side_w; wx_i++) {
                bool is_cradle = ((wx_i == 0 || (side_w >= 8 && wx_i == 4)) && (wy_i == 0 || (side_w >= 8 && wy_i == 4)));
                int slot = (((wx_i + wy_i) & 1) * (n_wisps / 2)) + ((wx_i * 5 + wy_i * 3) % (n_wisps / 2));
                double b_ang = orb_w + 6.283185307 * ((double)slot / (double)n_wisps);
                if (record_ledger && !is_cradle && w->step_count > 1600 && sin(b_ang) < 0.30) continue;
                double w_orb_r = is_cradle ? 5.5 : 4.5; // > half-width (2.0) -> clean donut hole, zero stationary camping hub!
                int bx = (wx_i * spacing + spacing / 2 - 2 + (int)lround(w_orb_r * cos(orb_w + slot))) & gmask;
                int by = (wy_i * spacing + spacing / 2 - 2 + (int)lround(w_orb_r * sin(orb_w + slot))) & gmask;
                int wsize = 4;
                int64_t wrho = is_cradle ? rho : (rho * 2);
                bool is_upw = (shock_upwell && !is_cradle && ((wx_i & 1) != 0) && ((wy_i & 1) != 0));
                int used_chem = is_upw ? upwell_chem : chem_idx;
                if (is_upw) wrho *= 2;
                if (shock_bleach && !is_cradle) {
                    int wq = ((wx_i >= side_w / 2) ? 1 : 0) | ((wy_i >= side_w / 2) ? 2 : 0);
                    if (wq == bleach_q)            wrho = rho;
                    else if (wq == (bleach_q ^ 3)) wrho = rho * 3;
                }
                for (int dy = 0; dy < wsize; dy++) {
                    int gy = (by + dy) & gmask;
                    for (int dx = 0; dx < wsize; dx++) {
                        int gx = (bx + dx) & gmask;
                        deposit_chem_shadowed(w, used_chem, gx, gy, wrho, record_ledger);
                    }
                }
            }
        }
        return;
    }

    int off_x = ((int)drift * 3) & gmask;
    int off_y = ((int)drift * 2) & gmask;
    const int psize = w->cfg.seasonal_blooms ? 8 : 10;
    double orb_ang = 6.283185307 * ((double)w->step_count / 3000.0);
    int p_idx = 0;
    for (int iy = 0; iy < tiles_per_side; iy++) {
        for (int ix = 0; ix < tiles_per_side; ix++) {
            int bx = 12 + ix * 32;
            int by = 12 + iy * 32;
            int ox = off_x, oy = off_y;
            int64_t island_rho = rho;
            if (w->cfg.seasonal_blooms && record_ledger) {
                bool is_cradle = (tiles_per_side == 2)
                    ? (ix == 0 && iy == 0)
                    : ((ix == 0 && iy == 0) || (ix == 2 && iy == 2));
                double dir = (((ix + iy) & 1) == 0) ? 1.0 : -1.0;
                double ph  = dir * orb_ang + (double)(p_idx & 3) * 1.5707963;
                double orb_r = is_cradle ? 7.5 : 6.0;
                ox = (ox + (int)lround(orb_r * cos(ph))) & gmask;
                oy = (oy + (int)lround(orb_r * sin(ph))) & gmask;
                // Orbiting Cradle Reef(s) sustain a zero-extinction nursery where chemotactic motility beats sessile blobs,
                // while the other 75-88% of islands are lush (2x) checkerboard boom-drought oases only ocean-crossing swimmers can colonize!
                if (!is_cradle && w->step_count > 1600) {
                    int n_isl = tiles_per_side * tiles_per_side;
                    int slot_ph = (tiles_per_side == 2)
                        ? ((((ix + iy) & 1) * 2) + ix)
                        : ((((ix + iy) & 1) * 8) + ((ix * 2 + iy * 3) & 7));
                    double b_ang = 6.283185307 * ((double)w->step_count / 6000.0 + (double)slot_ph / (double)n_isl);
                    if (sin(b_ang) < 0.30) { p_idx++; continue; }
                    island_rho = rho * 2;
                }
            }
            int used_chem = (shock_upwell && (p_idx != 0)) ? upwell_chem : chem_idx;
            for (int dy = 0; dy < psize; dy++) {
                int gy = (by + dy + oy) & gmask;
                for (int dx = 0; dx < psize; dx++) {
                    int gx = (bx + dx + ox) & gmask;
                    deposit_chem_shadowed(w, used_chem, gx, gy, island_rho, record_ledger);
                }
            }
            p_idx++;
        }
    }
}

World *world_create(const WorldConfig *cfg) {
    World *w = calloc(1, sizeof(World));
    w->cfg = *cfg;
    w->grid_n = (cfg->grid_n == 128) ? 128 : 64;
    w->hash_n = w->grid_n;
    w->cfg.grid_n = w->grid_n;
    if (w->cfg.max_orgs <= 0 || w->cfg.max_orgs > MAX_ORGS) w->cfg.max_orgs = 400;
    w->rng = cfg->seed ? cfg->seed : 20261221u;
    w->next_org_id = 1;

    w->orgs = calloc(w->cfg.max_orgs, sizeof(Organism));
    w->max_cells = w->cfg.max_orgs * 12;
    w->cells = calloc(w->max_cells, sizeof(PhysCell));
    w->cell_next = malloc(w->max_cells * sizeof(int));
    w->cell_slot_free = malloc(w->max_cells * sizeof(int));
    w->n_free_cells = w->max_cells;
    for (int i = 0; i < w->max_cells; i++) {
        w->cell_slot_free[i] = w->max_cells - 1 - i;
        w->cells[i].org_idx = -1;
    }

    // Seed initial chemical field (moderate baseline + patches)
    int n_tiles = w->grid_n * w->grid_n;
    for (int k = 0; k < 6; k++) apply_patch_inflow(w, false);
    for (int i = 0; i < n_tiles; i++) w->chem[0][i] += 1;
    memcpy(w->chem_clamp_ref, w->chem, sizeof(w->chem));

    w->ledger.initial_energy = world_energy_chem(w) + world_energy_matrix(w) + world_energy_toxin(w) + world_energy_orgs(w);
    w->shock_type = SHOCK_NONE;
    w->shock_timer = 0;
    w->next_shock_step = 80000 + (int)(splitmix64((uint64_t)w->cfg.seed ^ 0x5A0CULL) % 80000ULL);
    w->shock_param = 0;
    w->total_shocks = 0;
    return w;
}

void world_destroy(World *w) {
    if (!w) return;
    free(w->orgs);
    free(w->cells);
    free(w->cell_next);
    free(w->cell_slot_free);
    free(w);
}

int world_spawn_org(World *w, const Genome *g, float wx, float wy, float heading,
                    double start_E, int parent_id, int founder_id, int generation, bool start_mature) {
    int slot = -1;
    for (int i = 0; i < w->cfg.max_orgs; i++) {
        if (!w->orgs[i].alive) { slot = i; break; }
    }
    if (slot < 0) return -1;

    Organism *o = &w->orgs[slot];
    memset(o, 0, sizeof(Organism));
    o->alive = true;
    o->id = w->next_org_id++;
    o->parent_id = parent_id;
    o->founder_id = (founder_id > 0) ? founder_id : o->id;
    o->generation = generation;
    o->birth_step = w->step_count;
    o->g = *g;
    genome_compute_hashes(&o->g);
    o->heading = heading;
    o->E = start_E;
    o->target_cells = blueprint_total_cells(&o->g);

    // Seed small asymmetric state on CPG neurons & local hinge stretch-reflexes so swimmers flex immediately!
    o->h[0] = 0.5f; o->h[1] = -0.3f;
    for (int hi = 0; hi < MAX_HINGES; hi++) {
        w->hinge_stretch[slot][hi] = (hi & 1) ? 0.15f : -0.15f;
    }

    // Grow root cell (index 0)
    if (!org_grow_next_cell(w, slot, true)) { o->alive = false; return -1; }
    PhysCell *root = &w->cells[o->cell_ids[0]];
    root->x = wrap_pos(wx, w->cfg.W);
    root->y = wrap_pos(wy, w->cfg.W);

    if (start_mature) {
        while (o->n_cells < o->target_cells) {
            if (!org_grow_next_cell(w, slot, true)) break;
        }
    }

    // Credit external spawns (parent_id == 0) to inflow ledger so invariant stays exact!
    if (parent_id == 0) {
        w->ledger.I += o->E + org_struct_energy(w, o);
    }
    return slot;
}

void world_seed_primordial(World *w, int n_protocells) {
    // Seed 1-cell protocells across all initial nutrient vents (4 for 640^2, 16 for 1280^2!)
    int tiles_per_side = w->grid_n / 32;
    int n_islands = tiles_per_side * tiles_per_side;
    float tile_w = w->cfg.W / (float)w->grid_n;
    for (int i = 0; i < n_protocells; i++) {
        Genome g = genome_founder_protocell(&w->rng);
        float wx, wy;
        if (w->cfg.sw_inflow_mode != 0) {
            wx = rand01(&w->rng) * w->cfg.W;
            wy = rand01(&w->rng) * w->cfg.W;
        } else {
            int p = i % n_islands;
            int ix = p % tiles_per_side, iy = p / tiles_per_side;
            float cx = (16.0f + (float)(ix * 32)) * tile_w;
            float cy = (16.0f + (float)(iy * 32)) * tile_w;
            wx = wrap_pos(cx + (rand01(&w->rng) - 0.5f) * 90.0f, w->cfg.W);
            wy = wrap_pos(cy + (rand01(&w->rng) - 0.5f) * 90.0f, w->cfg.W);
        }
        world_spawn_org(w, &g, wx, wy, rand01(&w->rng) * 6.283185f, 48.0, 0, 0, 0, true);
    }
}

void world_seed_ecosystem(World *w, int n_swimmers, int n_predators) {
    for (int i = 0; i < n_swimmers; i++) {
        Genome g = genome_founder_swimmer(&w->rng);
        float wx = rand01(&w->rng) * w->cfg.W;
        float wy = rand01(&w->rng) * w->cfg.W;
        world_spawn_org(w, &g, wx, wy, rand01(&w->rng) * 6.283185f, 65.0, 0, 0, 0, true);
    }
    for (int i = 0; i < n_predators; i++) {
        Genome g = genome_founder_predator(&w->rng);
        float wx = rand01(&w->rng) * w->cfg.W;
        float wy = rand01(&w->rng) * w->cfg.W;
        world_spawn_org(w, &g, wx, wy, rand01(&w->rng) * 6.283185f, 80.0, 0, 0, 0, true);
    }
}

// =========================================================================
// Exact Ledger Helpers (Kahan-Compensated H/S -> Zero Absorption Drift!)
// =========================================================================
static inline void ledger_add_H(World *w, double d) {
    double y = d - w->ledger_H_comp;
    double t = w->ledger.H + y;
    w->ledger_H_comp = (t - w->ledger.H) - y;
    w->ledger.H = t;
}

static inline void ledger_add_S(World *w, double d) {
    double y = d - w->ledger_S_comp;
    double t = w->ledger.S + y;
    w->ledger_S_comp = (t - w->ledger.S) - y;
    w->ledger.S = t;
}

double world_energy_chem(const World *w) {
    double e = 0.0;
    int n_tiles = w->grid_n * w->grid_n;
    for (int k = 0; k < CHEM_K; k++) {
        int64_t sum = 0;
        for (int i = 0; i < n_tiles; i++) sum += w->chem[k][i];
        e += (double)sum * (double)CHEM_POT[k];
    }
    return e;
}

double world_energy_matrix(const World *w) {
    int64_t sum = 0;
    int n_tiles = w->grid_n * w->grid_n;
    for (int i = 0; i < n_tiles; i++) sum += w->matrix[i];
    return (double)sum * (double)MATRIX_POT;
}

double world_energy_toxin(const World *w) {
    int64_t sum = 0;
    int n_tiles = w->grid_n * w->grid_n;
    for (int i = 0; i < n_tiles; i++) sum += w->toxin[i];
    return (double)sum * (double)TOXIN_POT;
}

static inline bool org_is_toxin_immune(const World *w, const Organism *o, uint8_t ttag) {
    if (__builtin_popcount((unsigned int)(o->g.surface_tag ^ ttag)) <= 2) return true;
    for (int k = 0; k < o->n_cells; k++) {
        const PhysCell *c = &w->cells[o->cell_ids[k]];
        if (c->type == CELL_TOXIN && __builtin_popcount((unsigned int)(c->param_a ^ ttag)) <= 2) return true;
    }
    return false;
}

void world_trigger_shock(World *w, int shock_type, int duration) {
    if (!w) return;
    if (shock_type < SHOCK_NONE || shock_type > SHOCK_BLEACH) shock_type = SHOCK_NONE;
    w->shock_type = shock_type;
    if (shock_type == SHOCK_NONE) {
        w->shock_timer = 0;
        if (w->next_shock_step <= w->step_count) {
            w->next_shock_step = w->step_count + 140000 + (int)(xorshift32(&w->rng) % 160000u);
        }
        return;
    }
    w->shock_timer = (duration > 0) ? duration : (8000 + (int)(xorshift32(&w->rng) % 7000u));
    if (shock_type == SHOCK_STORM) {
        w->shock_param = -1; // Reverse & 2.5x amplify Gyre currents
    } else if (shock_type == SHOCK_UPWELLING) {
        w->shock_param = (xorshift32(&w->rng) & 1u) ? 2 : 1; // Shift inflow to C1 or C2
    } else if (shock_type == SHOCK_BLEACH) {
        w->shock_param = (int)(xorshift32(&w->rng) & 3u); // Quadrant 0..3
    }
    w->total_shocks++;
}

double world_energy_orgs(const World *w) {
    double e = 0.0;
    for (int i = 0; i < w->cfg.max_orgs; i++) {
        if (!w->orgs[i].alive) continue;
        e += w->orgs[i].E + org_struct_energy(w, &w->orgs[i]);
    }
    return e;
}

double world_ledger_error(const World *w) {
    double cur = world_energy_chem(w) + world_energy_matrix(w) + world_energy_toxin(w) + world_energy_orgs(w)
               + w->ledger.H + w->ledger.S
               - w->ledger.I - w->ledger.R - w->ledger.X;
    return fabs(cur - w->ledger.initial_energy);
}

static inline int64_t world_matrix_cap_at(const World *w, int gx, int gy) {
    if (!(w->cfg.sw_v5_flags & V5_BIOMES)) return MATRIX_MAX;
    float bw[3];
    float tile_w = w->cfg.W / (float)w->grid_n;
    world_biome_at(w->cfg.W, ((float)gx + 0.5f) * tile_w, ((float)gy + 0.5f) * tile_w, bw, NULL, NULL);
    if (bw[1] > 0.30f) {
        return (int64_t)(1.0f + (float)(MATRIX_MAX - 1) * clampf((bw[1] - 0.30f) / 0.55f, 0.0f, 1.0f));
    }
    return 0LL; // Below carbonate compensation depth outside Coral Shelf -> 100% open Pelagic Gyre & Abyss!
}

// to_sink == true for rule-imposed senescence (max_age): routes dead mass to Sink S (LMW F2 D33: prevents artificial detritus subsidy!)
static void kill_organism(World *w, int oi, bool to_sink) {
    Organism *o = &w->orgs[oi];
    if (!o->alive) return;
    double rem = o->E + org_struct_energy(w, o);
    if (rem > 0.0) {
        int gx = 0, gy = 0;
        if (o->n_cells > 0) {
            PhysCell *r = &w->cells[o->cell_ids[0]];
            int gn = w->grid_n, gmask = gn - 1;
            gx = ((int)(r->x * (float)gn / w->cfg.W)) & gmask;
            gy = ((int)(r->y * (float)gn / w->cfg.W)) & gmask;
        }
        if (to_sink || !w->cfg.sw_B3_crossfeed) {
            ledger_add_S(w, rem);
        } else {
            // Calcified Coral Skeletons: when armored organisms die naturally, their mineralized armor shell
            // calcifies directly into persistent coral reef matrix (just like real corals & stromatolites, exact ledger!)
            if (w->cfg.sw_niche_struct) {
                double armor_e = 0.0;
                for (int k = 0; k < o->n_cells; k++) {
                    const PhysCell *c = &w->cells[o->cell_ids[k]];
                    if (c->type == CELL_ARMOR) armor_e += 0.35 * (double)w->cfg.e_build * (double)c->mass;
                }
                if (armor_e > 0.0) {
                    int gidx = gy * w->grid_n + gx;
                    int64_t mcap = world_matrix_cap_at(w, gx, gy);
                    int64_t space = mcap - w->matrix[gidx];
                    double calc_e = (armor_e < rem) ? armor_e : rem;
                    int64_t madd = (int64_t)floor(calc_e / (double)MATRIX_POT);
                    if (madd > space) madd = space;
                    if (madd > 0) {
                        w->matrix[gidx] += madd;
                        rem -= (double)(madd * MATRIX_POT);
                    }
                }
            }
            int64_t det = (int64_t)floor(rem / (double)CHEM_POT[6]);
            double det_e = (double)(det * CHEM_POT[6]);
            w->chem[6][gy * w->grid_n + gx] += det;
            ledger_add_H(w, rem - det_e);
        }
    } else if (rem < 0.0) {
        // Negative balance already counted in heat when deducted; reconcile exactly
        ledger_add_H(w, rem);
    }
    for (int k = 0; k < o->n_cells; k++) free_cell(w, o->cell_ids[k]);
    o->n_cells = 0;
    o->alive = false;
    w->total_deaths++;
}

// =========================================================================
// Exact Integer Diffusion (Stochastic Remainder -> Zero Trapped Floor!)
// =========================================================================
static void step_chemistry(World *w) {
    if ((w->step_count % w->cfg.inflow_interval) == 0) {
        apply_patch_inflow(w, true);
    }
    int gn = w->grid_n, gmask = gn - 1;
    size_t row_bytes = (size_t)(gn * gn) * sizeof(int64_t);
    for (int k = 0; k < CHEM_K; k++) {
        int64_t *C = w->chem[k];
        int64_t *T = w->chem_tmp;
        memcpy(T, C, row_bytes);
        int64_t pot = CHEM_POT[k];
        for (int y = 0; y < gn; y++) {
            int ym = (y - 1) & gmask, yp = (y + 1) & gmask;
            int row = y * gn, rym = ym * gn, ryp = yp * gn;
            for (int x = 0; x < gn; x++) {
                int idx = row + x;
                int64_t c = C[idx];
                if (c <= 0) continue;
                // Exact stochastic washout ALWAYS runs (prevents 7x reef compost lock-in at N=1440!):
                int64_t out;
                if (w->cfg.sw_inflow_mode == 1) {
                    out = c >> 10;
                    if ((int)(xorshift32(&w->rng) & 1023u) < (int)(c & 1023)) out++;
                } else if (w->cfg.sw_inflow_mode == 2) {
                    out = c >> 11;
                    if ((int)(xorshift32(&w->rng) & 2047u) < (int)(c & 2047)) out++;
                } else {
                    out = c >> 12;
                    if ((int)(xorshift32(&w->rng) & 4095u) < (int)(c & 4095)) out++;
                }
                if (out > c) out = c;
                if (out > 0 && k == 6 && (w->cfg.sw_v5_flags & V5_BIOMES)) {
                    float bw[3];
                    float tile_w = w->cfg.W / (float)gn;
                    world_biome_at(w->cfg.W, ((float)x + 0.5f) * tile_w, ((float)y + 0.5f) * tile_w, bw, NULL, NULL);
                    if (bw[2] > 0.25f && rand01(&w->rng) < 0.55f * bw[2]) out = 0;
                }
                if (out > 0) {
                    T[idx] -= out;
                    ledger_add_S(w, (double)(out * pot));
                    c -= out;
                }
                // Persistent Biofilm/Coral Niche Construction (v6.9.5 spur-and-groove rim trapping):
                // Living coral rims (mat 1..10) trap diffusing metabolites, whereas dense solid rock (mat>=12) shadows inflow!
                int64_t cur_mat = w->cfg.sw_niche_struct ? w->matrix[idx] : 0;
                if (cur_mat > 0 && cur_mat < 16) {
                    int64_t eff_m = (cur_mat <= 10) ? cur_mat : (16 - cur_mat);
                    if (eff_m > 0 && (int)(xorshift32(&w->rng) % (uint32_t)(eff_m + 18)) < (int)eff_m) continue;
                }
                int64_t base = c >> 4;
                int xm = (x - 1) & gmask, xp = (x + 1) & gmask;
                int nb4[4] = { row + xm, row + xp, rym + x, ryp + x };
                if (base > 0) {
                    for (int d = 0; d < 4; d++) {
                        int ni = nb4[d];
                        // Open/rim fluid does not diffuse into dense solid rock (mat>=12) -> channels flow around coral walls!
                        if (w->cfg.sw_niche_struct && cur_mat < 12 && w->matrix[ni] >= 12) continue;
                        T[idx] -= base;
                        T[ni]  += base;
                    }
                }
                int rem = (int)(c & 15);
                if (rem > 0 && (int)(xorshift32(&w->rng) & 15u) < rem) {
                    int d = (int)(xorshift32(&w->rng) & 3u);
                    int ni = nb4[d];
                    if (!(w->cfg.sw_niche_struct && cur_mat < 12 && w->matrix[ni] >= 12)) {
                        T[idx] -= 1;
                        T[ni]  += 1;
                    }
                }
            }
        }
        memcpy(C, T, row_bytes);
    }

    // Fast-decaying, short-range creature-emitted toxin plume (mean lifetime ~24 steps, 100% decay -> Heat H!)
    if (w->cfg.sw_v5_flags & V5_TOXIN) {
        int64_t *TX = w->toxin;
        int64_t *T = w->chem_tmp;
        uint8_t *TG = w->toxin_tag;
        uint8_t *TGT = w->toxin_tag_tmp;
        memcpy(T, TX, row_bytes);
        memcpy(TGT, TG, (size_t)(gn * gn));
        for (int y = 0; y < gn; y++) {
            int ym = (y - 1) & gmask, yp = (y + 1) & gmask;
            int row = y * gn, rym = ym * gn, ryp = yp * gn;
            for (int x = 0; x < gn; x++) {
                int idx = row + x;
                int64_t c = TX[idx];
                if (c <= 0) continue;
                int64_t dec = c / 24;
                if ((int)(xorshift32(&w->rng) % 24u) < (int)(c % 24)) dec++;
                if (dec > c) dec = c;
                if (dec > 0) {
                    T[idx] -= dec;
                    ledger_add_H(w, (double)(dec * TOXIN_POT));
                    c -= dec;
                }
                if (c <= 0) continue;
                int xm = (x - 1) & gmask, xp = (x + 1) & gmask;
                uint8_t my_tag = TG[idx];
                int64_t base = c >> 5;
                if (base > 0) {
                    T[idx] -= 4 * base;
                    T[row + xm] += base; TGT[row + xm] = my_tag;
                    T[row + xp] += base; TGT[row + xp] = my_tag;
                    T[rym + x]  += base; TGT[rym + x]  = my_tag;
                    T[ryp + x]  += base; TGT[ryp + x]  = my_tag;
                }
                int rem = (int)(c & 31);
                if (rem > 0 && (int)(xorshift32(&w->rng) & 31u) < rem) {
                    int d = (int)(xorshift32(&w->rng) & 3u);
                    int ni = (d == 0) ? (row + xm) : (d == 1) ? (row + xp)
                           : (d == 2) ? (rym + x)  : (ryp + x);
                    T[idx] -= 1;
                    T[ni]  += 1;
                    TGT[ni] = my_tag;
                }
            }
        }
        memcpy(TX, T, row_bytes);
        memcpy(TG, TGT, (size_t)(gn * gn));
    }

    // Differential weathering: thin scattered biofilm crumbs (mat<=3) erode fast so pelagic corridors stay open,
    // while established coral atolls (mat>=4) persist for ~15-30 generations (all -> Heat H, zero detritus subsidy!)
    bool shock_bleach_now = ((w->cfg.sw_v5_flags & V5_SHOCKS) && w->shock_type == SHOCK_BLEACH);
    bool shock_storm_now  = ((w->cfg.sw_v5_flags & V5_SHOCKS) && w->shock_type == SHOCK_STORM);
    if (w->cfg.sw_niche_struct && ((w->step_count % 60) == 0 || (shock_bleach_now && (w->step_count % 15) == 0))) {
        int n_tiles = gn * gn;
        bool use_biomes = (w->cfg.sw_v5_flags & V5_BIOMES) != 0;
        bool normal_tick = ((w->step_count % 60) == 0);
        int bleach_q = w->shock_param & 3;
        float tile_w = w->cfg.W / (float)gn;
        for (int i = 0; i < n_tiles; i++) {
            int64_t mat = w->matrix[i];
            if (mat <= 0) continue;
            int gx = i & gmask, gy = i / gn;
            bool in_bleach_q = shock_bleach_now && ((((gx >= gn / 2) ? 1 : 0) | ((gy >= gn / 2) ? 2 : 0)) == bleach_q);
            if (!normal_tick && !in_bleach_q) continue;
            uint32_t erode_p = in_bleach_q ? 320u
                             : ((mat <= 3) ? (use_biomes ? 24u : 45u) : (uint32_t)(10 + mat));
            if (use_biomes && !in_bleach_q) {
                float bw[3];
                world_biome_at(w->cfg.W, ((float)gx + 0.5f) * tile_w, ((float)gy + 0.5f) * tile_w, bw, NULL, NULL);
                // Sunlit Shallows shelter reefs gently (0.70x weathering), while Pelagic Gyre currents scour loose debris (1.25x; +60% in Super-Storm!)
                float storm_scour = shock_storm_now ? (0.60f * bw[0]) : 0.0f;
                float w_mult = 1.0f - 0.30f * bw[1] + 0.25f * bw[0] + storm_scour;
                erode_p = (uint32_t)fmaxf(4.0f, roundf((float)erode_p * w_mult));
            }
            if ((xorshift32(&w->rng) & 1023u) < erode_p) {
                w->matrix[i] = mat - 1;
                ledger_add_H(w, (double)MATRIX_POT);
            }
        }
    }

    if (!w->cfg.sw_B2_depletable) {
        double e_before = world_energy_chem(w);
        for (int k = 0; k < CHEM_K; k++) memcpy(w->chem[k], w->chem_clamp_ref[k], row_bytes);
        if (w->cfg.moving_patches) apply_patch_inflow(w, false);
        double e_after = world_energy_chem(w);
        w->ledger.R += (e_after - e_before);
    }
}

// =========================================================================
// Mutation Operator (Respects A2, A3, C1, Zero-Cost MARK Neutral Controls!)
// =========================================================================
static void mutate_genome(World *w, Genome *g) {
    float mu = w->cfg.sw_C1_mu;
    if (mu <= 0.0f) return;

    // 1. Always mutate zero-cost deletion-immune neutral MARK bank at matched rate!
    for (int m = 0; m < N_MARKS; m++) {
        if (rand01(&w->rng) < mu * 2.5f) {
            g->marks[m] += 0.15f * randn(&w->rng);
        }
    }

    // Track whether genome had EYE cells before mutations (for developmentally gated synaptogenesis!)
    bool had_eye = false;
    for (int i = 0; i < g->n_nodes; i++) if (g->nodes[i].type == CELL_EYE) { had_eye = true; break; }

    // 2. CTRNN synapse & tau mutations (Drake's Rule: constant per-genome budget independent of brain size H!)
    int H = g->n_hidden;
    float inv_h = 4.0f / (float)(H > 0 ? H : 4);
    float p_node = mu * inv_h;
    float p_syn  = 0.5f * mu * inv_h;
    float p_rec  = 0.5f * mu * inv_h * inv_h; // Cancels O(H^2) recurrent meltdown on big brains!
    for (int i = 0; i < H; i++) {
        if (rand01(&w->rng) < p_node) g->bias[i] = clampf(g->bias[i] + 0.25f * randn(&w->rng), -4.0f, 4.0f);
        if (rand01(&w->rng) < p_node) g->tau[i]  = clampf(g->tau[i] * expf(0.15f * randn(&w->rng)), 0.4f, 8.0f);
        for (int j = 0; j < MAX_SENS; j++) {
            if (w->cfg.sw_gated_eyes && !had_eye && j >= 2 && j <= 5) {
                g->w_in[i][j] = 0.0f;
                continue;
            }
            if (rand01(&w->rng) < p_syn) g->w_in[i][j] = clampf(g->w_in[i][j] + 0.30f * randn(&w->rng), -5.0f, 5.0f);
        }
        for (int k = 0; k < H; k++) {
            if (rand01(&w->rng) < p_rec) g->w_rec[i][k] = clampf(g->w_rec[i][k] + 0.30f * randn(&w->rng), -5.0f, 5.0f);
        }
    }
    for (int o = 0; o < MAX_OUTS; o++) {
        if (rand01(&w->rng) < mu * 0.6f) g->b_out[o] = clampf(g->b_out[o] + 0.25f * randn(&w->rng), -4.0f, 4.0f);
        for (int i = 0; i < H; i++) {
            if (rand01(&w->rng) < p_syn) g->w_out[o][i] = clampf(g->w_out[o][i] + 0.30f * randn(&w->rng), -5.0f, 5.0f);
        }
    }

    // 3. Body parameter mutations (enzymes, angles, armor, surface tag, repro threshold)
    if (rand01(&w->rng) < mu) g->surface_tag ^= (uint8_t)(1u << (xorshift32(&w->rng) & 7u));
    if (rand01(&w->rng) < mu) g->theta_rep = clampf(g->theta_rep * expf(0.10f * randn(&w->rng)), 60.0f, 260.0f);

    for (int i = 0; i < g->n_nodes; i++) {
        BlueprintNode *n = &g->nodes[i];
        if (rand01(&w->rng) < mu) {
            n->angle = clampf(n->angle + 0.20f * randn(&w->rng), -3.14159f, 3.14159f);
            n->rest_len = clampf(n->rest_len + 0.35f * randn(&w->rng), 8.6f, 11.2f);
        }
        if (n->type == CELL_GUT && rand01(&w->rng) < mu) {
            if (rand01(&w->rng) < 0.5f) n->param_a = (uint8_t)(xorshift32(&w->rng) % (CHEM_K - 1));
            else                        n->param_b = (uint8_t)(1 + (xorshift32(&w->rng) % (CHEM_K - 1)));
            if (!w->cfg.sw_X1_exploit && n->param_b <= n->param_a) {
                n->param_b = (uint8_t)((n->param_a + 1 < CHEM_K) ? (n->param_a + 1) : (CHEM_K - 1));
            }
        } else if (n->type == CELL_ARMOR && rand01(&w->rng) < mu) {
            int h = (int)n->param_a + ((xorshift32(&w->rng) & 1) ? 1 : -1);
            n->param_a = (uint8_t)(h < 1 ? 1 : (h > 8 ? 8 : h));
        } else if (n->type == CELL_FIN && rand01(&w->rng) < mu * 1.5f) {
            // Free evolvable fin morphology: param_a = span/size (1..8), param_b = cartilage stiffness (1..8)!
            if (rand01(&w->rng) < 0.5f) {
                int sp = (int)(n->param_a < 1 ? 4 : n->param_a) + ((xorshift32(&w->rng) & 1) ? 1 : -1);
                n->param_a = (uint8_t)(sp < 1 ? 1 : (sp > 8 ? 8 : sp));
            } else {
                int st = (int)(n->param_b < 1 ? 3 : n->param_b) + ((xorshift32(&w->rng) & 1) ? 1 : -1);
                n->param_b = (uint8_t)(st < 1 ? 1 : (st > 8 ? 8 : st));
            }
        } else if (n->type == CELL_TOXIN && rand01(&w->rng) < mu) {
            // Toxin gland: param_a = kin-immune chemotype tag (co-evolves with surface_tag!), param_b = potency (1..8)
            float r_tx = rand01(&w->rng);
            if (r_tx < 0.50f) {
                int pot = (int)(n->param_b < 1 ? 4 : n->param_b) + ((xorshift32(&w->rng) & 1) ? 1 : -1);
                n->param_b = (uint8_t)(pot < 1 ? 1 : (pot > 8 ? 8 : pot));
            } else if (r_tx < 0.80f) {
                n->param_a = g->surface_tag;
            } else {
                n->param_a ^= (uint8_t)(1u << (xorshift32(&w->rng) & 7u));
            }
        } else if (n->type == CELL_JAW && rand01(&w->rng) < mu) {
            if (rand01(&w->rng) < 0.6f) {
                n->param_a ^= (uint8_t)(1u << (xorshift32(&w->rng) & 7u)); // mutate target tag bit!
            } else {
                int wt = (int)(n->param_b == 0 ? 4 : n->param_b) + ((xorshift32(&w->rng) & 1) ? 1 : -1);
                n->param_b = (uint8_t)(wt < 1 ? 1 : (wt > 8 ? 8 : wt)); // mutate LMW specificity width w in [1..8]
            }
        } else if (n->type == CELL_MUSCLE && rand01(&w->rng) < mu * 0.5f) {
            n->param_a = (uint8_t)(xorshift32(&w->rng) % 3);
        }
    }

    // 4. Structural mutations (ONLY when A2 Expandable is ON!)
    // Decoupled structural exploration (~1.8x faster body-plan innovation while keeping neural weights at ~1/birth Eigen optimum)
    // + Ohno duplication-divergence: new GUT cells copy an existing parent enzyme 50% of the time (zero immediate alpha-split cliff!)
    if (w->cfg.sw_A2_expandable) {
        bool had_mus_before = false;
        for (int i = 0; i < g->n_nodes; i++) if (g->nodes[i].type == CELL_MUSCLE) had_mus_before = true;
        // Add / duplicate new body cell (with optional bilateral mirror!)
        // Structural body nodes (GUT/MUSCLE/JAW/ARMOR) are the only valid parents; EYE/BRAIN/FIN/TOXIN/CILIA are terminal organs!
        if (g->n_nodes < MAX_BLUEPRINT && rand01(&w->rng) < mu * 1.50f) {
            int struct_idx[MAX_BLUEPRINT], n_st = 0;
            for (int i = 0; i < g->n_nodes; i++) {
                int nt0 = g->nodes[i].type;
                if (nt0 == CELL_GUT || nt0 == CELL_MUSCLE || nt0 == CELL_JAW || nt0 == CELL_ARMOR) struct_idx[n_st++] = i;
            }
            int p = (n_st > 0) ? struct_idx[xorshift32(&w->rng) % (uint32_t)n_st] : 0;
            int t = (int)(xorshift32(&w->rng) % (uint32_t)CELL_TYPE_COUNT);
            if (!w->cfg.sw_B1_predation && t == CELL_JAW) t = CELL_GUT;
            if (!(w->cfg.sw_v5_flags & V5_TOXIN) && t == CELL_TOXIN) t = CELL_GUT;
            if (!(w->cfg.sw_v5_flags & V6_PURE_RFT) && t == CELL_CILIA) t = CELL_GUT;
            BlueprintNode nb;
            nb.parent   = (int8_t)p;
            nb.type     = (int8_t)t;
            if ((w->cfg.sw_v5_flags & V6_PURE_RFT) && t == CELL_MUSCLE) {
                nb.mirror = 0;
                nb.angle  = (p == 0) ? 3.14159265f : 0.0f;
            } else if (t == CELL_EYE) {
                float re = rand01(&w->rng);
                if (w->cfg.sw_radial_seg && re < 0.14f) {
                    nb.mirror = (xorshift32(&w->rng) & 1u) ? 3 : 4;
                    nb.angle  = (rand01(&w->rng) - 0.5f) * 3.2f;
                } else if (re < 0.94f) {
                    nb.mirror = 1; // Bilateral side-of-body stereo eyes (50% head-pole, 50% tail-pole so both head-first & tail-first swimmers see ahead!)
                    nb.angle  = (rand01(&w->rng) < 0.50f) ? (0.65f + rand01(&w->rng) * 0.65f)
                                                          : (1.85f + rand01(&w->rng) * 0.65f);
                } else {
                    nb.mirror = 0;
                    nb.angle  = (rand01(&w->rng) - 0.5f) * 1.4f;
                }
            } else if (t == CELL_BRAIN) {
                nb.mirror = 0; // Compact single midline neural ganglion (no wasted bilateral brain pair!)
                nb.angle  = (rand01(&w->rng) < 0.5f) ? 3.14159265f : ((rand01(&w->rng) - 0.5f) * 1.2f);
            } else if (t == CELL_FIN) {
                float rf = rand01(&w->rng);
                if (w->cfg.sw_radial_seg && rf < 0.10f) {
                    nb.mirror = (xorshift32(&w->rng) & 1u) ? 3 : 4;
                    nb.angle  = (rand01(&w->rng) - 0.5f) * 3.2f;
                } else if (rf < 0.65f) {
                    nb.mirror = 0; // Midline caudal/dorsal fluke aligned along spine!
                    nb.angle  = (rand01(&w->rng) - 0.5f) * 0.25f;
                } else {
                    nb.mirror = 1; // Paired bilateral pectoral/pelvic fins
                    nb.angle  = 0.70f + rand01(&w->rng) * 1.10f;
                }
            } else {
                if (w->cfg.sw_radial_seg && rand01(&w->rng) < 0.14f) {
                    nb.mirror = (xorshift32(&w->rng) & 1u) ? 3 : 4; // 3x or 4x radial ring!
                } else {
                    nb.mirror = (rand01(&w->rng) < 0.45f) ? 1 : 0;
                }
                nb.angle = (rand01(&w->rng) - 0.5f) * 3.2f;
            }
            nb.rest_len = 9.0f;
            if (t == CELL_GUT) {
                // Ohno duplication-divergence: 50% copy existing GUT enzyme, 50% innovate new reaction
                int gut_idx[MAX_BLUEPRINT], ngut = 0;
                for (int i = 0; i < g->n_nodes; i++) if (g->nodes[i].type == CELL_GUT) gut_idx[ngut++] = i;
                if (ngut > 0 && rand01(&w->rng) < 0.50f) {
                    int src_g = gut_idx[xorshift32(&w->rng) % (uint32_t)ngut];
                    nb.param_a = g->nodes[src_g].param_a;
                    nb.param_b = g->nodes[src_g].param_b;
                } else {
                    nb.param_a = (uint8_t)(xorshift32(&w->rng) % (CHEM_K - 1));
                    nb.param_b = (uint8_t)fminf(CHEM_K - 1, nb.param_a + 1);
                }
            } else {
                nb.param_a  = (t == CELL_ARMOR) ? 2
                            : (t == CELL_FIN)   ? (uint8_t)(1 + (xorshift32(&w->rng) & 7u))
                            : (t == CELL_TOXIN) ? g->surface_tag
                            : (t == CELL_JAW)   ? (uint8_t)(g->surface_tag ^ (1u << (xorshift32(&w->rng) & 7u)))
                            : (t == CELL_MUSCLE && g->nodes[p].type == CELL_MUSCLE) ? (uint8_t)((g->nodes[p].param_a + 1) % 3)
                            : (uint8_t)(xorshift32(&w->rng) % 3);
                nb.param_b  = (t == CELL_EYE)   ? 95
                            : (t == CELL_FIN)   ? (uint8_t)(1 + (xorshift32(&w->rng) & 7u))
                            : (t == CELL_TOXIN) ? (uint8_t)(1 + (xorshift32(&w->rng) & 7u))
                            : (t == CELL_JAW)   ? 4 : 1;
            }
            g->nodes[g->n_nodes++] = nb;
            if (blueprint_total_cells(g) > MAX_BODY_CELLS) g->n_nodes--;
        }
        // Hox-style Segment Duplication (copies a spine segment + up to 1 attached bilateral fin straight along spine!)
        if (w->cfg.sw_radial_seg && g->n_nodes >= 2 && g->n_nodes + 1 < MAX_BLUEPRINT && rand01(&w->rng) < mu * 0.65f) {
            int src = 1 + (int)(xorshift32(&w->rng) % (uint32_t)(g->n_nodes - 1));
            if (g->nodes[src].mirror == 0) {
                int saved_n = g->n_nodes;
                BlueprintNode seg = g->nodes[src];
                seg.parent = (int8_t)src;
                seg.angle  = 0.0f; // extend straight along spine
                if ((w->cfg.sw_v5_flags & V6_PURE_RFT) && seg.type == CELL_MUSCLE) {
                    seg.param_a = (uint8_t)((seg.param_a + 1) % 3); // distinct phase channel on Hox muscle dup!
                }
                int new_idx = g->n_nodes;
                g->nodes[g->n_nodes++] = seg;
                // Copy up to 1 bilateral appendage attached to src onto the duplicated segment!
                for (int i = 1; i < saved_n && g->n_nodes < MAX_BLUEPRINT; i++) {
                    if (g->nodes[i].parent == src && g->nodes[i].mirror == 1) {
                        BlueprintNode fin = g->nodes[i];
                        fin.parent = (int8_t)new_idx;
                        g->nodes[g->n_nodes++] = fin;
                        break;
                    }
                }
                if (blueprint_total_cells(g) > MAX_BODY_CELLS) g->n_nodes = saved_n;
            }
        }
        // Delete leaf node (keep n_nodes >= 1 and at least one trophic GUT/JAW cell!)
        if (g->n_nodes > 1 && rand01(&w->rng) < mu * 1.05f) {
            int del = 1 + (int)(xorshift32(&w->rng) % (uint32_t)(g->n_nodes - 1));
            bool has_child = false;
            int other_trophic = 0;
            for (int i = 0; i < g->n_nodes; i++) {
                if (g->nodes[i].parent == del) has_child = true;
                if (i != del && (g->nodes[i].type == CELL_GUT || g->nodes[i].type == CELL_JAW)) other_trophic++;
            }
            if (!has_child && other_trophic > 0) {
                for (int i = del; i < g->n_nodes - 1; i++) g->nodes[i] = g->nodes[i + 1];
                for (int i = 0; i < g->n_nodes - 1; i++) if (g->nodes[i].parent > del) g->nodes[i].parent--;
                g->n_nodes--;
            }
        }
        // Type flip on ANY node (including node 0!) so obligate carnivores can drop their root plant-GUT naturally,
        // while keeping node 0 structural (GUT/MUSCLE/JAW/ARMOR) and preserving >= 1 trophic organ!
        if (g->n_nodes > 1 && rand01(&w->rng) < mu * 0.95f) {
            int idx = (int)(xorshift32(&w->rng) % (uint32_t)g->n_nodes);
            int nt = (int)(xorshift32(&w->rng) % (uint32_t)CELL_TYPE_COUNT);
            if (!w->cfg.sw_B1_predation && nt == CELL_JAW) nt = CELL_MUSCLE;
            if (!(w->cfg.sw_v5_flags & V5_TOXIN) && nt == CELL_TOXIN) nt = CELL_MUSCLE;
            if (!(w->cfg.sw_v5_flags & V6_PURE_RFT) && nt == CELL_CILIA) nt = CELL_MUSCLE;
            bool idx_has_child = false;
            for (int i = 0; i < g->n_nodes; i++) if (g->nodes[i].parent == idx) { idx_has_child = true; break; }
            if ((idx == 0 || idx_has_child) &&
                (nt == CELL_EYE || nt == CELL_BRAIN || nt == CELL_FIN || nt == CELL_TOXIN || nt == CELL_CILIA)) {
                nt = (idx == 0) ? CELL_JAW : CELL_MUSCLE;
            }
            int trophic_after = (nt == CELL_GUT || nt == CELL_JAW) ? 1 : 0;
            for (int i = 0; i < g->n_nodes; i++) {
                if (i != idx && (g->nodes[i].type == CELL_GUT || g->nodes[i].type == CELL_JAW)) trophic_after++;
            }
            if (trophic_after > 0) {
                g->nodes[idx].type = (int8_t)nt;
                if (nt == CELL_GUT) {
                    g->nodes[idx].param_a = (uint8_t)(xorshift32(&w->rng) % (CHEM_K - 1));
                    g->nodes[idx].param_b = (uint8_t)((g->nodes[idx].param_a + 1 < CHEM_K) ? g->nodes[idx].param_a + 1 : CHEM_K - 1);
                } else if (nt == CELL_ARMOR) {
                    g->nodes[idx].param_a = 2;
                } else if (nt == CELL_FIN) {
                    g->nodes[idx].param_a = (uint8_t)(1 + (xorshift32(&w->rng) & 7u));
                    g->nodes[idx].param_b = (uint8_t)(1 + (xorshift32(&w->rng) & 7u));
                } else if (nt == CELL_TOXIN) {
                    g->nodes[idx].param_a = g->surface_tag;
                    g->nodes[idx].param_b = (uint8_t)(1 + (xorshift32(&w->rng) & 7u));
                } else if (nt == CELL_JAW) {
                    g->nodes[idx].param_a = (uint8_t)(g->surface_tag ^ (1u << (xorshift32(&w->rng) & 7u)));
                    g->nodes[idx].param_b = 4;
                } else if (nt == CELL_EYE) {
                    g->nodes[idx].param_b = 95;
                } else if (nt == CELL_MUSCLE && (w->cfg.sw_v5_flags & V6_PURE_RFT)) {
                    g->nodes[idx].mirror  = 0;
                    g->nodes[idx].param_a = (uint8_t)(xorshift32(&w->rng) % 3u);
                    g->nodes[idx].param_b = 1;
                    g->nodes[idx].angle   = (g->nodes[idx].parent == 0) ? 3.14159265f : 0.0f;
                }
            }
        }
        // Developmentally gated proprioceptive synaptogenesis (Arm U+): on first CELL_MUSCLE gain,
        // seed zero-mean random proprioceptive loop weights so CTRNN CPGs can form immediately!
        if ((w->cfg.sw_v5_flags & V6_PURE_RFT) && !had_mus_before) {
            bool has_mus_now = false;
            for (int i = 0; i < g->n_nodes; i++) if (g->nodes[i].type == CELL_MUSCLE) has_mus_now = true;
            if (has_mus_now) {
                for (int i = 0; i < g->n_hidden; i++) {
                    g->w_in[i][0] = randn(&w->rng) * 1.8f;
                    for (int oc = 0; oc < 3; oc++) g->w_out[oc][i] = randn(&w->rng) * 1.2f;
                }
            }
        }
        // 1-mutation NEAT BRAIN complexification: incoming w_in initialized small-random (respecting gated eyes),
        // while outgoing w_out & w_rec start at 0.0 -> zero disruption on birth #1, only 1 mutation needed to wire!
        int n_brain = 0;
        bool cur_has_eye = false;
        for (int i = 0; i < g->n_nodes; i++) {
            if (g->nodes[i].type == CELL_BRAIN) n_brain++;
            if (g->nodes[i].type == CELL_EYE)   cur_has_eye = true;
        }
        int target_h = 2 + 2 * n_brain;
        if (target_h > MAX_HIDDEN) target_h = MAX_HIDDEN;
        while (g->n_hidden < target_h) {
            int nh = g->n_hidden++;
            g->bias[nh] = 0.0f; // Zero DC bias -> no spontaneous circling in empty water!
            g->tau[nh]  = 0.85f;
            for (int j = 0; j < MAX_SENS; j++) {
                if (w->cfg.sw_gated_eyes && !cur_has_eye && j >= 2 && j <= 5) g->w_in[nh][j] = 0.0f;
                else if (j == 2 || j == 4) g->w_in[nh][j] = 1.60f * randn(&w->rng); // opponent stereo azimuth (zero-mean!)
                else if (j == 3 || j == 5) g->w_in[nh][j] = 0.45f * randn(&w->rng);
                else if (j == 8)           g->w_in[nh][j] = 0.0f; // no constant-1 drift
                else g->w_in[nh][j] = 0.22f * randn(&w->rng);
            }
            for (int k = 0; k < MAX_HIDDEN; k++) { g->w_rec[nh][k] = 0.0f; g->w_rec[k][nh] = 0.0f; }
            for (int o = 0; o < MAX_OUTS; o++)   g->w_out[o][nh] = 0.0f;
            // Zero-mean axonal sprouts onto supraspinal rudder/jaw/secretion channels (leaves h[0..1] CPG undisturbed!)
            g->w_out[7][nh] = (cur_has_eye ? 1.40f : 0.35f) * randn(&w->rng);
            g->w_out[3][nh] = 0.25f * randn(&w->rng);
            g->w_out[4][nh] = 0.20f * randn(&w->rng);
        }
        if (g->n_hidden > target_h) g->n_hidden = target_h;
    }

    // Developmentally gated eye synaptogenesis: keeps H=2 CPG untouched, seeds clean zero-mean opponent optic tectum on BRAIN h[2..H-1]!
    if (w->cfg.sw_gated_eyes) {
        bool has_eye = false;
        for (int i = 0; i < g->n_nodes; i++) if (g->nodes[i].type == CELL_EYE) { has_eye = true; break; }
        if (!had_eye && has_eye) {
            for (int i = 0; i < g->n_hidden; i++) {
                if (i >= 2) {
                    g->bias[i]    = 0.0f;
                    g->w_in[i][8] = 0.0f;
                    g->w_in[i][2] = 1.60f * randn(&w->rng);
                    g->w_in[i][3] = 0.45f * randn(&w->rng);
                    g->w_in[i][4] = 1.60f * randn(&w->rng);
                    g->w_in[i][5] = 0.45f * randn(&w->rng);
                    g->w_out[7][i] = 1.40f * randn(&w->rng);
                } else {
                    for (int j = 2; j <= 5; j++) g->w_in[i][j] = 0.0f; // zero CPG disruption on H=2!
                }
            }
        } else if (had_eye && !has_eye) {
            for (int i = 0; i < MAX_HIDDEN; i++)
                for (int j = 2; j <= 5; j++) g->w_in[i][j] = 0.0f;
        }
    }

    // 5. A3 Pleiotropy (smooth local coupling when eps > 0: body mutations perturb nearby CTRNN weights!)
    if (w->cfg.sw_A3_pleiotropy > 0.0f) {
        float eps = w->cfg.sw_A3_pleiotropy;
        for (int i = 0; i < g->n_hidden; i++) {
            float p = eps * 0.12f * randn(&w->rng);
            g->bias[i] = clampf(g->bias[i] + p, -4.0f, 4.0f);
            g->w_rec[i][(i + 1) % g->n_hidden] = clampf(g->w_rec[i][(i + 1) % g->n_hidden] + p, -5.0f, 5.0f);
        }
    }

    genome_compute_hashes(g);
}

// =========================================================================
// Main Step: Chemistry -> Spatial Hash -> Sensors & CTRNN -> Physics -> Eco
// =========================================================================
static void build_spatial_hash(World *w) {
    int hn = w->hash_n, hmask = hn - 1;
    for (int i = 0; i < hn * hn; i++) w->hash_head[i] = -1;
    float inv_cell = (float)hn / w->cfg.W;
    w->n_active_cells = 0;
    for (int oi = 0; oi < w->cfg.max_orgs; oi++) {
        Organism *o = &w->orgs[oi];
        if (!o->alive) continue;
        for (int k = 0; k < o->n_cells; k++) {
            int cid = o->cell_ids[k];
            PhysCell *c = &w->cells[cid];
            c->fx = 0.0f; c->fy = 0.0f;
            int hx = ((int)(c->x * inv_cell)) & hmask;
            int hy = ((int)(c->y * inv_cell)) & hmask;
            int h = hy * hn + hx;
            w->cell_next[cid] = w->hash_head[h];
            w->hash_head[h] = cid;
            w->n_active_cells++;
        }
    }
}

static inline float sample_chem_at(const World *w, int chem_k, float x, float y) {
    int gn = w->grid_n, gmask = gn - 1;
    int gx = ((int)(wrap_pos(x, w->cfg.W) * (float)gn / w->cfg.W)) & gmask;
    int gy = ((int)(wrap_pos(y, w->cfg.W) * (float)gn / w->cfg.W)) & gmask;
    return (float)w->chem[chem_k][gy * gn + gx];
}

static void step_sensors_and_ctrnn(World *w) {
    float W = w->cfg.W, dt = w->cfg.dt;
    int hn = w->hash_n, hmask = hn - 1;
    float inv_cell = (float)hn / W;

    // Precompute currently glowing (blooming or cradle) islands so EYE cells can visually spot distant oases across dark ocean!
    float bloom_x[16], bloom_y[16];
    int n_bloom = 0;
    int tps = w->grid_n / 32;
    for (int iy = 0; iy < tps; iy++) {
        for (int ix = 0; ix < tps; ix++) {
            float wx = 0.0f, wy = 0.0f;
            if (world_island_state(w, ix, iy, &wx, &wy) >= 1 && n_bloom < 16) {
                bloom_x[n_bloom] = wx;
                bloom_y[n_bloom] = wy;
                n_bloom++;
            }
        }
    }

    for (int oi = 0; oi < w->cfg.max_orgs; oi++) {
        Organism *o = &w->orgs[oi];
        if (!o->alive || o->n_cells == 0) continue;

        PhysCell *root = &w->cells[o->cell_ids[0]];
        // Compute current body heading from spine (cell 2 -> root) or root velocity
        if (o->n_cells >= 2) {
            // Find first non-eye child behind root (e.g., muscle spine)
            int back_idx = -1;
            for (int k = 1; k < o->n_cells; k++) {
                PhysCell *ck = &w->cells[o->cell_ids[k]];
                if (ck->side == 0 && ck->type != CELL_JAW) { back_idx = k; break; }
            }
            if (back_idx > 0) {
                PhysCell *bk = &w->cells[o->cell_ids[back_idx]];
                float dx = wrap_delta(root->x - bk->x, W);
                float dy = wrap_delta(root->y - bk->y, W);
                if (dx*dx + dy*dy > 1e-4f) o->heading = atan2f(dy, dx);
            }
        }
        float ch = cosf(o->heading), sh = sinf(o->heading);
        float lx = -sh, ly = ch; // Left unit vector

        // Collect bitmask of ALL unique chemical substrates across ALL GUT cells (multi-gut smell!)
        unsigned int gut_mask = 0;
        for (int k = 0; k < o->n_cells; k++) {
            if (w->cells[o->cell_ids[k]].type == CELL_GUT) {
                gut_mask |= (1u << (w->cells[o->cell_ids[k]].param_a % CHEM_K));
            }
        }
        if (gut_mask == 0) gut_mask = 1u; // fallback to C0 if gutless

        // Purely visual EYE sensors: spot nearby organisms (<=80 px, prox + surface tag) AND distant glowing blooming oases (<=260 px)!
        float prox_L = 0.0f, prox_R = 0.0f, tag_L = 0.0f, tag_R = 0.0f;
        for (int k = 0; k < o->n_cells; k++) {
            PhysCell *c = &w->cells[o->cell_ids[k]];
            if (c->type != CELL_EYE) continue;
            float ray_ang;
            if (c->side >= 2) {
                // Radial eye looks straight outward from body hub (360-degree vision!)
                ray_ang = atan2f(wrap_delta(c->y - root->y, W), wrap_delta(c->x - root->x, W));
            } else {
                // Anatomical gaze axis: follows parent segment outward axis (head-pole on root, tail-pole on tail)
                // and flips 180 deg when mounted rear-facing (|angle| > pi/2), so BOTH head-first AND tail-first swimmers see ahead!
                float p_ang = o->heading;
                int p_local = 0;
                for (int bi = 0; bi < o->n_bonds; bi++) {
                    if (o->bonds[bi].b == k) { p_local = o->bonds[bi].a; break; }
                }
                if (p_local > 0) {
                    const PhysCell *pc = &w->cells[o->cell_ids[p_local]];
                    for (int bi = 0; bi < o->n_bonds; bi++) {
                        if (o->bonds[bi].b == p_local) {
                            const PhysCell *gp = &w->cells[o->cell_ids[o->bonds[bi].a]];
                            float ddx = wrap_delta(pc->x - gp->x, W), ddy = wrap_delta(pc->y - gp->y, W);
                            if (ddx*ddx + ddy*ddy > 1e-4f) p_ang = atan2f(ddy, ddx);
                            break;
                        }
                    }
                }
                float bp_ang = (c->bp_idx >= 0 && c->bp_idx < o->g.n_nodes) ? o->g.nodes[c->bp_idx].angle : 0.0f;
                float gaze_axis = (cosf(bp_ang) >= 0.0f) ? p_ang : (p_ang + 3.14159265f);
                ray_ang = gaze_axis + (c->side != 0 ? (0.30f * (float)c->side) : 0.0f);
            }
            float rdx = cosf(ray_ang), rdy = sinf(ray_ang);
            float vis_mult = 1.0f;
            if (w->cfg.sw_v5_flags & V5_BIOMES) {
                float bw[3];
                world_biome_at(W, c->x, c->y, bw, NULL, NULL);
                vis_mult = 1.0f - 0.50f * bw[2]; // Murky Abyssal Trench drops visual range to 0.50x!
            }
            float max_r = ((c->param_b > 20) ? ((float)c->param_b * 1.85f) : 150.0f) * vis_mult;
            c->ray_dir_x = rdx; c->ray_dir_y = rdy;
            float best_d = max_r;
            float hit_tag_diff = 0.0f;

            // Sample spatial hash cells along vision cone (fast 3-step sweep)
            for (int step = 1; step <= 4; step++) {
                float dist = (max_r * 0.25f) * (float)step;
                float sx = wrap_pos(c->x + rdx * dist, W);
                float sy = wrap_pos(c->y + rdy * dist, W);
                int hx0 = ((int)(sx * inv_cell)) & hmask;
                int hy0 = ((int)(sy * inv_cell)) & hmask;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        int h = ((hy0 + dy) & hmask) * hn + ((hx0 + dx) & hmask);
                        for (int cid = w->hash_head[h]; cid >= 0; cid = w->cell_next[cid]) {
                            PhysCell *other = &w->cells[cid];
                            if (other->org_idx == oi || other->org_idx < 0) continue;
                            float odx = wrap_delta(other->x - c->x, W);
                            float ody = wrap_delta(other->y - c->y, W);
                            float d2 = odx*odx + ody*ody;
                            if (d2 >= best_d * best_d || d2 < 1e-4f) continue;
                            float d = sqrtf(d2);
                            float cos_a = (odx * rdx + ody * rdy) / d;
                            if (cos_a > 0.72f) { // ~44 deg half-cone
                                best_d = d;
                                uint8_t xtag = o->g.surface_tag ^ w->orgs[other->org_idx].g.surface_tag;
                                int pop = __builtin_popcount((unsigned int)xtag);
                                hit_tag_diff = 1.0f - (float)pop * 0.25f; // +1 kin, -1 foreign
                            }
                        }
                    }
                }
            }
            c->ray_hit_dist = best_d;
            float prox = 1.0f - (best_d / max_r);
            // Physical Coral Reef vision: dense secreted coral walls (mat >= 8) register as visible obstacles & occlude wisps!
            int reef_block_s = 5;
            if (w->cfg.sw_niche_struct) {
                int gn = w->grid_n, gmask = gn - 1;
                for (int s = 1; s <= 4; s++) {
                    float d = 30.0f * (float)s;
                    int gx = ((int)(wrap_pos(c->x + rdx * d, W) * (float)gn / W)) & gmask;
                    int gy = ((int)(wrap_pos(c->y + rdy * d, W) * (float)gn / W)) & gmask;
                    int64_t rm = w->matrix[gy * gn + gx];
                    if (rm >= 8) {
                        float wprox = (1.0f - d / 150.0f) * fminf(1.0f, (float)rm / 16.0f);
                        if (wprox > prox) { prox = wprox; c->ray_hit_dist = d; }
                        if (rm >= 12) { reef_block_s = s; break; }
                    }
                }
            }
            float oasis_glow = 0.0f;
            bool foreign_near = (prox >= 0.20f && hit_tag_diff < 0.25f);
            if (!foreign_near) {
                if (n_bloom > 0) {
                    // Archipelago visual beacon: spot glowing blooming oases up to 280 px away!
                    float max_od = 280.0f * vis_mult;
                    float best_od = max_od;
                    for (int bi = 0; bi < n_bloom; bi++) {
                        float odx = wrap_delta(bloom_x[bi] - c->x, W);
                        float ody = wrap_delta(bloom_y[bi] - c->y, W);
                        float d2 = odx * odx + ody * ody;
                        if (d2 >= best_od * best_od || d2 < 25.0f) continue;
                        float d = sqrtf(d2);
                        if ((odx * rdx + ody * rdy) / d > 0.76f) best_od = d;
                    }
                    if (best_od < max_od) oasis_glow = 0.90f * (1.0f - best_od / max_od);
                } else if (w->cfg.sw_inflow_mode != 0) {
                    // Open-Ocean / Wisp visual plankton spotting: 3-ray cone fan (0, +-0.22 rad) at 42..168 px so 40px wisps never slip between rays!
                    float best_c = 0.0f;
                    float fan_ang[3] = { 0.0f, -0.22f, 0.22f };
                    for (int fi = 0; fi < 3; fi++) {
                        float fa = ray_ang + fan_ang[fi];
                        float fdx = cosf(fa), fdy = sinf(fa);
                        for (int s = 1; s <= 4 && s < reef_block_s; s++) {
                            float d = 42.0f * vis_mult * (float)s;
                            float sx = c->x + fdx * d, sy = c->y + fdy * d;
                            float cs = 0.0f;
                            for (int ck = 0; ck < CHEM_K; ck++) {
                                if ((gut_mask & (1u << ck)) || ck == 6) cs += sample_chem_at(w, ck, sx, sy);
                            }
                            float weighted = cs * (1.28f - 0.16f * (float)s);
                            if (weighted > best_c) best_c = weighted;
                        }
                    }
                    if (best_c > 0.12f) oasis_glow = 0.98f * tanhf(best_c * 0.42f);
                }
            }
            c->last_act = (prox > oasis_glow * 0.55f) ? prox : (oasis_glow * 0.55f);
            float sig_tag = foreign_near ? hit_tag_diff : ((oasis_glow > 0.05f) ? oasis_glow : ((prox >= 0.35f) ? hit_tag_diff : 0.0f));
            if (c->side >= 2) {
                // Project radial eye onto body left/right hemisphere for steering!
                float rlat = rdx * lx + rdy * ly;
                if (rlat >= 0.0f) {
                    if (prox > prox_L) prox_L = prox;
                    if (fabsf(sig_tag) > fabsf(tag_L)) tag_L = sig_tag;
                }
                if (rlat <= 0.0f) {
                    if (prox > prox_R) prox_R = prox;
                    if (fabsf(sig_tag) > fabsf(tag_R)) tag_R = sig_tag;
                }
            } else {
                float rlat = (c->side == 0) ? (wrap_delta(c->x - root->x, W) * lx + wrap_delta(c->y - root->y, W) * ly) : 0.0f;
                if (c->side > 0 || (c->side == 0 && rlat >= -1.0f)) {
                    if (prox > prox_L) prox_L = prox;
                    if (fabsf(sig_tag) > fabsf(tag_L)) tag_L = sig_tag;
                }
                if (c->side < 0 || (c->side == 0 && rlat <= 1.0f)) {
                    if (prox > prox_R) prox_R = prox;
                    if (fabsf(sig_tag) > fabsf(tag_R)) tag_R = sig_tag;
                }
            }
        }

        // Microbial scalar local chemosensing ONLY (no free 32px stereo smell whiskers!):
        // Blind organisms feel food & carrion concentration at their own center (sens[1], sens[10]) -> orthokinesis or
        // temporal memory (CELL_BRAIN), while spatial steering from afar requires real CELL_EYE vision!
        float c0_here = 0.0f;
        for (int ck = 0; ck < CHEM_K; ck++) {
            if (gut_mask & (1u << ck)) c0_here += sample_chem_at(w, ck, root->x, root->y);
        }
        float d_here = sample_chem_at(w, 6, root->x, root->y);
        float c_int  = tanhf(log1pf(c0_here) * 0.45f);
        float d_int  = tanhf(log1pf(d_here) * 0.45f);
        float s0_val = 0.0f;
        bool has_act_hinge = false;
        if (w->cfg.sw_v5_flags & V6_PURE_RFT) {
            for (int hi = 0; hi < o->n_hinges; hi++) {
                const Hinge *hg = &o->hinges[hi];
                if (hg->muscle_out < 0) continue;
                const PhysCell *ca = &w->cells[o->cell_ids[hg->a]];
                const PhysCell *cb = &w->cells[o->cell_ids[hg->b]];
                const PhysCell *cc = &w->cells[o->cell_ids[hg->c]];
                float r1x = wrap_delta(ca->x - cb->x, W), r1y = wrap_delta(ca->y - cb->y, W);
                float r2x = wrap_delta(cc->x - cb->x, W), r2y = wrap_delta(cc->y - cb->y, W);
                float phi = atan2f(-(r1x * r2y - r1y * r2x), -(r1x * r2x + r1y * r2y));
                float bend0 = phi - hg->rest_phi;
                if (bend0 >  3.14159265f) bend0 -= 6.2831853f;
                if (bend0 < -3.14159265f) bend0 += 6.2831853f;
                s0_val = tanhf(1.8f * bend0);
                has_act_hinge = true;
                break;
            }
        }
        if (!has_act_hinge && (w->cfg.sw_v5_flags & V5_TOXIN)) {
            int gn = w->grid_n, gmask = gn - 1;
            int tgx = ((int)(root->x * (float)gn / W)) & gmask;
            int tgy = ((int)(root->y * (float)gn / W)) & gmask;
            int tidx = tgy * gn + tgx;
            if (w->toxin[tidx] > 0 && !org_is_toxin_immune(w, o, w->toxin_tag[tidx])) {
                s0_val = tanhf((float)w->toxin[tidx] * 0.25f);
            }
        }
        o->sens[0] = s0_val;
        o->sens[1] = c_int;
        // Retinal opponent stereo coding (invertible 1-to-1 (L-R, L+R) basis: zero circling bias, 1-synapse stereo steering!)
        o->sens[2] = prox_L - prox_R;
        o->sens[3] = clampf(prox_L + prox_R, 0.0f, 1.5f);
        o->sens[4] = tag_L - tag_R;
        o->sens[5] = clampf(tag_L + tag_R, -1.5f, 1.5f);
        o->sens[6] = clampf((float)(o->E / (double)o->g.theta_rep), 0.0f, 1.5f);
        o->sens[7] = tanhf(o->pain_accum * 0.25f);
        o->sens[8] = 1.0f; // bias
        if (w->cfg.sw_niche_struct) {
            int gn = w->grid_n, gmask = gn - 1;
            int rgx = ((int)(root->x * (float)gn / W)) & gmask;
            int rgy = ((int)(root->y * (float)gn / W)) & gmask;
            o->sens[9] = tanhf((float)w->matrix[rgy * gn + rgx] * 0.12f);
        } else {
            o->sens[9] = 0.0f;
        }
        o->sens[10] = d_int;
        o->pain_accum *= 0.6f;

        // CTRNN integration step (2nd-order midpoint RK2 under V6_PURE_RFT for exact O(dt^2) CPG phase convergence!)
        int H = o->g.n_hidden;
        float h_new[MAX_HIDDEN];
        if (w->cfg.sw_v5_flags & V6_PURE_RFT) {
            // Coupled 3x RK2 CTRNN + Galerkin RFT cycles (3.75x mechanical-to-ecological clock) run inside step_physics_and_predation!
            for (int i = 0; i < H; i++) h_new[i] = o->h[i];
        } else {
            for (int i = 0; i < H; i++) {
                float acc = o->g.bias[i];
                for (int j = 0; j < MAX_SENS; j++) acc += o->g.w_in[i][j] * o->sens[j];
                for (int k = 0; k < H; k++)        acc += o->g.w_rec[i][k] * o->h[k];
                float target = tanhf(acc);
                float alpha = clampf(dt / o->g.tau[i], 0.02f, 0.9f);
                h_new[i] = o->h[i] + alpha * (target - o->h[i]);
            }
        }
        for (int i = 0; i < H; i++) o->h[i] = h_new[i];

        for (int out_i = 0; out_i < MAX_OUTS; out_i++) {
            float acc = o->g.b_out[out_i];
            for (int i = 0; i < H; i++) acc += o->g.w_out[out_i][i] * o->h[i];
            o->out[out_i] = tanhf(acc);
        }
    }
}

// Shared physiological allocation helper (LMW F2 P1):
// Guilds: each distinct primary/crossfeed GUT edge (a < 6) is a guild; JAW + GUT(6->7) share the Carnivory guild (key=64).
// Allocation fraction x_g = count_g / total_trophic_cells; throughput multiplier = x_g^alpha (1.0 when alpha <= 0).
static double org_guild_alloc(const World *w, const Organism *o, int guild_key) {
    float alpha = w->cfg.sw_alloc_alpha;
    if (alpha <= 0.0f) return 1.0;
    int tot = 0, match = 0;
    for (int k = 0; k < o->n_cells; k++) {
        const PhysCell *c = &w->cells[o->cell_ids[k]];
        if (c->type == CELL_JAW) {
            tot++;
            if (guild_key == 64) match++;
        } else if (c->type == CELL_GUT) {
            int a = c->param_a % CHEM_K, b = c->param_b % CHEM_K;
            if (a == b) continue;
            int gk = (a == 6) ? 64 : (a * 8 + b);
            tot++;
            if (gk == guild_key) match++;
        }
    }
    if (tot <= 0 || match <= 0) return 0.0;
    if (match == tot) return 1.0;
    return pow((double)match / (double)tot, (double)alpha);
}

static inline void get_fluid_vel(const World *w, float x, float y, float *ux, float *uy) {
    *ux = 0.0f; *uy = 0.0f;
    if (w->cfg.sw_v5_flags & V5_BIOMES) {
        world_biome_at(w->cfg.W, x, y, NULL, ux, uy);
        if ((w->cfg.sw_v5_flags & V5_SHOCKS) && w->shock_type == SHOCK_STORM) {
            *ux *= -2.5f;
            *uy *= -2.5f;
        }
        if (w->cfg.sw_v5_flags & V6_PURE_RFT) {
            // Preserve exact per-ecological-tick ocean current drift under the 3.75x mechanical clock!
            *ux *= (1.0f / 3.75f);
            *uy *= (1.0f / 3.75f);
        }
    }
}

static inline void galerkin_rod_pass(const World *w, Organism *o, float h, const float *rmult, const uint8_t *inline_vert, int n_inline_verts, int dir) {
    float W = w->cfg.W;
    // Lighthill/Gray-Hancock fin-fold hydrodynamics: CELL_FIN mounted on a spine cell extends its planar fin-fold
    // blade area (increasing normal drag g_perp of its attached spine rod!) without adding a 1H passive whip cheat!
    // Wake shadowing caps effective fin span per cell at 10.0 so stacking 10 fins gives zero extra thrust!
    float cell_fin_sp[MAX_BODY_CELLS];
    for (int k = 0; k < o->n_cells; k++) cell_fin_sp[k] = 0.0f;
    for (int bi = 0; bi < o->n_bonds; bi++) {
        const Bond *fb = &o->bonds[bi];
        const PhysCell *fc = &w->cells[o->cell_ids[fb->b]];
        if (fc->type == CELL_FIN) {
            float spf = (float)((fc->param_a < 1) ? 4 : (fc->param_a > 8 ? 8 : fc->param_a));
            float stf = (float)((fc->param_b < 1) ? 3 : (fc->param_b > 8 ? 8 : fc->param_b));
            // Higher fin ray stiffness holds blade erect against flow (st=1..8 -> 0.55..1.25x effective blade!)
            cell_fin_sp[fb->a] += spf * (0.45f + 0.10f * stf);
        }
    }
    int start = (dir > 0) ? 0 : (o->n_bonds - 1);
    int end   = (dir > 0) ? o->n_bonds : -1;
    for (int bi = start; bi != end; bi += dir) {
        const Bond *b = &o->bonds[bi];
        PhysCell *ca = &w->cells[o->cell_ids[b->a]];
        PhysCell *cb = &w->cells[o->cell_ids[b->b]];
        bool off_axis_armor = (cb->type == CELL_ARMOR && (cb->side != 0 || (cb->bp_idx >= 0 && cb->bp_idx < o->g.n_nodes && fabsf(sinf(o->g.nodes[cb->bp_idx].angle)) > 0.35f)));
        if (b->stiffness < 8.0f ||
            cb->side != 0 || off_axis_armor ||
            ca->type == CELL_EYE || cb->type == CELL_EYE ||
            ca->type == CELL_BRAIN || cb->type == CELL_BRAIN ||
            ca->type == CELL_FIN || cb->type == CELL_FIN ||
            ca->type == CELL_TOXIN || cb->type == CELL_TOXIN ||
            ca->type == CELL_CILIA || cb->type == CELL_CILIA) continue;
        float dx = wrap_delta(cb->x - ca->x, W);
        float dy = wrap_delta(cb->y - ca->y, W);
        float dist = sqrtf(dx*dx + dy*dy) + 1e-6f;
        float tx = dx / dist, ty = dy / dist;
        float nx = -ty, ny = tx;
        float uax, uay, ubx, uby;
        get_fluid_vel(w, ca->x, ca->y, &uax, &uay);
        get_fluid_vel(w, cb->x, cb->y, &ubx, &uby);
        float rvax = ca->vx - uax, rvay = ca->vy - uay;
        float rvbx = cb->vx - ubx, rvby = cb->vy - uby;
        float vap = rvax * tx + rvay * ty, vbp = rvbx * tx + rvby * ty;
        float van = rvax * nx + rvay * ny, vbn = rvbx * nx + rvby * ny;
        float ma = ca->mass, mb = cb->mass;
        float rm = 0.5f * (rmult[b->a] + rmult[b->b]);
        // Parallel & normal slender-rod drag (Gray-Hancock RFT + fin-fold keel extension):
        //   - Bare fleshy body rod: rounded cylinder (g_par=0.012, g_perp=8.0 -> rapid 2H launch, dt/2 < 3%!)
        //   - Fin-fold keel (CELL_FIN on ca/cb): extends planar blade g_perp up to +28 while obeying exact Scallop Theorem on 1H!
        float fin_eff = fminf(10.0f, cell_fin_sp[b->a] + cell_fin_sp[b->b]);
        float arm_pa = 0.0f;
        if (ca->type == CELL_ARMOR) arm_pa += (float)((ca->param_a < 1) ? 3 : (ca->param_a > 6 ? 6 : ca->param_a));
        if (cb->type == CELL_ARMOR) arm_pa += (float)((cb->param_a < 1) ? 3 : (cb->param_a > 6 ? 6 : cb->param_a));
        float len_re = 1.0f + 0.14f * fminf(4.0f, (float)(n_inline_verts > 1 ? (n_inline_verts - 1) : 0));
        float draft_p = (inline_vert && inline_vert[b->a] && inline_vert[b->b]) ? 0.65f : 1.0f;
        float gp   = (0.012f * draft_p + 0.0045f * arm_pa + 0.0004f * fin_eff) * rm;
        float gn_d = (8.0f * len_re + 2.8f * fin_eff) * rm;
        float p11 = ma + (1.0f / 3.0f) * h * gp, p12 = (1.0f / 6.0f) * h * gp, p22 = mb + (1.0f / 3.0f) * h * gp;
        float pid = 1.0f / (p11 * p22 - p12 * p12);
        float vap_n = ( p22 * (ma * vap) - p12 * (mb * vbp)) * pid;
        float vbp_n = (-p12 * (ma * vap) + p11 * (mb * vbp)) * pid;
        float n11 = ma + (1.0f / 3.0f) * h * gn_d, n12 = (1.0f / 6.0f) * h * gn_d, n22 = mb + (1.0f / 3.0f) * h * gn_d;
        float nid = 1.0f / (n11 * n22 - n12 * n12);
        float van_n = ( n22 * (ma * van) - n12 * (mb * vbn)) * nid;
        float vbn_n = (-n12 * (ma * van) + n11 * (mb * vbn)) * nid;

        ca->vx = uax + vap_n * tx + van_n * nx;
        ca->vy = uay + vap_n * ty + van_n * ny;
        cb->vx = ubx + vbp_n * tx + vbn_n * nx;
        cb->vy = uby + vbp_n * ty + vbn_n * ny;
    }
}

static void step_physics_and_predation(World *w) {
    float W = w->cfg.W, dt = w->cfg.dt;
    int hn = w->hash_n, hmask = hn - 1;
    int gn = w->grid_n, gmask = gn - 1;
    float inv_cell = (float)hn / W;
    bool pure_rft = (w->cfg.sw_v5_flags & V6_PURE_RFT) != 0;

    // 1. Legacy v5 internal body forces (skipped when V6_PURE_RFT runs the 2-substep Arm U+ solver below!)
    if (!pure_rft) for (int oi = 0; oi < w->cfg.max_orgs; oi++) {
        Organism *o = &w->orgs[oi];
        if (!o->alive || o->n_cells == 0) continue;

        double work_cost = 0.0;

        // Spring-damper bonds + Resistive Force Theory anisotropic drag (gamma_perp = 3.2 * gamma_par!)
        for (int bi = 0; bi < o->n_bonds; bi++) {
            const Bond *b = &o->bonds[bi];
            PhysCell *ca = &w->cells[o->cell_ids[b->a]];
            PhysCell *cb = &w->cells[o->cell_ids[b->b]];
            float dx = wrap_delta(cb->x - ca->x, W);
            float dy = wrap_delta(cb->y - ca->y, W);
            float dist = sqrtf(dx*dx + dy*dy) + 1e-6f;
            float tx = dx / dist, ty = dy / dist;
            float nx = -ty, ny = tx;

            float rlen = b->rest_len;
            if (b->muscle_out >= 0 && o->n_hinges == 0) {
                float u = o->out[b->muscle_out];
                rlen *= (1.0f + 0.16f * u);
                work_cost += 0.0012 * (double)fabsf(u);
                // Do not overwrite cb->last_act here; needed for oscillatory |du| stroke below!
            }
            float stretch = dist - rlen;
            float rvx = cb->vx - ca->vx, rvy = cb->vy - ca->vy;
            float v_rel = rvx * tx + rvy * ty;
            // CFL-stable mass-scaled spring stiffness & damping: guarantees k_eff*dt^2/mu <= 0.46 << 2.0
            // for ALL cell masses (prevents explicit-Euler spring resonance on lightweight 0.25-mass BRAIN/EYE chains!)
            float mu_m = (ca->mass * cb->mass) / (ca->mass + cb->mass);
            float k_scale = fminf(1.0f, 2.0f * mu_m);
            float k_eff = b->stiffness * k_scale;
            float damp = 0.40f * sqrtf(k_eff * (2.0f * mu_m));
            float fmag = k_eff * stretch + damp * v_rel;
            float fx = fmag * tx, fy = fmag * ty;
            ca->fx += fx; ca->fy += fy;
            cb->fx -= fx; cb->fy -= fy;

            // Anisotropic fluid drag on propulsive spine blades (compact EYE/BRAIN/FIN stay out of bond-axis drag;
            // CELL_FIN applies true heading-aligned hydrofoil keel drag in Step 3 so lateral pectoral fins never act as parachutes!)
            bool is_blade = (b->stiffness >= 8.0f && ca->type != CELL_EYE && cb->type != CELL_EYE
                             && ca->type != CELL_BRAIN && cb->type != CELL_BRAIN
                             && ca->type != CELL_FIN && cb->type != CELL_FIN
                             && ca->type != CELL_TOXIN && cb->type != CELL_TOXIN);
            if (is_blade) {
                float mvx = 0.5f * (ca->vx + cb->vx);
                float mvy = 0.5f * (ca->vy + cb->vy);
                float v_par  = mvx * tx + mvy * ty;
                float v_perp = mvx * nx + mvy * ny;
                float g_par  = 0.010f;
                float g_perp = 4.80f;
                float dfx = -0.5f * (g_par * v_par * tx + g_perp * v_perp * nx);
                float dfy = -0.5f * (g_par * v_par * ty + g_perp * v_perp * ny);
                ca->fx += dfx; ca->fy += dfy;
                cb->fx += dfx; cb->fy += dfy;
            }
        }

        // Exact Newton-3rd-Law Angular Hinge Muscles (zero net force, zero net torque!)
        // Strict per-muscle power conservation: a single CELL_MUSCLE splits its torque & thrust across any
        // extra branching hinges it drives (mus_scale = min(1, n_mus / n_act_hng)), so 1M can never power 3H!
        int n_act_hng = 0, n_mus_cells = 0, first_hm = 0;
        unsigned int hm_mask = 0;
        for (int hi = 0; hi < o->n_hinges; hi++) {
            int mo = o->hinges[hi].muscle_out;
            if (mo >= 0) {
                if (n_act_hng == 0) first_hm = mo;
                hm_mask |= (1u << (mo & 3));
                n_act_hng++;
            }
        }
        bool has_multi_phase = (__builtin_popcount(hm_mask) >= 2);
        for (int k = 0; k < o->n_cells; k++) if (w->cells[o->cell_ids[k]].type == CELL_MUSCLE) n_mus_cells++;
        float mus_scale = (n_act_hng > n_mus_cells && n_act_hng > 0)
            ? ((float)n_mus_cells / (float)n_act_hng) : 1.0f;
        int steer_ch = (first_hm + 1) % 4;
        if (hm_mask & (1u << steer_ch)) {
            for (int c = 0; c < 4; c++) {
                if (!(hm_mask & (1u << c))) { steer_ch = c; break; }
            }
        }
        float steer_sig = o->out[steer_ch];
        bool use_stretch = (w->cfg.sw_v5_flags & V5_STRETCH) != 0;
        float prev_bend = 0.0f;
        for (int hi = 0; hi < o->n_hinges; hi++) {
            const Hinge *hg = &o->hinges[hi];
            PhysCell *ca = &w->cells[o->cell_ids[hg->a]];
            PhysCell *cb = &w->cells[o->cell_ids[hg->b]];
            PhysCell *cc = &w->cells[o->cell_ids[hg->c]];
            float r1x = wrap_delta(ca->x - cb->x, W), r1y = wrap_delta(ca->y - cb->y, W);
            float r2x = wrap_delta(cc->x - cb->x, W), r2y = wrap_delta(cc->y - cb->y, W);
            float l1 = sqrtf(r1x*r1x + r1y*r1y) + 1e-5f;
            float l2 = sqrtf(r2x*r2x + r2y*r2y) + 1e-5f;
            float cross = -(r1x * r2y - r1y * r2x);
            float dot   = -(r1x * r2x + r1y * r2y);
            float phi   = atan2f(cross, dot);

            float target_phi = hg->rest_phi;
            if (hg->muscle_out >= 0) {
                float u = o->out[hg->muscle_out];
                float du = fabsf(u - cb->last_act);
                float bend = phi - hg->rest_phi;
                if (bend >  3.14159265f) bend -= 6.2831853f;
                if (bend < -3.14159265f) bend += 6.2831853f;
                // Smooth myogenic-to-neural handoff across ALL 1H, 2H, 3H spines:
                //   - Steady brain or single-channel duplicated muscles: myo_w -> 1 drives a reflex wave
                //     AND preserves the parent's evolved 1H steering channel (steer_sig = out[(first_hm+1)%4])!
                //   - Multi-phase oscillating CTRNN (du >= 0.08, e.g. evolved CPG / TEST 2): myo_w -> 0 hands 100% control to direct RFT!
                float myo_w = (n_act_hng == 1 || !has_multi_phase) ? 1.0f : clampf(1.0f - 10.0f * du, 0.0f, 1.0f);
                float wave;
                if (use_stretch) {
                    // Purely local proprioceptive stretch-fatigue oscillator (ZERO global clock!):
                    // positive stretch-activation + slow fatigue + inhibitory anterior coupling (generates forward-propelling RFT wave!)
                    float st = w->hinge_stretch[oi][hi];
                    wave = tanhf(1.85f * bend - 1.55f * st - 0.85f * prev_bend);
                    w->hinge_stretch[oi][hi] = clampf(st + 0.14f * (bend - 0.15f * st), -1.5f, 1.5f);
                } else {
                    wave = sinf(0.15f * (float)w->step_count - (float)hi * 1.45f);
                }
                float myo_amp = use_stretch ? 0.50f : 1.05f;
                float myo_bend = (myo_amp * fabsf(u) * wave + 0.45f * steer_sig) * mus_scale;
                float ctrnn_bend = 1.15f * u * mus_scale;
                target_phi += clampf(myo_w * myo_bend + (1.0f - myo_w) * ctrnn_bend, -1.35f, 1.35f);
                double reflex_tax = (use_stretch && n_act_hng >= 2) ? (1.0 + 1.4 * (double)myo_w) : 1.0;
                work_cost += 0.0020 * reflex_tax * (double)(fabsf(u) * mus_scale);
                prev_bend = bend;
                if (n_act_hng == 0) cb->last_act = u;
            }
            float dphi = target_phi - phi;
            if (dphi >  3.14159265f) dphi -= 6.2831853f;
            if (dphi < -3.14159265f) dphi += 6.2831853f;
            float torque;
            bool is_fin_hinge = (hg->muscle_out < 0) &&
                (ca->type == CELL_FIN || cb->type == CELL_FIN || cc->type == CELL_FIN);
            if (is_fin_hinge) {
                // CFL-stable viscoelastic cartilage damping on passive FIN hinges -> zero Euler ringing at any stiffness!
                float v1x = ca->vx - cb->vx, v1y = ca->vy - cb->vy;
                float v2x = cc->vx - cb->vx, v2y = cc->vy - cb->vy;
                float phi_dot = ((v2x * (-r2y) + v2y * r2x) / (l2 * l2))
                              - ((v1x * (-r1y) + v1y * r1x) / (l1 * l1));
                float inv_I = 1.0f / (ca->mass * l1 * l1) + 1.0f / (cc->mass * l2 * l2)
                            + (1.0f / cb->mass) * (1.0f / l1 + 1.0f / l2) * (1.0f / l1 + 1.0f / l2);
                float k_cfl_max = 0.25f / (dt * dt * inv_I + 1e-6f);
                float k_eff = (hg->stiffness < k_cfl_max) ? hg->stiffness : k_cfl_max;
                float c_ang = 1.15f * sqrtf(k_eff / (inv_I + 1e-6f));
                torque = clampf(k_eff * dphi - c_ang * phi_dot, -350.0f, 350.0f);
            } else {
                torque = clampf(hg->stiffness * dphi, -350.0f, 350.0f);
            }

            // Unit perpendiculars r1_perp = (-r1y, r1x)/l1, r2_perp = (-r2y, r2x)/l2
            // Verify: d(phi)/d(a) moves ca along -r1_perp, cc along +r2_perp
            float fa_x = -(torque / l1) * (-r1y / l1);
            float fa_y = -(torque / l1) * ( r1x / l1);
            float fc_x =  (torque / l2) * (-r2y / l2);
            float fc_y =  (torque / l2) * ( r2x / l2);
            ca->fx += fa_x; ca->fy += fa_y;
            cc->fx += fc_x; cc->fy += fc_y;
            cb->fx -= (fa_x + fc_x); cb->fy -= (fa_y + fc_y);
        }

        if (o->n_cells >= 2) {
            int n_mus_b = 0;
            for (int bi = 0; bi < o->n_bonds; bi++) if (o->bonds[bi].muscle_out >= 0) n_mus_b++;
            float inv_mb = (n_mus_b > 0) ? (1.0f / (float)n_mus_b) : 1.0f;
            // Zero-Valley Strictly Monotonic Hydrodynamic Staircase:
            //   0H [1G-1M]:             ~83 px (clears escape velocity from 1G!)
            //   Fake fin [G-M-E/B]:     ~75 px (hm=-1 passive -> strictly SLOWER than [1G-1M], exploit dead!)
            //   1H [G-M-G] (1M):        ~94 px (clean step up from 0H; 1M hub exploit capped at ~42 px!)
            //   2H [G-M-M-G] (2M):      ~225 px (DC, keeps 1H steering!) -> ~369 px oscillating RFT wave!
            //   3H [G-M-M-M-G] (3M):    ~255-328 px (DC) -> ~452 px 3-phase traveling wave!
            if (n_act_hng >= 1) {
                // Real myogenic + RFT traveling-wave swimming with strict PER-MUSCLE power conservation:
                float k_scull = (n_act_hng == 1) ? 2.05f : (1.25f * mus_scale);
                for (int hi = 0; hi < o->n_hinges; hi++) {
                    const Hinge *hg = &o->hinges[hi];
                    if (hg->muscle_out < 0) continue;
                    PhysCell *ca = &w->cells[o->cell_ids[hg->a]];
                    PhysCell *cb = &w->cells[o->cell_ids[hg->b]];
                    PhysCell *cc = &w->cells[o->cell_ids[hg->c]];
                    float u_thr = o->out[hg->muscle_out];
                    float du = fabsf(u_thr - cb->last_act);
                    float myo_w = (n_act_hng == 1 || !has_multi_phase) ? 1.0f : clampf(1.0f - 10.0f * du, 0.0f, 1.0f);
                    float k_steer = (0.28f * myo_w) / (float)n_act_hng;
                    float stroke = (n_act_hng == 1)
                        ? (fabsf(u_thr) + clampf(du * 4.5f, 0.0f, 0.45f))
                        : (use_stretch
                            ? (myo_w * 1.15f * fabsf(u_thr) + clampf(du * 18.0f, 0.0f, 1.85f))
                            : (myo_w * 1.20f * fabsf(u_thr) + clampf(du * 16.0f, 0.0f, 1.65f)));
                    float dx = wrap_delta(ca->x - cc->x, W);
                    float dy = wrap_delta(ca->y - cc->y, W);
                    float dl = sqrtf(dx*dx + dy*dy) + 1e-5f;
                    float tx = dx / dl, ty = dy / dl;
                    float thrust = k_scull * stroke;
                    float steer  = k_steer * steer_sig;
                    ca->fx += 0.5f * tx * thrust - ty * steer;
                    ca->fy += 0.5f * ty * thrust + tx * steer;
                    cb->fx += 0.5f * tx * thrust;
                    cb->fy += 0.5f * ty * thrust;
                    if (k_steer > 0.0f) {
                        cc->fx += ty * steer;
                        cc->fy -= tx * steer;
                    }
                    cb->last_act = u_thr;
                    double reflex_tax = (use_stretch && n_act_hng >= 2) ? (1.0 + 1.4 * (double)myo_w) : 1.0;
                    work_cost += 0.0020 * reflex_tax * (double)(0.35f * thrust + fabsf(steer));
                }
            } else {
                float k_thr = 0.175f * inv_mb;
                float k_str = 0.14f  * inv_mb;
                for (int bi = 0; bi < o->n_bonds; bi++) {
                    const Bond *b = &o->bonds[bi];
                    if (b->muscle_out < 0) continue;
                    PhysCell *ca = &w->cells[o->cell_ids[b->a]];
                    PhysCell *cb = &w->cells[o->cell_ids[b->b]];
                    float dx = wrap_delta(ca->x - cb->x, W); // push from muscle tail toward parent head!
                    float dy = wrap_delta(ca->y - cb->y, W);
                    float dl = sqrtf(dx*dx + dy*dy) + 1e-5f;
                    float tx = dx / dl, ty = dy / dl;
                    float u_thr = o->out[b->muscle_out];
                    float u_str = o->out[(b->muscle_out + 1) % MAX_OUTS];
                    float thrust = k_thr * fabsf(u_thr);
                    float steer  = k_str * u_str;
                    ca->fx += tx * thrust - ty * steer;
                    ca->fy += ty * thrust + tx * steer;
                    if (k_str > 0.0f) {
                        cb->fx += ty * steer;
                        cb->fy -= tx * steer;
                    }
                    cb->last_act = u_thr;
                    work_cost += 0.0020 * (double)(thrust + fabsf(steer));
                }
            }
        }

        // Active jaw-clamping metabolic work (eliminates free-lunch always-open buzzsaw jaws!)
        if (o->out[3] > 0.0f) {
            float bite_act = clampf(o->out[3], 0.0f, 1.0f);
            for (int k = 0; k < o->n_cells; k++) {
                if (w->cells[o->cell_ids[k]].type == CELL_JAW) {
                    work_cost += 0.014 * (double)(bite_act * bite_act);
                }
            }
        }

        // Deduct exact mechanical work cost -> Heat H
        if (work_cost > 0.0) {
            o->E -= work_cost;
            ledger_add_H(w, work_cost);
        }
    }

    // 2. Pairwise soft-disk collisions + Physical Contact Predation (B1) + Horizontal Transfer (h)
    for (int oi = 0; oi < w->cfg.max_orgs; oi++) {
        Organism *o = &w->orgs[oi];
        if (!o->alive) continue;
        for (int k = 0; k < o->n_cells; k++) {
            int cid = o->cell_ids[k];
            PhysCell *c = &w->cells[cid];
            int hx0 = ((int)(c->x * inv_cell)) & hmask;
            int hy0 = ((int)(c->y * inv_cell)) & hmask;

            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int h = ((hy0 + dy) & hmask) * hn + ((hx0 + dx) & hmask);
                    for (int oid = w->hash_head[h]; oid >= 0; oid = w->cell_next[oid]) {
                        if (oid <= cid) continue; // Each pair once!
                        PhysCell *other = &w->cells[oid];
                        if (other->org_idx < 0) continue;
                        float ddx = wrap_delta(other->x - c->x, W);
                        float ddy = wrap_delta(other->y - c->y, W);
                        float rsum = c->radius + other->radius;
                        float d2 = ddx*ddx + ddy*ddy;
                        if (d2 >= rsum * rsum) continue;
                        float d = sqrtf(d2);
                        float nx = (d > 1e-4f) ? (ddx / d) : 1.0f;
                        float ny = (d > 1e-4f) ? (ddy / d) : 0.0f;
                        float overlap = rsum - d;
                        if (c->org_idx == other->org_idx) {
                            if (pure_rft) continue; // Handled every substep inside the 2-substep Arm U+ body solver!
                            // Internal self-repulsion keeps structural limbs cleanly separated without buzzing;
                            // soft flush EYE/BRAIN/TOXIN/CILIA stay gentle (0.6x) so they can never wedge a spine!
                            bool soft_self = (c->type == CELL_EYE || c->type == CELL_BRAIN || c->type == CELL_TOXIN || c->type == CELL_CILIA ||
                                              other->type == CELL_EYE || other->type == CELL_BRAIN || other->type == CELL_TOXIN || other->type == CELL_CILIA);
                            float rvn = (other->vx - c->vx) * nx + (other->vy - c->vy) * ny;
                            float k_rep = soft_self ? 0.6f : 5.5f;
                            float k_dmp = soft_self ? 0.2f : 1.1f;
                            float fm = k_rep * overlap - ((rvn < 0.0f) ? k_dmp * rvn : 0.0f);
                            float fx = fm * nx, fy = fm * ny;
                            c->fx -= fx; c->fy -= fy;
                            other->fx += fx; other->fy += fy;
                        } else {
                            // Overdamped positional soft-contact separation for foreign structural cells only:
                            // Flush sensory/neural organs (EYE/BRAIN) cannot act as space-hogging bumpers on biofilm mats!
                            bool c_soft = (c->type == CELL_EYE || c->type == CELL_BRAIN);
                            bool o_soft = (other->type == CELL_EYE || other->type == CELL_BRAIN);
                            if (!c_soft && !o_soft) {
                                float m_tot = c->mass + other->mass;
                                float wa = other->mass / m_tot, wb = c->mass / m_tot;
                                float sep = 0.25f * overlap;
                                c->x = wrap_pos(c->x - sep * wa * nx, W);
                                c->y = wrap_pos(c->y - sep * wa * ny, W);
                                other->x = wrap_pos(other->x + sep * wb * nx, W);
                                other->y = wrap_pos(other->y + sep * wb * ny, W);
                                float rvn = (other->vx - c->vx) * nx + (other->vy - c->vy) * ny;
                                if (rvn < 0.0f) {
                                    float imp = 0.35f * (-rvn);
                                    c->vx -= imp * wa * nx; c->vy -= imp * wa * ny;
                                    other->vx += imp * wb * nx; other->vy += imp * wb * ny;
                                }
                            }
                        }

                        // Foreign organism interaction!
                        if (c->org_idx != other->org_idx) {
                            Organism *oa = &w->orgs[c->org_idx];
                            Organism *ob = &w->orgs[other->org_idx];
                            if (!oa->alive || !ob->alive) continue;
                            if (oa->pain_accum < 1.0f) oa->pain_accum = fminf(1.0f, oa->pain_accum + 0.3f);
                            if (ob->pain_accum < 1.0f) ob->pain_accum = fminf(1.0f, ob->pain_accum + 0.3f);

                            // Physical Contact Predation (B1): JAW biting foreign cell!
                            if (w->cfg.sw_B1_predation) {
                                // Check both directions (c biting other, or other biting c)
                                for (int dir = 0; dir < 2; dir++) {
                                    PhysCell *atk_c = (dir == 0) ? c : other;
                                    PhysCell *vic_c = (dir == 0) ? other : c;
                                    Organism *atk = &w->orgs[atk_c->org_idx];
                                    Organism *vic = &w->orgs[vic_c->org_idx];
                                    if (!atk->alive || !vic->alive || atk_c->type != CELL_JAW) continue;
                                    float bite = atk->out[3];
                                    if (bite <= -0.1f) continue; // jaw closed
                                    // Biological satiation (Holling Type II, matching CELL_GUT e_max!): full-bellied predators stop surplus-killing!
                                    double atk_e_max = 120.0 + 35.0 * (org_struct_energy(w, atk) / (double)w->cfg.e_build);
                                    if (atk->E >= atk_e_max) continue;
                                    atk_c->last_act = 1.0f;

                                    // LMW Tag-Specificity Trade-Off: Hamming(jaw.tag, victim.surface_tag) <= w, eff = eta0 + 0.12 - 0.05*w!
                                    int w_tol = (atk_c->param_b == 0) ? 8 : (atk_c->param_b > 8 ? 8 : (int)atk_c->param_b);
                                    int ham = __builtin_popcount((unsigned int)(atk_c->param_a ^ vic->g.surface_tag));
                                    if (ham > w_tol) {
                                        double miss_rec = 0.25;
                                        atk->E -= miss_rec;
                                        ledger_add_H(w, miss_rec);
                                        continue;
                                    }

                                    // Positional Armor protection (strong direct shell hit, modest flank spill -> Turtle vs. Gazelle!)
                                    float local_armor = (vic_c->type == CELL_ARMOR) ? (float)vic_c->param_a : 0.0f;
                                    float org_armor = 0.0f;
                                    for (int vk = 0; vk < vic->n_cells; vk++) {
                                        const PhysCell *vc = &w->cells[vic->cell_ids[vk]];
                                        if (vc->type == CELL_ARMOR) org_armor += (float)vc->param_a;
                                    }
                                    double eff_armor = (local_armor > 0.0f)
                                        ? (2.35 * (double)local_armor)
                                        : (0.18 * (double)org_armor);
                                    // Defensive Nematocyst / Contact Venom check BEFORE bite completes:
                                    // Biting non-kin CELL_TOXIN triggers immediate jaw recoil (partial damage reduction + Newton-3rd-law separation + venom burn)!
                                    int max_pot = 0;
                                    uint8_t ven_tag = vic->g.surface_tag;
                                    if (w->cfg.sw_v5_flags & V5_TOXIN) {
                                        for (int vk = 0; vk < vic->n_cells; vk++) {
                                            PhysCell *vc = &w->cells[vic->cell_ids[vk]];
                                            if (vc->type != CELL_TOXIN) continue;
                                            if (!org_is_toxin_immune(w, atk, vc->param_a)) {
                                                int pot = (vc->param_b < 1) ? 4 : (vc->param_b > 8 ? 8 : (int)vc->param_b);
                                                if (pot > max_pot) { max_pot = pot; ven_tag = vc->param_a; }
                                                vc->last_act = 1.0f;
                                            }
                                        }
                                    }
                                    double eff_venom = (max_pot > 0) ? (0.35 + 0.18 * (double)max_pot) : 0.0;
                                    // Physical shelter cover from persistent biofilm/coral reef (saturating crevice cover, never invincible bunker!)
                                    int vgx = ((int)(vic_c->x * (float)gn / W)) & gmask;
                                    int vgy = ((int)(vic_c->y * (float)gn / W)) & gmask;
                                    double v_mat = (double)w->matrix[vgy * gn + vgx];
                                    double reef_cover = w->cfg.sw_niche_struct
                                        ? (2.65 * v_mat / (v_mat + 14.0)) : 0.0;
                                    // Shared physiological allocation scales bite power by (x_carn)^alpha!
                                    double carn_alloc = org_guild_alloc(w, atk, 64);
                                    double vic_struct = org_struct_energy(w, vic);
                                    double atk_m = org_struct_energy(w, atk) / (double)w->cfg.e_build;
                                    double vic_m = vic_struct / (double)w->cfg.e_build;
                                    double gape_mult = (double)clampf((float)pow(atk_m / fmax(1.0, vic_m), 0.38), 0.50f, 1.25f);
                                    // Physical Brain Vulnerability & Emergent Skull Shielding (v6.9.5, from C-F-L ORG_GANGLION):
                                    // Direct bites to an unshielded CELL_BRAIN deal 1.45x critical damage & concuss h[2..H-1];
                                    // tucking CELL_BRAIN adjacent to a CELL_ARMOR plate (<13 px) acts as a cranial skull shield!
                                    double brain_vuln = 1.0;
                                    if (vic_c->type == CELL_BRAIN) {
                                        bool skull_shield = false;
                                        for (int vk = 0; vk < vic->n_cells; vk++) {
                                            const PhysCell *vc = &w->cells[vic->cell_ids[vk]];
                                            if (vc->type != CELL_ARMOR) continue;
                                            float sdx = wrap_delta(vc->x - vic_c->x, W);
                                            float sdy = wrap_delta(vc->y - vic_c->y, W);
                                            if (sdx * sdx + sdy * sdy <= 169.0f) { skull_shield = true; break; }
                                        }
                                        if (!skull_shield) {
                                            brain_vuln = 1.45;
                                            for (int hh = 2; hh < vic->g.n_hidden; hh++) vic->h[hh] *= 0.25f;
                                        } else {
                                            for (int hh = 2; hh < vic->g.n_hidden; hh++) vic->h[hh] *= 0.85f;
                                        }
                                    }
                                    double raw_dmg = (18.0 + 22.0 * clampf(bite, 0.0f, 1.0f)) * carn_alloc * gape_mult * brain_vuln
                                                   / (1.0 + eff_armor + eff_venom + reef_cover);
                                    double recoil = 0.35 + 0.40 * (double)local_armor + 0.06 * (double)org_armor
                                                  + 0.40 * reef_cover;
                                    atk->E -= recoil;
                                    ledger_add_H(w, recoil);
                                    double vic_tot = vic->E + vic_struct;
                                    // Fatal strike consumes the entire prey carcass directly (exact ledger, zero wasted biomass!)
                                    double dmg = (raw_dmg >= vic->E) ? vic_tot : raw_dmg;
                                    if (dmg > vic_tot) dmg = vic_tot;
                                    if (dmg > 0.0) {
                                        // Realistic Lindeman trophic conversion (w=1 -> 60%, w=2 -> 52%, w=3 -> 44%, ..., prevents predator-overshoot extinctions!):
                                        // pred_eff == 0.0 runs the exact competitive-exclusion ("territorial murder") control!
                                        double spec_eff = 0.0;
                                        if (w->cfg.pred_eff > 0.0f) {
                                            spec_eff = (double)w->cfg.pred_eff * 0.72 + 0.10 - 0.08 * (double)(w_tol - 1);
                                            if (spec_eff < 0.12) spec_eff = 0.12;
                                            if (spec_eff > 0.62) spec_eff = 0.62;
                                        }
                                        double gain = spec_eff * dmg;
                                        double rem  = dmg - gain;
                                        atk->E += gain;
                                        atk->energy_from_pred += gain;
                                        vic->E -= dmg;
                                        vic->pain_accum += 4.0f;

                                        // Exact detritus + heat accounting for (1 - eff) * dmg:
                                        // 35% spills as C6 carrion (real scavenging), 65% dissipates as digestive waste heat H
                                        // (prevents w6 + GUT(6->7) from bypassing the jaw specificity trade-off!)
                                        int gx = ((int)(vic_c->x * (float)gn / W)) & gmask;
                                        int gy = ((int)(vic_c->y * (float)gn / W)) & gmask;
                                        int gidx_v = gy * gn + gx;
                                        // Undigestible shell/carapace waste from predation calcifies into reef matrix on battlegrounds!
                                        double mat_e = 0.0;
                                        if (w->cfg.sw_niche_struct && w->cfg.sw_B3_crossfeed && rem > 1.0) {
                                            double shell_frac = (org_armor > 0.0f) ? 0.35 : 0.06;
                                            int64_t mcap = world_matrix_cap_at(w, gx, gy);
                                            int64_t space = mcap - w->matrix[gidx_v];
                                            int64_t madd = (int64_t)floor((shell_frac * rem) / (double)MATRIX_POT);
                                            if (madd > 8) madd = 8;
                                            if (madd > space) madd = space;
                                            if (madd > 0) {
                                                w->matrix[gidx_v] += madd;
                                                mat_e = (double)(madd * MATRIX_POT);
                                            }
                                        }
                                        double rem_after = rem - mat_e;
                                        int64_t det = (int64_t)floor((0.35 * rem_after) / (double)CHEM_POT[6]);
                                        double det_e = (double)(det * CHEM_POT[6]);
                                        if (w->cfg.sw_B3_crossfeed) w->chem[6][gidx_v] += det;
                                        else                        ledger_add_S(w, det_e);
                                        ledger_add_H(w, rem_after - det_e);

                                        // Contact Venom burn + Newton-3rd-law recoil separation + defensive ink cloud!
                                        if (max_pot > 0) {
                                            double ven_dmg = 4.5 + 1.8 * (double)max_pot;
                                            if (ven_dmg > atk->E) ven_dmg = fmax(0.0, atk->E);
                                            if (ven_dmg > 0.0) {
                                                atk->E -= ven_dmg;
                                                atk->pain_accum += 6.0f;
                                                int64_t tdrop = (int64_t)floor(ven_dmg / (double)TOXIN_POT);
                                                if (tdrop > 2) tdrop = 2;
                                                int64_t tspace = TOXIN_MAX - w->toxin[gidx_v];
                                                if (tdrop > tspace) tdrop = tspace;
                                                if (tdrop > 0) {
                                                    w->toxin[gidx_v] += tdrop;
                                                    w->toxin_tag[gidx_v] = ven_tag;
                                                    ledger_add_H(w, ven_dmg - (double)(tdrop * TOXIN_POT));
                                                } else {
                                                    ledger_add_H(w, ven_dmg);
                                                }
                                            }
                                            // Exact Newton-3rd-law recoil separation between stinging victim & recoiling jaw!
                                            float sdx = wrap_delta(vic_c->x - atk_c->x, W);
                                            float sdy = wrap_delta(vic_c->y - atk_c->y, W);
                                            float sdist = sqrtf(sdx*sdx + sdy*sdy) + 1e-4f;
                                            float snx = sdx / sdist, sny = sdy / sdist;
                                            float msum = atk_c->mass + vic_c->mass;
                                            float imp_v = 0.65f + 0.12f * (float)max_pot;
                                            atk_c->vx -= imp_v * (vic_c->mass / msum) * snx;
                                            atk_c->vy -= imp_v * (vic_c->mass / msum) * sny;
                                            vic_c->vx += imp_v * (atk_c->mass / msum) * snx;
                                            vic_c->vy += imp_v * (atk_c->mass / msum) * sny;
                                        }

                                        if (vic->E <= 0.0) {
                                            kill_organism(w, vic_c->org_idx, false);
                                            w->total_pred_kills++;
                                        }
                                    }
                                }
                            }

                            // Optional horizontal gene blending (C1 h_mix analogue of Flow-Lenia mixing!)
                            if (w->cfg.sw_C1_h_mix > 0.0f && oa->alive && ob->alive &&
                                rand01(&w->rng) < w->cfg.sw_C1_h_mix * 0.02f) {
                                int hi = (int)(xorshift32(&w->rng) % (uint32_t)oa->g.n_hidden);
                                if (hi < ob->g.n_hidden) {
                                    for (int j = 0; j < MAX_SENS; j++) oa->g.w_in[hi][j] = ob->g.w_in[hi][j];
                                    oa->g.marks[0] = ob->g.marks[0];
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // 3a. Arm U+ Pure-Physics Locomotion Solver (V6_PURE_RFT): 3 coupled (RK2 CTRNN + 2-substep Galerkin RFT) cycles
    //     at dt_mech = 1.25 * dt (3.75x mechanical-to-ecological time scale -> real fish speed, ZERO k_scull, ZERO myo_w!)
    if (pure_rft) {
        const int   N_MECH   = 3;
        const float dt_mech  = 1.25f * dt;
        const float dt_sub   = 0.5f * dt_mech;
        const float dt_work  = dt_sub / (1.25f * (float)N_MECH);
        const float tau_s    = 0.55f, lam_s = 0.50f;
        const float s_dec    = expf(-lam_s * dt_sub / tau_s);
        const float s_gain   = (1.0f - s_dec) / lam_s;

        for (int oi = 0; oi < w->cfg.max_orgs; oi++) {
            Organism *o = &w->orgs[oi];
            if (!o->alive || o->n_cells == 0) continue;

            int n_struct = 0, n_arm_cells = 0, n_act_hng = 0, n_mus_cells = 0, n_jaw_cells = 0;
            for (int k = 0; k < o->n_cells; k++) {
                int ct = w->cells[o->cell_ids[k]].type;
                if (ct == CELL_ARMOR)  n_arm_cells++;
                if (ct == CELL_MUSCLE) n_mus_cells++;
                if (ct == CELL_JAW)    n_jaw_cells++;
                if (ct != CELL_EYE && ct != CELL_BRAIN && ct != CELL_FIN && ct != CELL_TOXIN && ct != CELL_CILIA) n_struct++;
            }
            for (int hi = 0; hi < o->n_hinges; hi++) if (o->hinges[hi].muscle_out >= 0) n_act_hng++;
            float mus_scale = (n_act_hng > n_mus_cells && n_act_hng > 0)
                ? ((float)n_mus_cells / (float)n_act_hng) : 1.0f;
            float arm_frac = (n_struct > 0) ? ((float)n_arm_cells / (float)n_struct) : 0.0f;
            bool bulky_body = (w->cfg.sw_niche_struct && n_struct >= 4);
            double work_cost = 0.0;

            // Active jaw-clamping metabolic cost (1x per step -> Heat H)
            if (n_jaw_cells > 0 && o->out[3] > 0.0f) {
                float bite_act = clampf(o->out[3], 0.0f, 1.0f);
                work_cost += 0.028 * (double)n_jaw_cells * (double)(bite_act * bite_act);
            }

            for (int mech = 0; mech < N_MECH; mech++) {
                // Lockstep proprioceptive bend sens[0] + 2nd-order midpoint RK2 CTRNN update!
                {
                    int H = o->g.n_hidden;
                    float steer_bias = 0.0f;
                    if (H > 2) {
                        float rs = 0.0f;
                        for (int hi_n = 2; hi_n < H; hi_n++) rs += o->g.w_out[7][hi_n] * o->h[hi_n];
                        steer_bias = 0.48f * tanhf(rs);
                    }
                    float b_act[2] = {0.0f, 0.0f};
                    int n_ba = 0;
                    for (int hi = 0; hi < o->n_hinges && n_ba < 2; hi++) {
                        const Hinge *hg = &o->hinges[hi];
                        if (hg->muscle_out < 0) continue;
                        const PhysCell *ca = &w->cells[o->cell_ids[hg->a]];
                        const PhysCell *cb = &w->cells[o->cell_ids[hg->b]];
                        const PhysCell *cc = &w->cells[o->cell_ids[hg->c]];
                        float r1x = wrap_delta(ca->x - cb->x, W), r1y = wrap_delta(ca->y - cb->y, W);
                        float r2x = wrap_delta(cc->x - cb->x, W), r2y = wrap_delta(cc->y - cb->y, W);
                        float phi = atan2f(-(r1x * r2y - r1y * r2x), -(r1x * r2x + r1y * r2y));
                        float bnd = phi - hg->rest_phi;
                        if (bnd >  3.14159265f) bnd -= 6.2831853f;
                        if (bnd < -3.14159265f) bnd += 6.2831853f;
                        b_act[n_ba++] = bnd;
                    }
                    if (n_ba > 0) {
                        // Gamma-efferent spindle co-activation (+ mid-body wave blend on 3H+ serial eels!)
                        float bend_fb = (n_act_hng >= 3 && n_ba >= 2) ? (0.72f * b_act[0] + 0.28f * b_act[1]) : b_act[0];
                        o->sens[0] = tanhf(1.8f * (bend_fb - steer_bias));
                    }
                    float sens_in[MAX_HIDDEN], h_mid[MAX_HIDDEN], h_new[MAX_HIDDEN];
                    for (int i = 0; i < H; i++) {
                        float acc = o->g.bias[i];
                        for (int j = 0; j < MAX_SENS; j++) acc += o->g.w_in[i][j] * o->sens[j];
                        sens_in[i] = acc;
                    }
                    for (int i = 0; i < H; i++) {
                        float acc = sens_in[i];
                        for (int k = 0; k < H; k++) acc += o->g.w_rec[i][k] * o->h[k];
                        float k1 = (tanhf(acc) - o->h[i]) / o->g.tau[i];
                        h_mid[i] = o->h[i] + 0.5f * dt_mech * k1;
                    }
                    for (int i = 0; i < H; i++) {
                        float acc = sens_in[i];
                        for (int k = 0; k < H; k++) acc += o->g.w_rec[i][k] * h_mid[k];
                        float k2 = (tanhf(acc) - h_mid[i]) / o->g.tau[i];
                        h_new[i] = clampf(o->h[i] + dt_mech * k2, -1.5f, 1.5f);
                    }
                    for (int i = 0; i < H; i++) o->h[i] = h_new[i];
                    for (int oo = 0; oo < MAX_OUTS; oo++) {
                        float sum = o->g.b_out[oo];
                        for (int i = 0; i < H; i++) sum += o->g.w_out[oo][i] * o->h[i];
                        o->out[oo] = tanhf(sum);
                    }
                }
                for (int sub = 0; sub < 2; sub++) {
                float rmult[MAX_BODY_CELLS];
                for (int k = 0; k < o->n_cells; k++) {
                    PhysCell *c = &w->cells[o->cell_ids[k]];
                    c->fx = 0.0f; c->fy = 0.0f;
                    rmult[k] = 1.0f;
                    if (w->cfg.sw_niche_struct) {
                        int gx = ((int)(c->x * (float)gn / W)) & gmask;
                        int gy = ((int)(c->y * (float)gn / W)) & gmask;
                        int gidx = gy * gn + gx;
                        int64_t mat = w->matrix[gidx];
                        if (mat > 0) {
                            if (mat < 6) {
                                rmult[k] = 1.0f + 0.03f * (float)mat;
                            } else {
                                float cell_exp = (c->type == CELL_ARMOR) ? 0.0f : (1.0f - 0.85f * arm_frac);
                                rmult[k] = bulky_body
                                    ? (1.0f + 0.05f * (float)mat + cell_exp * (0.15f + 0.18f * (float)(mat - 5)))
                                    : (1.0f + 0.05f * (float)mat);
                            }
                            if (bulky_body && c->type != CELL_ARMOR && mat >= 10) {
                                float wall_push = 0.35f * (1.0f - 0.85f * arm_frac);
                                int64_t mxp = w->matrix[gy * gn + ((gx + 1) & gmask)];
                                int64_t mxm = w->matrix[gy * gn + ((gx - 1) & gmask)];
                                int64_t myp = w->matrix[((gy + 1) & gmask) * gn + gx];
                                int64_t mym = w->matrix[((gy - 1) & gmask) * gn + gx];
                                c->fx += wall_push * (float)(mxm - mxp);
                                c->fy += wall_push * (float)(mym - myp);
                            }
                            if (mech == 0 && sub == 0 && c->type == CELL_JAW && o->out[3] > 0.25f && ((w->step_count + oi) % 3) == 0) {
                                w->matrix[gidx] = mat - 1;
                                ledger_add_H(w, (double)MATRIX_POT);
                                c->last_act = 1.0f;
                            }
                        }
                    }
                }

                // Internal self-repulsion (prevents scissor-fold exploits across all body shapes!)
                for (int k1 = 0; k1 < o->n_cells; k1++) {
                    PhysCell *c1 = &w->cells[o->cell_ids[k1]];
                    for (int k2 = k1 + 1; k2 < o->n_cells; k2++) {
                        PhysCell *c2 = &w->cells[o->cell_ids[k2]];
                        float ddx = wrap_delta(c2->x - c1->x, W);
                        float ddy = wrap_delta(c2->y - c1->y, W);
                        float rsum = c1->radius + c2->radius;
                        float d2 = ddx*ddx + ddy*ddy;
                        if (d2 >= rsum * rsum) continue;
                        float d = sqrtf(d2);
                        float nx = (d > 1e-4f) ? (ddx / d) : 1.0f;
                        float ny = (d > 1e-4f) ? (ddy / d) : 0.0f;
                        float ov = rsum - d;
                        bool soft_s = (c1->type == CELL_EYE || c1->type == CELL_BRAIN || c1->type == CELL_FIN || c1->type == CELL_TOXIN || c1->type == CELL_CILIA ||
                                       c2->type == CELL_EYE || c2->type == CELL_BRAIN || c2->type == CELL_FIN || c2->type == CELL_TOXIN || c2->type == CELL_CILIA);
                        float rvn = (c2->vx - c1->vx) * nx + (c2->vy - c1->vy) * ny;
                        float k_rep = soft_s ? 0.6f : 5.5f;
                        float k_dmp = soft_s ? 0.2f : 1.1f;
                        float fm = k_rep * ov - ((rvn < 0.0f) ? k_dmp * rvn : 0.0f);
                        c1->fx -= fm * nx; c1->fy -= fm * ny;
                        c2->fx += fm * nx; c2->fy += fm * ny;
                    }
                }

                // Bond springs + Slip-Limited Low-Re CELL_CILIA propulsion
                for (int bi = 0; bi < o->n_bonds; bi++) {
                    const Bond *b = &o->bonds[bi];
                    PhysCell *ca = &w->cells[o->cell_ids[b->a]];
                    PhysCell *cb = &w->cells[o->cell_ids[b->b]];
                    float dx = wrap_delta(cb->x - ca->x, W);
                    float dy = wrap_delta(cb->y - ca->y, W);
                    float dist = sqrtf(dx*dx + dy*dy) + 1e-6f;
                    float tx = dx / dist, ty = dy / dist;
                    float rvx = cb->vx - ca->vx, rvy = cb->vy - ca->vy;
                    float v_rel = rvx * tx + rvy * ty;
                    float mu_m = (ca->mass * cb->mass) / (ca->mass + cb->mass);
                    float k_eff = fminf(b->stiffness, 0.25f * mu_m / (dt_sub * dt_sub));
                    float damp = 0.40f * sqrtf(k_eff * (2.0f * mu_m));
                    float fmag = k_eff * (dist - b->rest_len) + damp * v_rel;
                    ca->fx += fmag * tx; ca->fy += fmag * ty;
                    cb->fx -= fmag * tx; cb->fy -= fmag * ty;

                    if (cb->type == CELL_CILIA) {
                        // Slip-limited squirmer force pushing cb toward parent ca (+tx_c = ca - cb)
                        // plus slip-limited asymmetric ciliary steering (strictly gated by u_cil -> zero idle spin!)
                        float txc = -tx, tyc = -ty;
                        float nxc = -tyc, nyc = txc;
                        float ux, uy;
                        get_fluid_vel(w, cb->x, cb->y, &ux, &uy);
                        float v_par = (cb->vx - ux) * txc + (cb->vy - uy) * tyc;
                        float u_cil = fabsf(o->out[6]);
                        float f_cil = 0.22f * clampf(0.12f - v_par, 0.0f, 0.12f) * u_cil;
                        float v_turn = (ca->vx - cb->vx) * nxc + (ca->vy - cb->vy) * nyc;
                        float v_turn_tgt = 0.038f * o->out[7] * u_cil;
                        float f_str = 0.045f * clampf(v_turn_tgt - v_turn, -0.038f, 0.038f) * u_cil;
                        cb->fx += f_cil * txc - f_str * nxc;
                        cb->fy += f_cil * tyc - f_str * nyc;
                        ca->fx += f_str * nxc;
                        ca->fy += f_str * nyc;
                        cb->last_act = u_cil;
                        work_cost += (0.016 * (double)u_cil + 0.010 * fabs((double)f_str)) * (double)dt_work;
                    }
                }

                // Compute inline interior spine vertebrae for slender-body wake drafting (excludes blobs & lateral branches!)
                uint8_t inline_vert[MAX_BODY_CELLS];
                int n_inline_verts = 0;
                for (int k = 0; k < o->n_cells; k++) inline_vert[k] = 0;
                if (o->n_cells >= 4) {
                    int nb_cnt[MAX_BODY_CELLS];
                    int nb_idx[MAX_BODY_CELLS][2];
                    for (int k = 0; k < o->n_cells; k++) nb_cnt[k] = 0;
                    for (int bi = 0; bi < o->n_bonds; bi++) {
                        const Bond *b = &o->bonds[bi];
                        if (b->stiffness < 8.0f) continue;
                        const PhysCell *ca = &w->cells[o->cell_ids[b->a]];
                        const PhysCell *cb = &w->cells[o->cell_ids[b->b]];
                        if (ca->side != 0 || cb->side != 0) continue;
                        if (ca->type == CELL_EYE || cb->type == CELL_EYE || ca->type == CELL_BRAIN || cb->type == CELL_BRAIN ||
                            ca->type == CELL_FIN || cb->type == CELL_FIN || ca->type == CELL_TOXIN || cb->type == CELL_TOXIN ||
                            ca->type == CELL_CILIA || cb->type == CELL_CILIA) continue;
                        if (nb_cnt[b->a] < 2) nb_idx[b->a][nb_cnt[b->a]] = b->b;
                        nb_cnt[b->a]++;
                        if (nb_cnt[b->b] < 2) nb_idx[b->b][nb_cnt[b->b]] = b->a;
                        nb_cnt[b->b]++;
                    }
                    for (int k = 0; k < o->n_cells; k++) {
                        if (nb_cnt[k] != 2) continue;
                        const PhysCell *ck = &w->cells[o->cell_ids[k]];
                        const PhysCell *c1 = &w->cells[o->cell_ids[nb_idx[k][0]]];
                        const PhysCell *c2 = &w->cells[o->cell_ids[nb_idx[k][1]]];
                        float d1x = wrap_delta(c1->x - ck->x, W), d1y = wrap_delta(c1->y - ck->y, W);
                        float d2x = wrap_delta(c2->x - ck->x, W), d2y = wrap_delta(c2->y - ck->y, W);
                        float l1 = sqrtf(d1x*d1x + d1y*d1y) + 1e-5f;
                        float l2 = sqrtf(d2x*d2x + d2y*d2y) + 1e-5f;
                        if ((d1x * d2x + d1y * d2y) / (l1 * l2) < -0.45f) {
                            inline_vert[k] = 1;
                            n_inline_verts++;
                        }
                    }
                }

                // Unclipped CFL-safe viscoelastic hinges + additive zero-tax stretch-reflex + pure CTRNN CPG + 3H+ lamprey spinal relay!
                float prev_bend = 0.0f;
                float prev_act_bend = 0.0f, prev_u_mag = 0.0f;
                int act_hi = 0;
                for (int hi = 0; hi < o->n_hinges; hi++) {
                    const Hinge *hg = &o->hinges[hi];
                    PhysCell *ca = &w->cells[o->cell_ids[hg->a]];
                    PhysCell *cb = &w->cells[o->cell_ids[hg->b]];
                    PhysCell *cc = &w->cells[o->cell_ids[hg->c]];
                    float r1x = wrap_delta(ca->x - cb->x, W), r1y = wrap_delta(ca->y - cb->y, W);
                    float r2x = wrap_delta(cc->x - cb->x, W), r2y = wrap_delta(cc->y - cb->y, W);
                    float l1 = sqrtf(r1x*r1x + r1y*r1y) + 1e-5f;
                    float l2 = sqrtf(r2x*r2x + r2y*r2y) + 1e-5f;
                    float phi = atan2f(-(r1x * r2y - r1y * r2x), -(r1x * r2x + r1y * r2y));
                    float bend = phi - hg->rest_phi;
                    if (bend >  3.14159265f) bend -= 6.2831853f;
                    if (bend < -3.14159265f) bend += 6.2831853f;

                    float v1x = ca->vx - cb->vx, v1y = ca->vy - cb->vy;
                    float v2x = cc->vx - cb->vx, v2y = cc->vy - cb->vy;
                    float phi_dot = (r2x * v2y - r2y * v2x) / (l2 * l2) - (r1x * v1y - r1y * v1x) / (l1 * l1);

                    float target_phi = hg->rest_phi;
                    float a_cmd = 0.0f;
                    if (hg->muscle_out >= 0) {
                        float u_ch = o->out[hg->muscle_out % 3];
                        // Supraspinal reticulospinal tonic rudder (CELL_BRAIN h[2..H-1] only -> zero H=2 wobble!)
                        float steer_bias = 0.0f;
                        if (o->g.n_hidden > 2) {
                            float rs = 0.0f;
                            for (int hi_n = 2; hi_n < o->g.n_hidden; hi_n++) rs += o->g.w_out[7][hi_n] * o->h[hi_n];
                            steer_bias = 0.48f * tanhf(rs);
                        }
                        float bend_osc = bend - steer_bias;
                        float s_prev = w->hinge_stretch[oi][hi];
                        float wave = tanhf(4.6f * bend_osc - 3.8f * s_prev + 1.6f * prev_bend);
                        w->hinge_stretch[oi][hi] = clampf(s_prev * s_dec + bend_osc * s_gain, -1.5f, 1.5f);
                        float flex_gate = fmaxf(0.0f, o->out[5]);
                        // Lamprey spinal mechanosensory relay on midline posterior spine hinges (serial 3H-5H eels, 0 when u=0!)
                        bool midline_h = (ca->side == 0 && cb->side == 0 && cc->side == 0);
                        float spinal_relay = (midline_h && act_hi >= 2 && prev_u_mag > 0.02f)
                            ? (0.62f * tanhf(2.6f * prev_act_bend) * fminf(1.0f, 1.8f * prev_u_mag))
                            : 0.0f;
                        a_cmd = clampf((0.68f * flex_gate * wave + 1.15f * u_ch + spinal_relay) * mus_scale + steer_bias, -1.50f, 1.50f);
                        target_phi = hg->rest_phi + a_cmd;
                        cb->last_act = clampf(a_cmd, -1.0f, 1.0f);
                        if (midline_h) {
                            prev_act_bend = bend_osc;
                            prev_u_mag = fmaxf(fabsf(u_ch), 0.75f * prev_u_mag);
                            act_hi++;
                        }
                    }
                    if (hg->stiffness >= 40.0f) prev_bend = bend;

                    float diff = target_phi - phi;
                    if (diff >  3.14159265f) diff -= 6.2831853f;
                    if (diff < -3.14159265f) diff += 6.2831853f;

                    float inv_I = 1.0f / (ca->mass * l1 * l1)
                                + 1.0f / (cc->mass * l2 * l2)
                                + (1.0f / cb->mass) * (1.0f / l1 + 1.0f / l2) * (1.0f / l1 + 1.0f / l2);
                    float k_eff = fminf(hg->stiffness, 0.14f / (dt_sub * dt_sub * inv_I + 1e-6f));
                    bool is_fin_h = (ca->type == CELL_FIN || cb->type == CELL_FIN || cc->type == CELL_FIN);
                    float zeta = is_fin_h ? 1.15f : 0.55f;
                    float c_ang = zeta * sqrtf(k_eff / (inv_I + 1e-6f));
                    float torque = clampf(k_eff * diff - c_ang * phi_dot, -350.0f, 350.0f);

                    float fa_x = -(torque / l1) * (-r1y / l1);
                    float fa_y = -(torque / l1) * ( r1x / l1);
                    float fc_x =  (torque / l2) * (-r2y / l2);
                    float fc_y =  (torque / l2) * ( r2x / l2);
                    ca->fx += fa_x; ca->fy += fa_y;
                    cc->fx += fc_x; cc->fy += fc_y;
                    cb->fx -= (fa_x + fc_x); cb->fy -= (fa_y + fc_y);

                    if (hg->muscle_out >= 0) {
                        double mech_p = fmax(0.0, (double)(torque * phi_dot));
                        work_cost += (4.5e-4 * mech_p + 0.10 * fabs((double)a_cmd)) * (double)dt_work;
                    }
                }

                // Explicit force kick -> Strang-Split Symmetric Implicit Galerkin RFT -> Stokes/FIN drag -> position advance
                for (int k = 0; k < o->n_cells; k++) {
                    PhysCell *c = &w->cells[o->cell_ids[k]];
                    float inv_m = 1.0f / c->mass;
                    c->vx += dt_sub * c->fx * inv_m;
                    c->vy += dt_sub * c->fy * inv_m;
                }
                galerkin_rod_pass(w, o, 0.5f * dt_sub, rmult, inline_vert, n_inline_verts, +1);
                galerkin_rod_pass(w, o, 0.5f * dt_sub, rmult, inline_vert, n_inline_verts, -1);

                float ch_o = cosf(o->heading), sh_o = sinf(o->heading);
                float jaw_drag_add = 0.45f * clampf(o->out[3], 0.0f, 1.0f);
                for (int k = 0; k < o->n_cells; k++) {
                    PhysCell *c = &w->cells[o->cell_ids[k]];
                    float inv_m = 1.0f / c->mass;
                    float ux, uy;
                    get_fluid_vel(w, c->x, c->y, &ux, &uy);
                    float vx, vy;
                    if (c->type == CELL_FIN) {
                        int sp = (c->param_a < 1) ? 4 : (c->param_a > 8 ? 8 : (int)c->param_a);
                        float spf = (float)sp;
                        // Fin-fold blade hydrodynamics solved implicitly in galerkin_rod_pass on parent spine rod;
                        // lightweight fin membrane itself has low streamlined skin drag (zero 0H/1H exploit!).
                        float c_skin = 0.0080f * c->radius * (0.20f + 0.04f * spf) * rmult[k];
                        float damp = 1.0f / (1.0f + dt_sub * c_skin * inv_m);
                        vx = ux + (c->vx - ux) * damp;
                        vy = uy + (c->vy - uy) * damp;
                        float lvx = (c->vx - ux) * (-sh_o) + (c->vy - uy) * ch_o;
                        c->last_act = clampf(fabsf(lvx) * 0.65f, 0.0f, 1.0f);
                    } else {
                        float base_d = (c->type == CELL_BRAIN) ? 0.15f
                                     : (c->type == CELL_EYE)   ? 0.20f
                                     : (c->type == CELL_TOXIN) ? 0.30f
                                     : (c->type == CELL_CILIA) ? 0.50f
                                     : (c->type == CELL_ARMOR) ? (1.05f + 0.16f * (float)((c->param_a < 1) ? 2 : (c->param_a > 6 ? 6 : c->param_a)))
                                     : (c->type == CELL_JAW)   ? (1.0f + jaw_drag_add) : 1.0f;
                        float c_drag = 0.0080f * c->radius * base_d * (inline_vert[k] ? 0.42f : 1.0f) * rmult[k];
                        float damp = 1.0f / (1.0f + dt_sub * c_drag * inv_m);
                        vx = ux + (c->vx - ux) * damp;
                        vy = uy + (c->vy - uy) * damp;
                    }
                    float spd = sqrtf(vx * vx + vy * vy);
                    if (spd > 18.0f) { vx *= 18.0f / spd; vy *= 18.0f / spd; }
                    c->vx = vx; c->vy = vy;
                    c->x = wrap_pos(c->x + dt_sub * c->vx, W);
                    c->y = wrap_pos(c->y + dt_sub * c->vy, W);
                }
                }
            }
            if (work_cost > 0.0) {
                o->E -= work_cost;
                ledger_add_H(w, work_cost);
            }
        }
        return;
    }

    // 3b. Legacy v5 linear additive Stokes drag per cell + Biofilm/Coral Reef crevice viscosity & wall repulsion!
    for (int oi = 0; oi < w->cfg.max_orgs; oi++) {
        Organism *o = &w->orgs[oi];
        if (!o->alive) continue;
        int n_struct = 0;
        bool has_armor = false;
        for (int k = 0; k < o->n_cells; k++) {
            int ct = w->cells[o->cell_ids[k]].type;
            if (ct == CELL_ARMOR)  has_armor = true;
            if (ct != CELL_EYE && ct != CELL_BRAIN && ct != CELL_FIN && ct != CELL_TOXIN) n_struct++;
        }
        bool bulky_unarmored = (w->cfg.sw_niche_struct && n_struct >= 4 && !has_armor);
        float ch_o = cosf(o->heading), sh_o = sinf(o->heading);
        for (int k = 0; k < o->n_cells; k++) {
            PhysCell *c = &w->cells[o->cell_ids[k]];
            // Streamlined form drag for flush sensory/neural ganglia, toxin sacs & hydrofoil fins
            float base_drag = (c->type == CELL_BRAIN) ? 0.25f
                            : (c->type == CELL_EYE)   ? 0.35f
                            : (c->type == CELL_TOXIN) ? 0.30f
                            : (c->type == CELL_CILIA) ? 0.50f
                            : (c->type == CELL_ARMOR) ? (1.0f + 0.45f * (float)((c->param_a < 1) ? 3 : (c->param_a > 6 ? 6 : c->param_a)))
                            : (c->type == CELL_JAW)   ? (1.0f + 0.45f * clampf(o->out[3], 0.0f, 1.0f)) : 1.0f;
            float reef_mult = 1.0f;
            if (w->cfg.sw_niche_struct) {
                int gx = ((int)(c->x * (float)gn / W)) & gmask;
                int gy = ((int)(c->y * (float)gn / W)) & gmask;
                int gidx = gy * gn + gx;
                int64_t mat = w->matrix[gidx];
                if (mat > 0) {
                    // Bi-biome crevice physics: thin biofilm (mat 1-5) barely slows anyone (pelagic 2H swimmers cruise freely!),
                    // while dense coral atolls (mat >= 6) shelter compact/armored reef-dwellers & block bulky 2H cruisers!
                    if (mat < 6) {
                        reef_mult = 1.0f + 0.03f * (float)mat;
                    } else {
                        reef_mult = bulky_unarmored
                            ? (1.15f + 0.22f * (float)(mat - 5))
                            : (1.0f + 0.05f * (float)mat);
                    }
                    if (bulky_unarmored && mat >= 10) {
                        int64_t mxp = w->matrix[gy * gn + ((gx + 1) & gmask)];
                        int64_t mxm = w->matrix[gy * gn + ((gx - 1) & gmask)];
                        int64_t myp = w->matrix[((gy + 1) & gmask) * gn + gx];
                        int64_t mym = w->matrix[((gy - 1) & gmask) * gn + gx];
                        float gx_push = (float)(mxm - mxp);
                        float gy_push = (float)(mym - myp);
                        c->fx += 0.35f * gx_push;
                        c->fy += 0.35f * gy_push;
                    }
                    // Coral-cracking jaws: active jaws can mechanically break/tunnel coral walls (0 E rock-eating!)
                    if (c->type == CELL_JAW && o->out[3] > 0.25f && ((w->step_count + oi) % 3) == 0) {
                        w->matrix[gidx] = mat - 1;
                        ledger_add_H(w, (double)MATRIX_POT);
                        c->last_act = 1.0f;
                    }
                }
            }
            float c_drag = 0.0080f * c->radius * base_drag * reef_mult;
            float inv_m = 1.0f / c->mass;
            float ux = 0.0f, uy = 0.0f;
            if (w->cfg.sw_v5_flags & V5_BIOMES) {
                world_biome_at(W, c->x, c->y, NULL, &ux, &uy);
                if ((w->cfg.sw_v5_flags & V5_SHOCKS) && w->shock_type == SHOCK_STORM) {
                    ux *= -2.5f;
                    uy *= -2.5f;
                }
            }
            float vx, vy;
            if (c->type == CELL_FIN) {
                // 100% Purely Dissipative Local-Chord Resistive Force Theory (RFT) Hydrofoil!
                // ZERO artificial lift injection — strictly obeys |v_rel_after| <= |v_rel_before|!
                // param_a = span (1..8): blade area -> higher broadside paddle grip, traded off against wetted skin drag, mass & upkeep
                // param_b = stiffness (1..8): cartilage hinge rigidity -> passive feathering phase lag vs rigid keel tracking
                int sp = (c->param_a < 1) ? 4 : (c->param_a > 8 ? 8 : (int)c->param_a);
                float tx_f = ch_o, ty_f = sh_o;
                for (int bi = 0; bi < o->n_bonds; bi++) {
                    if (o->bonds[bi].b == k) {
                        const PhysCell *pc = &w->cells[o->cell_ids[o->bonds[bi].a]];
                        float bdx = wrap_delta(c->x - pc->x, W);
                        float bdy = wrap_delta(c->y - pc->y, W);
                        float bl = sqrtf(bdx*bdx + bdy*bdy);
                        if (bl > 1e-4f) { tx_f = bdx / bl; ty_f = bdy / bl; }
                        break;
                    }
                }
                float nx_f = -ty_f, ny_f = tx_f;
                float rvx = (c->vx - ux) + dt * c->fx * inv_m;
                float rvy = (c->vy - uy) + dt * c->fy * inv_m;
                float v_par  = rvx * tx_f + rvy * ty_f;
                float v_perp = rvx * nx_f + rvy * ny_f;
                // Wetted-area skin drag grows quadratically at huge spans; broadside RFT grip scales linearly (realistic 4-5:1 hydrofoil!)
                float spf = (float)sp;
                float c_par  = 0.0080f * c->radius * reef_mult * (0.30f + 0.06f * spf + 0.014f * spf * spf);
                float c_perp = 0.0080f * c->radius * reef_mult * (0.85f + 0.78f * spf);
                float d_par  = 1.0f / (1.0f + dt * c_par  * inv_m);
                float d_perp = 1.0f / (1.0f + dt * c_perp * inv_m);
                c->last_act = clampf(fabsf(v_perp) * (1.0f - d_perp) * 1.8f, 0.0f, 1.0f);
                v_par  *= d_par;
                v_perp *= d_perp;
                vx = ux + v_par * tx_f + v_perp * nx_f;
                vy = uy + v_par * ty_f + v_perp * ny_f;
            } else {
                float damp = 1.0f / (1.0f + dt * c_drag * inv_m);
                vx = ux + ((c->vx - ux) + dt * c->fx * inv_m) * damp;
                vy = uy + ((c->vy - uy) + dt * c->fy * inv_m) * damp;
            }
            float spd = sqrtf(vx * vx + vy * vy);
            if (spd > 18.0f) { vx *= 18.0f / spd; vy *= 18.0f / spd; }
            c->vx = vx; c->vy = vy;
            c->x = wrap_pos(c->x + dt * c->vx, W);
            c->y = wrap_pos(c->y + dt * c->vy, W);
        }
    }
}

// =========================================================================
// Modular Kin-Matched Recombination (Module A: V5_RECOMB)
// Splices 1 valid organ subtree + whole-neuron CTRNN row crossover from a
// nearby mature kin-compatible mate (<=48px, Hamming(tag)<=2). Zero energy delta!
// =========================================================================
static bool recombine_genome(World *w, int oi, Genome *child_g) {
    const Organism *o = &w->orgs[oi];
    if (o->n_cells == 0) return false;
    const PhysCell *root = &w->cells[o->cell_ids[0]];
    float W = w->cfg.W;
    int hn = w->hash_n, hmask = hn - 1;
    float inv_cell = (float)hn / W;
    int hx0 = ((int)(root->x * inv_cell)) & hmask;
    int hy0 = ((int)(root->y * inv_cell)) & hmask;

    // Scan local spatial neighborhood (+-4 tiles = ~40-50 px) for compatible mature mates
    int mate_idx = -1;
    int seen_mates[16];
    int n_seen = 0;
    for (int dy = -4; dy <= 4; dy++) {
        for (int dx = -4; dx <= 4; dx++) {
            int h = ((hy0 + dy) & hmask) * hn + ((hx0 + dx) & hmask);
            for (int cid = w->hash_head[h]; cid >= 0; cid = w->cell_next[cid]) {
                int mo = w->cells[cid].org_idx;
                if (mo < 0 || mo == oi) continue;
                bool dup = false;
                for (int s = 0; s < n_seen; s++) if (seen_mates[s] == mo) { dup = true; break; }
                if (dup) continue;
                const Organism *m = &w->orgs[mo];
                if (!m->alive || m->n_cells < m->target_cells || m->age < 60 || m->n_cells == 0) continue;
                int ham = __builtin_popcount((unsigned int)(o->g.surface_tag ^ m->g.surface_tag));
                if (ham > 2) continue;
                const PhysCell *mr = &w->cells[m->cell_ids[0]];
                float ddx = wrap_delta(mr->x - root->x, W);
                float ddy = wrap_delta(mr->y - root->y, W);
                if (ddx * ddx + ddy * ddy > 48.0f * 48.0f) continue;
                if (n_seen < 16) seen_mates[n_seen++] = mo;
                // Reservoir sample uniformly across compatible nearby mates
                if ((xorshift32(&w->rng) % (uint32_t)n_seen) == 0u) mate_idx = mo;
            }
        }
    }
    if (mate_idx < 0) return false;
    const Genome *mg = &w->orgs[mate_idx].g;

    // 1. Whole-neuron CTRNN row crossover (preserves functional hidden motifs!)
    int min_h = (child_g->n_hidden < mg->n_hidden) ? child_g->n_hidden : mg->n_hidden;
    for (int i = 0; i < min_h; i++) {
        if (xorshift32(&w->rng) & 1u) {
            child_g->bias[i] = mg->bias[i];
            child_g->tau[i]  = mg->tau[i];
            for (int j = 0; j < MAX_SENS; j++) child_g->w_in[i][j] = mg->w_in[i][j];
            for (int k = 0; k < min_h; k++)    child_g->w_rec[i][k] = mg->w_rec[i][k];
            for (int out_i = 0; out_i < MAX_OUTS; out_i++) child_g->w_out[out_i][i] = mg->w_out[out_i][i];
        }
    }
    if (xorshift32(&w->rng) & 1u) child_g->theta_rep = 0.5f * (child_g->theta_rep + mg->theta_rep);
    for (int k = 0; k < N_MARKS; k++) {
        if (xorshift32(&w->rng) & 1u) child_g->marks[k] = mg->marks[k];
    }

    // 2. Size-Neutral Homologous Organ Exchange from mate (zero runaway body-bloat ratchet!)
    //    - 80% size-neutral swap (Delta nodes = 0): replaces a non-root node (preferring leaves) with mate's node
    //    - 10% grow (+1 node) ONLY when child_g is strictly smaller than mate
    //    - 10% shrink (-1 leaf) ONLY when child_g is strictly larger than mate
    if (w->cfg.sw_A2_expandable && mg->n_nodes >= 2) {
        Genome saved = *child_g;
        int src = 1 + (int)(xorshift32(&w->rng) % (uint32_t)(mg->n_nodes - 1));
        int src_p = mg->nodes[src].parent;
        int8_t want_ptype = (src_p >= 0 && src_p < mg->n_nodes) ? mg->nodes[src_p].type : CELL_GUT;

        // Collect leaf indices in child_g
        int leaves[MAX_BLUEPRINT], nl = 0;
        for (int i = 1; i < child_g->n_nodes; i++) {
            bool has_c = false;
            for (int j = 0; j < child_g->n_nodes; j++) if (child_g->nodes[j].parent == i) { has_c = true; break; }
            if (!has_c) leaves[nl++] = i;
        }

        // Helper: homologous parent candidate in child_g
        int cands[MAX_BLUEPRINT], nc = 0;
        for (int i = 0; i < child_g->n_nodes; i++) {
            if (child_g->nodes[i].type == want_ptype) cands[nc++] = i;
        }

        float roll = rand01(&w->rng);
        if (roll < 0.10f && child_g->n_nodes < mg->n_nodes && child_g->n_nodes < MAX_BLUEPRINT) {
            // Bounded +1 graft (only when mate is larger!)
            int dst_p = (nc > 0) ? cands[xorshift32(&w->rng) % (uint32_t)nc]
                                 : (int)(xorshift32(&w->rng) % (uint32_t)child_g->n_nodes);
            BlueprintNode bn = mg->nodes[src];
            bn.parent = (int8_t)dst_p;
            child_g->nodes[child_g->n_nodes++] = bn;
        } else if (roll < 0.20f && child_g->n_nodes > mg->n_nodes && child_g->n_nodes > 2 && nl > 0) {
            // Bounded -1 leaf prune (only when mate is smaller!)
            int del = leaves[xorshift32(&w->rng) % (uint32_t)nl];
            for (int i = del; i < child_g->n_nodes - 1; i++) child_g->nodes[i] = child_g->nodes[i + 1];
            for (int i = 0; i < child_g->n_nodes - 1; i++) if (child_g->nodes[i].parent > del) child_g->nodes[i].parent--;
            child_g->n_nodes--;
        } else if (child_g->n_nodes >= 2) {
            // 80% strict size-neutral homologous node swap (Delta nodes == 0!)
            int dst = (nl > 0) ? leaves[xorshift32(&w->rng) % (uint32_t)nl]
                               : (1 + (int)(xorshift32(&w->rng) % (uint32_t)(child_g->n_nodes - 1)));
            bool dst_is_leaf = false;
            for (int k = 0; k < nl; k++) if (leaves[k] == dst) { dst_is_leaf = true; break; }
            int8_t keep_par = child_g->nodes[dst].parent;
            BlueprintNode bn = mg->nodes[src];
            if (dst_is_leaf) {
                // Re-parent leaf onto an earlier homologous parent (i < dst keeps strict topological growth order!)
                int valid_cands[MAX_BLUEPRINT], nvc = 0;
                for (int i = 0; i < dst; i++) {
                    if (child_g->nodes[i].type == want_ptype) valid_cands[nvc++] = i;
                }
                bn.parent = (nvc > 0) ? (int8_t)valid_cands[xorshift32(&w->rng) % (uint32_t)nvc] : keep_par;
            } else {
                bn.parent = keep_par;
            }
            child_g->nodes[dst] = bn;
        }

        // Validate body cell cap & trophic viability (>=1 GUT or JAW); revert body splice if invalid
        int n_trophic = 0;
        for (int i = 0; i < child_g->n_nodes; i++) {
            if (child_g->nodes[i].type == CELL_GUT || child_g->nodes[i].type == CELL_JAW) n_trophic++;
        }
        if (n_trophic <= 0 || blueprint_total_cells(child_g) > MAX_BODY_CELLS) {
            child_g->n_nodes = saved.n_nodes;
            memcpy(child_g->nodes, saved.nodes, sizeof(saved.nodes));
        } else {
            // Sync hidden count with BRAIN cells (inheriting mate's hidden weights if available!)
            int n_brain = 0;
            for (int i = 0; i < child_g->n_nodes; i++) if (child_g->nodes[i].type == CELL_BRAIN) n_brain++;
            int target_h = 2 + 2 * n_brain;
            if (target_h > MAX_HIDDEN) target_h = MAX_HIDDEN;
            while (child_g->n_hidden < target_h) {
                int nh = child_g->n_hidden++;
                if (nh < mg->n_hidden) {
                    child_g->bias[nh] = mg->bias[nh];
                    child_g->tau[nh]  = mg->tau[nh];
                    for (int j = 0; j < MAX_SENS; j++) child_g->w_in[nh][j] = mg->w_in[nh][j];
                    for (int k = 0; k < MAX_HIDDEN; k++) { child_g->w_rec[nh][k] = mg->w_rec[nh][k]; child_g->w_rec[k][nh] = mg->w_rec[k][nh]; }
                    for (int out_i = 0; out_i < MAX_OUTS; out_i++) child_g->w_out[out_i][nh] = mg->w_out[out_i][nh];
                } else {
                    child_g->bias[nh] = 0.0f; child_g->tau[nh] = 1.4f;
                    for (int j = 0; j < MAX_SENS; j++) child_g->w_in[nh][j] = 0.0f;
                    for (int k = 0; k < MAX_HIDDEN; k++) { child_g->w_rec[nh][k] = 0.0f; child_g->w_rec[k][nh] = 0.0f; }
                    for (int out_i = 0; out_i < MAX_OUTS; out_i++) child_g->w_out[out_i][nh] = 0.0f;
                }
            }
            if (child_g->n_hidden > target_h) child_g->n_hidden = target_h;
        }
    }

    genome_compute_hashes(child_g);
    w->total_recombs++;
    return true;
}

// =========================================================================
// Metabolism, Maintenance, Growth, Reproduction & Death (Exact Ledger!)
// =========================================================================
static void step_ecology(World *w) {
    float W = w->cfg.W;
    int alive_now = 0;
    for (int i = 0; i < w->cfg.max_orgs; i++) if (w->orgs[i].alive) alive_now++;
    // Randomize ecology/reproduction scan start each step so low slot indices never monopolize freed birth slots!
    int scan_rot = (w->cfg.max_orgs > 0) ? (int)(xorshift32(&w->rng) % (uint32_t)w->cfg.max_orgs) : 0;
    for (int idx = 0; idx < w->cfg.max_orgs; idx++) {
        int oi = idx + scan_rot;
        if (oi >= w->cfg.max_orgs) oi -= w->cfg.max_orgs;
        Organism *o = &w->orgs[oi];
        if (!o->alive) continue;
        o->age++;

        // 1. GUT enzyme metabolism (with mass-scaled fat-storage cap, rate-yield trade-off & LMW F2 shared allocation x^alpha!)
        double body_mass_eq = org_struct_energy(w, o) / (double)w->cfg.e_build;
        double e_max = 120.0 + 35.0 * body_mass_eq;
        bool ate_this_step = false;
        for (int k = 0; k < o->n_cells; k++) {
            if (o->E >= e_max) break;
            PhysCell *c = &w->cells[o->cell_ids[k]];
            if (c->type != CELL_GUT) continue;
            int a = c->param_a % CHEM_K;
            int b = c->param_b % CHEM_K;
            if (a == b) continue;
            if (!w->cfg.sw_X1_exploit && CHEM_POT[a] <= CHEM_POT[b]) continue;

            int gn = w->grid_n, gmask = gn - 1;
            int gx = ((int)(c->x * (float)gn / W)) & gmask;
            int gy = ((int)(c->y * (float)gn / W)) & gmask;
            int gidx = gy * gn + gx;
            int64_t avail = w->chem[a][gidx];
            if (avail <= 0) { c->last_act *= 0.8f; continue; }

            int prod_b = (b == 6 && a < 5) ? 7 : b; // Plant fermentation shortcuts excrete inert waste C7, never fake animal carrion C6!
            int delta = prod_b - a;
            // True Pfeiffer/Schuster Rate-Yield Trade-Off:
            //   - Stepwise redox (delta == 1: C0->C1->C2->...->C7): 100% yield (2.0 E/mol, max 2 mol/step -> 4.0 E/step)
            //     Wins on lean wisps & builds deep multi-step cross-feeding food webs!
            //   - Fast fermentation shortcut (delta >= 2: e.g. C0->C7): faster max uptake (3 mol/step) at lower yield (1.4 E/mol -> 4.2 E/step)
            //     Only beats stepwise on super-rich >=3 mol/tile blooms; wastes remaining potential as Heat H!
            int64_t max_f = (delta == 1) ? 2 : 3;
            int64_t f = (avail < max_f) ? avail : max_f;
            w->chem[a][gidx] -= f;
            if (w->cfg.sw_B3_crossfeed) w->chem[prod_b][gidx] += f;
            else                        ledger_add_S(w, (double)(f * CHEM_POT[prod_b]));

            if (CHEM_POT[a] > CHEM_POT[prod_b]) {
                double dE_tot = (double)(f * (CHEM_POT[a] - CHEM_POT[prod_b]));
                double yield_per = (delta == 1) ? 2.0 : 1.4;
                double e_raw = (double)f * yield_per;
                if (e_raw > dE_tot) e_raw = dE_tot;
                int gkey = (a == 6) ? 64 : (a * 8 + b);
                double alloc_mult = org_guild_alloc(w, o, gkey);
                double e_cap = e_raw * alloc_mult;
                o->E += e_cap;
                o->energy_from_chem += e_cap;
                ledger_add_H(w, dE_tot - e_cap);
            } else {
                // Planted X1 uphill exploit: creates energy logged explicitly in X!
                int64_t gain = f * (CHEM_POT[b] - CHEM_POT[a]);
                o->E += (double)gain;
                w->ledger.X += (double)(2 * gain);
            }
            c->last_act = 1.0f;
            ate_this_step = true;
        }

        // 1b. Persistent Niche Construction: Biofilm mucus while grazing & Calcified Coral Reefs (ARMOR) via out[4]!
        //     When V5_BIOMES is active, dense calcified coral reefs (mat 6..24) are physically confined to the sunlit
        //     Coral Shelf biome (bw[1] > 0.25), keeping the deep Pelagic Gyre & Abyss permanently open (cap 4)!
        if (w->cfg.sw_niche_struct) {
            int gn = w->grid_n, gmask = gn - 1;
            bool use_biomes = (w->cfg.sw_v5_flags & V5_BIOMES) != 0;
            float sec = o->out[4];
            if (sec > 0.0f && (o->age % 8) == 0 && o->E > 32.0) {
                for (int k = 0; k < o->n_cells; k++) {
                    PhysCell *c = &w->cells[o->cell_ids[k]];
                    if (c->type != CELL_ARMOR) continue;
                    int gx = ((int)(c->x * (float)gn / W)) & gmask;
                    int gy = ((int)(c->y * (float)gn / W)) & gmask;
                    int gidx = gy * gn + gx;
                    int64_t mat_cap = world_matrix_cap_at(w, gx, gy);
                    if (w->matrix[gidx] < mat_cap && o->E > 32.0) {
                        o->E -= (double)MATRIX_POT;
                        w->matrix[gidx] += 1;
                        c->last_act = 1.0f;
                    }
                }
            } else if (ate_this_step &&
                       sec > (use_biomes ? 0.24f : 0.35f) &&
                       (o->age % (use_biomes ? 15 : 20)) == 0 &&
                       o->E > (use_biomes ? 44.0 : 48.0)) {
                PhysCell *r = &w->cells[o->cell_ids[0]];
                int gx = ((int)(r->x * (float)gn / W)) & gmask;
                int gy = ((int)(r->y * (float)gn / W)) & gmask;
                int gidx = gy * gn + gx;
                int64_t bio_cap = world_matrix_cap_at(w, gx, gy);
                if (bio_cap > 6LL) bio_cap = 6LL;
                if (w->matrix[gidx] < bio_cap) {
                    o->E -= (double)MATRIX_POT;
                    w->matrix[gidx] += 1;
                }
            }
        }

        // 1c. Creature-Emitted Toxins: pain-triggered defensive ink cloud OR controlled voluntary secretion (never suicidal starvation!)
        if (w->cfg.sw_v5_flags & V5_TOXIN) {
            int gn = w->grid_n, gmask = gn - 1;
            bool pain_tox = (o->pain_accum > 2.20f && (o->age % 4) == 0 && o->E > 24.0);
            bool vol_tox  = (o->out[4] > 0.72f && (o->age % 6) == 0 && o->E > 135.0);
            if (pain_tox || vol_tox) {
                for (int k = 0; k < o->n_cells; k++) {
                    PhysCell *c = &w->cells[o->cell_ids[k]];
                    if (c->type != CELL_TOXIN) continue;
                    int gx = ((int)(c->x * (float)gn / W)) & gmask;
                    int gy = ((int)(c->y * (float)gn / W)) & gmask;
                    int gidx = gy * gn + gx;
                    int pot = (c->param_b < 1) ? 4 : (c->param_b > 8 ? 8 : (int)c->param_b);
                    int64_t q = (pot >= 5) ? 2 : 1;
                    int64_t space = TOXIN_MAX - w->toxin[gidx];
                    if (q > space) q = space;
                    double synth_heat = 0.35 * (double)q;
                    double tot_cost = (double)(q * TOXIN_POT) + synth_heat;
                    if (q > 0 && o->E > tot_cost + 12.0) {
                        int64_t old_t = w->toxin[gidx];
                        o->E -= tot_cost;
                        ledger_add_H(w, synth_heat);
                        w->toxin[gidx] = old_t + q;
                        if (old_t == 0 || rand01(&w->rng) < (float)q / (float)(old_t + q)) {
                            w->toxin_tag[gidx] = c->param_a;
                        }
                        c->last_act = 1.0f;
                    }
                }
            }
            // Ambient foreign toxin plume damage (armor mitigates up to 50%, kin & matching glands are immune!)
            if (o->n_cells > 0) {
                PhysCell *r = &w->cells[o->cell_ids[0]];
                int gx = ((int)(r->x * (float)gn / W)) & gmask;
                int gy = ((int)(r->y * (float)gn / W)) & gmask;
                int gidx = gy * gn + gx;
                int64_t tox = w->toxin[gidx];
                if (tox > 0 && !org_is_toxin_immune(w, o, w->toxin_tag[gidx])) {
                    int n_arm = 0;
                    for (int k = 0; k < o->n_cells; k++) if (w->cells[o->cell_ids[k]].type == CELL_ARMOR) n_arm++;
                    double armor_frac = (double)n_arm / (double)o->n_cells;
                    double tdmg = 0.70 * (double)tox * (1.0 - 0.50 * armor_frac);
                    if (tdmg > o->E) tdmg = fmax(0.0, o->E);
                    if (tdmg > 0.0) {
                        o->E -= tdmg;
                        ledger_add_H(w, tdmg);
                        o->pain_accum += (float)tdmg * 2.0f;
                    }
                }
            }
        }

        // 2. Maintenance cost -> Heat H (Kleiber's Law M^0.78 on structural soma; apex jaws & O(H^2) stacked brains stay un-discounted!)
        double cell_maint = 0.0, special_maint = 0.0;
        int brn_seen = 0;
        for (int k = 0; k < o->n_cells; k++) {
            PhysCell *c = &w->cells[o->cell_ids[k]];
            double cm = (double)w->cfg.maint_cell;
            if (c->type == CELL_ARMOR)  cm *= (0.74 + 0.10 * (double)c->param_a);
            if (c->type == CELL_JAW)    { special_maint += cm * 2.4; continue; }
            if (c->type == CELL_MUSCLE) cm *= 1.15;
            if (c->type == CELL_EYE)    cm *= 0.12;
            if (c->type == CELL_BRAIN)  {
                double bmult = (brn_seen == 0) ? 0.25 : (brn_seen == 1 ? 0.55 : (0.25 + 0.35 * (double)(brn_seen * brn_seen)));
                brn_seen++;
                special_maint += cm * bmult;
                continue;
            }
            if (c->type == CELL_FIN) {
                int sp = (c->param_a < 1) ? 4 : (c->param_a > 8 ? 8 : (int)c->param_a);
                int st = (c->param_b < 1) ? 3 : (c->param_b > 8 ? 8 : (int)c->param_b);
                cm *= (0.045 + 0.014 * (double)sp + 0.005 * (double)st);
            }
            if (c->type == CELL_TOXIN) {
                int pot = (c->param_b < 1) ? 4 : (c->param_b > 8 ? 8 : (int)c->param_b);
                cm *= (0.30 + 0.05 * (double)pot);
            }
            if (c->type == CELL_CILIA) cm *= 0.95;
            cell_maint += cm;
        }
        double kleiber = (body_mass_eq > 4.0) ? fmax(0.74, pow(4.0 / body_mass_eq, 0.18)) : 1.0;
        double maint = (double)w->cfg.maint_base + cell_maint * kleiber + special_maint;
        o->E -= maint;
        ledger_add_H(w, maint);

        // 3. Death check: starvation drops real carrion, whereas rule-imposed senescence (max_age) goes to Sink S (LMW F2 D33!)
        if (o->E <= 0.0) {
            kill_organism(w, oi, false);
            alive_now--;
            continue;
        }
        int eff_max_age = (w->cfg.max_age > 0)
            ? (int)((double)w->cfg.max_age * ((body_mass_eq > 4.0) ? fmin(1.50, pow(body_mass_eq / 4.0, 0.25)) : 1.0))
            : 0;
        if (eff_max_age > 0 && o->age >= eff_max_age) {
            kill_organism(w, oi, true);
            alive_now--;
            continue;
        }

        // 4. Development: bud structural cells every 10 steps; lightweight sensory/neural ganglia bud in 4 steps!
        if (o->n_cells < o->target_cells) {
            int next_bp = (o->n_cells < o->g.n_nodes) ? o->n_cells : (o->g.n_nodes - 1);
            int nt_next = o->g.nodes[next_bp].type;
            int bud_iv = (nt_next == CELL_EYE || nt_next == CELL_BRAIN) ? 4 : 10;
            if ((o->age % bud_iv) == 0) org_grow_next_cell(w, oi, false);
        }

        // 5. Reproduction once mature & energy >= theta_rep (mass-proportional copy cost for lightweight ganglia/fins!)
        double copy_nodes = 0.0;
        for (int ni = 0; ni < o->g.n_nodes; ni++) {
            int nt = o->g.nodes[ni].type;
            copy_nodes += (nt == CELL_EYE || nt == CELL_BRAIN || nt == CELL_FIN) ? 0.35
                        : (nt == CELL_TOXIN) ? 0.45 : 1.0;
        }
        double copy_c = (double)w->cfg.copy_cost * copy_nodes;
        double body_e = org_struct_energy(w, o);
        double rep_body_e = (body_mass_eq > 5.0)
            ? ((double)w->cfg.e_build * (5.0 + 0.55 * (body_mass_eq - 5.0)))
            : body_e;
        double min_rep = copy_c + 1.75 * rep_body_e + 20.0;
        double thresh = ((double)o->g.theta_rep > min_rep) ? (double)o->g.theta_rep : min_rep;
        if (alive_now < w->cfg.max_orgs && o->n_cells >= o->target_cells && o->E >= thresh) {
            Genome child_g = o->g;
            if ((w->cfg.sw_v5_flags & V5_RECOMB) && w->cfg.sw_C1_mu > 0.0f && rand01(&w->rng) < 0.18f) {
                recombine_genome(w, oi, &child_g);
            }
            mutate_genome(w, &child_g);
            double pool = o->E - copy_c;
            double child_total = 0.5 * pool;
            double root_build_e = (double)w->cfg.e_build * (double)(float)cell_type_mass_val(child_g.nodes[0].type, child_g.nodes[0].param_a);
            double child_E = child_total - root_build_e; // Exact 1-cell zygote structural cost for ANY root type!
            if (child_E > 4.0) {
                PhysCell *root = &w->cells[o->cell_ids[0]];
                // Compute tight structural bounding radius (exclude flush EYE/BRAIN so they can't act as birth catapults!)
                float r_par = 4.5f;
                for (int k = 1; k < o->n_cells; k++) {
                    PhysCell *pc = &w->cells[o->cell_ids[k]];
                    if (pc->type == CELL_EYE || pc->type == CELL_BRAIN || pc->type == CELL_FIN || pc->type == CELL_TOXIN) continue;
                    float pd = hypotf(wrap_delta(pc->x - root->x, W), wrap_delta(pc->y - root->y, W));
                    if (pd > r_par) r_par = pd;
                }
                float ang = rand01(&w->rng) * 6.2831853f;
                float dist = r_par + 6.5f;
                float cx = wrap_pos(root->x + cosf(ang) * dist, W);
                float cy = wrap_pos(root->y + sinf(ang) * dist, W);
                // Orient daughter tangentially (ang +- pi/2) so her spine never grows back into parent!
                float c_head = ang + ((xorshift32(&w->rng) & 1u) ? 1.5707963f : -1.5707963f);
                int cslot = world_spawn_org(w, &child_g, cx, cy, c_head, child_E,
                                            o->id, o->founder_id, o->generation + 1, false);
                if (cslot >= 0) {
                    PhysCell *croot = &w->cells[w->orgs[cslot].cell_ids[0]];
                    croot->vx = 0.0f;
                    croot->vy = 0.0f;
                    o->E = pool - child_total;
                    ledger_add_H(w, copy_c);
                    w->total_births++;
                    alive_now++;
                }
            }
        }
    }
}

static void step_shocks(World *w) {
    if (!(w->cfg.sw_v5_flags & V5_SHOCKS)) {
        w->shock_type = SHOCK_NONE;
        w->shock_timer = 0;
        return;
    }
    if (w->shock_timer > 0) {
        w->shock_timer--;
        if (w->shock_timer == 0) {
            w->shock_type = SHOCK_NONE;
            w->next_shock_step = w->step_count + 140000 + (int)(xorshift32(&w->rng) % 160000u);
        }
    } else if (w->step_count >= w->next_shock_step) {
        int stype = 1 + (int)(xorshift32(&w->rng) % 3u); // SHOCK_STORM, SHOCK_UPWELLING, or SHOCK_BLEACH
        int dur = 18000 + (int)(xorshift32(&w->rng) % 14000u);
        world_trigger_shock(w, stype, dur);
    }
}

void world_step(World *w) {
    step_shocks(w);
    step_chemistry(w);
    build_spatial_hash(w);
    step_sensors_and_ctrnn(w);
    step_physics_and_predation(w);
    step_ecology(w);
    w->step_count++;
}

// =========================================================================
// Diagnostics & Structural Diversity Stats
// =========================================================================
WorldStats world_compute_stats(const World *w) {
    WorldStats st;
    memset(&st, 0, sizeof(st));
    st.step = w->step_count;
    st.births = w->total_births;
    st.deaths = w->total_deaths;
    st.total_energy_err = world_ledger_error(w);

    uint64_t bhashes[MAX_ORGS], mhashes[MAX_ORGS];
    int founders[MAX_ORGS];
    int nb = 0, nm = 0, nf = 0, n_pred = 0;
    double csum = 0, hsum = 0, ssum = 0, m0 = 0, m0q = 0;

    for (int i = 0; i < w->cfg.max_orgs; i++) {
        const Organism *o = &w->orgs[i];
        if (!o->alive) continue;
        st.alive++;
        st.total_cells += o->n_cells;
        if (o->generation > st.max_gen) st.max_gen = o->generation;
        csum += (double)o->n_cells;
        hsum += (double)o->g.n_hidden;
        if (o->n_cells > 0) {
            const PhysCell *r = &w->cells[o->cell_ids[0]];
            ssum += sqrt((double)r->vx * r->vx + (double)r->vy * r->vy);
        }
        bool has_jaw = false;
        for (int k = 0; k < o->g.n_nodes; k++) if (o->g.nodes[k].type == CELL_JAW) has_jaw = true;
        if (has_jaw) n_pred++;

        m0 += o->g.marks[0];
        m0q += o->g.marks[0] * o->g.marks[0];

        bool seen = false;
        for (int j = 0; j < nb; j++) if (bhashes[j] == o->g.body_hash) { seen = true; break; }
        if (!seen) bhashes[nb++] = o->g.body_hash;
        seen = false;
        for (int j = 0; j < nm; j++) if (mhashes[j] == o->g.met_hash) { seen = true; break; }
        if (!seen) mhashes[nm++] = o->g.met_hash;
        seen = false;
        for (int j = 0; j < nf; j++) if (founders[j] == o->founder_id) { seen = true; break; }
        if (!seen) founders[nf++] = o->founder_id;
    }

    st.unique_body_hashes = nb;
    st.unique_met_hashes  = nm;
    st.active_founders    = nf;
    if (st.alive > 0) {
        double inv = 1.0 / (double)st.alive;
        st.mean_cells     = csum * inv;
        st.mean_hidden    = hsum * inv;
        st.mean_speed     = ssum * inv;
        st.frac_predators = (double)n_pred * inv;
        st.mean_mark0     = m0 * inv;
        st.sd_mark0       = sqrt(fmax(0.0, m0q * inv - st.mean_mark0 * st.mean_mark0));
    }
    return st;
}

// =========================================================================
// Bit-Exact Binary World Snapshot Save / Load ("EMBS" v1)
// =========================================================================
typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t sz_cfg;
    uint32_t sz_org;
    uint32_t sz_cell;
    int      step_count;
    int      next_org_id;
    int      total_births;
    int      total_deaths;
    int      total_pred_kills;
    unsigned int rng;
    int      grid_n;
    int      hash_n;
    int      max_cells;
    int      n_free_cells;
} WorldSnapHeader;

bool world_save(const World *w, const char *path) {
    if (!w || !path) return false;
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    WorldSnapHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic            = 0x53424D45u; // "EMBS"
    hdr.version          = 4u;
    hdr.sz_cfg           = (uint32_t)sizeof(WorldConfig);
    hdr.sz_org           = (uint32_t)sizeof(Organism);
    hdr.sz_cell          = (uint32_t)sizeof(PhysCell);
    hdr.step_count       = w->step_count;
    hdr.next_org_id      = w->next_org_id;
    hdr.total_births     = w->total_births;
    hdr.total_deaths     = w->total_deaths;
    hdr.total_pred_kills = w->total_pred_kills;
    hdr.rng              = w->rng;
    hdr.grid_n           = w->grid_n;
    hdr.hash_n           = w->hash_n;
    hdr.max_cells        = w->max_cells;
    hdr.n_free_cells     = w->n_free_cells;

    size_t n_tiles = (size_t)(w->grid_n * w->grid_n);
    bool ok = true;
    ok = ok && (fwrite(&hdr, sizeof(hdr), 1, f) == 1);
    ok = ok && (fwrite(&w->cfg, sizeof(WorldConfig), 1, f) == 1);
    ok = ok && (fwrite(&w->ledger, sizeof(EnergyLedger), 1, f) == 1);
    for (int k = 0; k < CHEM_K && ok; k++) {
        ok = ok && (fwrite(w->chem[k], sizeof(int64_t), n_tiles, f) == n_tiles);
        ok = ok && (fwrite(w->chem_clamp_ref[k], sizeof(int64_t), n_tiles, f) == n_tiles);
    }
    ok = ok && (fwrite(w->orgs, sizeof(Organism), (size_t)w->cfg.max_orgs, f) == (size_t)w->cfg.max_orgs);
    ok = ok && (fwrite(w->cells, sizeof(PhysCell), (size_t)w->max_cells, f) == (size_t)w->max_cells);
    ok = ok && (fwrite(w->cell_slot_free, sizeof(int), (size_t)w->max_cells, f) == (size_t)w->max_cells);
    ok = ok && (fwrite(w->matrix, sizeof(int64_t), n_tiles, f) == n_tiles);
    ok = ok && (fwrite(w->hinge_stretch, sizeof(float) * MAX_HINGES, (size_t)w->cfg.max_orgs, f) == (size_t)w->cfg.max_orgs);
    ok = ok && (fwrite(w->toxin, sizeof(int64_t), n_tiles, f) == n_tiles);
    ok = ok && (fwrite(w->toxin_tag, sizeof(uint8_t), n_tiles, f) == n_tiles);
    int shock_state[5] = { w->shock_type, w->shock_timer, w->next_shock_step, w->shock_param, w->total_shocks };
    ok = ok && (fwrite(shock_state, sizeof(int), 5, f) == 5);
    fclose(f);
    return ok;
}

World *world_load(const char *path) {
    if (!path) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    WorldSnapHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, f) != 1) { fclose(f); return NULL; }
    if (hdr.magic != 0x53424D45u || (hdr.version < 1u || hdr.version > 4u) ||
        hdr.sz_cfg != (uint32_t)sizeof(WorldConfig) ||
        hdr.sz_org != (uint32_t)sizeof(Organism) ||
        hdr.sz_cell != (uint32_t)sizeof(PhysCell) ||
        (hdr.grid_n != 64 && hdr.grid_n != 128) ||
        hdr.max_cells <= 0 || hdr.n_free_cells < 0 || hdr.n_free_cells > hdr.max_cells) {
        fclose(f);
        return NULL;
    }

    WorldConfig cfg;
    EnergyLedger ledger;
    if (fread(&cfg, sizeof(WorldConfig), 1, f) != 1 ||
        fread(&ledger, sizeof(EnergyLedger), 1, f) != 1 ||
        cfg.max_orgs <= 0 || cfg.max_orgs > MAX_ORGS) {
        fclose(f);
        return NULL;
    }

    World *w = calloc(1, sizeof(World));
    if (!w) { fclose(f); return NULL; }
    w->cfg              = cfg;
    w->ledger           = ledger;
    w->step_count       = hdr.step_count;
    w->next_org_id      = hdr.next_org_id;
    w->total_births     = hdr.total_births;
    w->total_deaths     = hdr.total_deaths;
    w->total_pred_kills = hdr.total_pred_kills;
    w->rng              = hdr.rng;
    w->grid_n           = hdr.grid_n;
    w->hash_n           = hdr.hash_n;
    w->max_cells        = hdr.max_cells;
    w->n_free_cells     = hdr.n_free_cells;

    w->orgs           = calloc((size_t)cfg.max_orgs, sizeof(Organism));
    w->cells          = calloc((size_t)w->max_cells, sizeof(PhysCell));
    w->cell_next      = malloc((size_t)w->max_cells * sizeof(int));
    w->cell_slot_free = malloc((size_t)w->max_cells * sizeof(int));

    size_t n_tiles = (size_t)(w->grid_n * w->grid_n);
    bool ok = (w->orgs && w->cells && w->cell_next && w->cell_slot_free);
    for (int k = 0; k < CHEM_K && ok; k++) {
        ok = ok && (fread(w->chem[k], sizeof(int64_t), n_tiles, f) == n_tiles);
        ok = ok && (fread(w->chem_clamp_ref[k], sizeof(int64_t), n_tiles, f) == n_tiles);
    }
    ok = ok && (fread(w->orgs, sizeof(Organism), (size_t)cfg.max_orgs, f) == (size_t)cfg.max_orgs);
    ok = ok && (fread(w->cells, sizeof(PhysCell), (size_t)w->max_cells, f) == (size_t)w->max_cells);
    ok = ok && (fread(w->cell_slot_free, sizeof(int), (size_t)w->max_cells, f) == (size_t)w->max_cells);
    if (ok && hdr.version >= 2u) {
        ok = ok && (fread(w->matrix, sizeof(int64_t), n_tiles, f) == n_tiles);
    }
    if (ok && hdr.version >= 3u) {
        ok = ok && (fread(w->hinge_stretch, sizeof(float) * MAX_HINGES, (size_t)cfg.max_orgs, f) == (size_t)cfg.max_orgs);
    } else if (ok) {
        for (int oi = 0; oi < cfg.max_orgs; oi++)
            for (int hi = 0; hi < MAX_HINGES; hi++) w->hinge_stretch[oi][hi] = (hi & 1) ? 0.15f : -0.15f;
    }
    if (ok && hdr.version >= 4u) {
        int shock_state[5] = {0};
        ok = ok && (fread(w->toxin, sizeof(int64_t), n_tiles, f) == n_tiles);
        ok = ok && (fread(w->toxin_tag, sizeof(uint8_t), n_tiles, f) == n_tiles);
        ok = ok && (fread(shock_state, sizeof(int), 5, f) == 5);
        w->shock_type      = shock_state[0];
        w->shock_timer     = shock_state[1];
        w->next_shock_step = shock_state[2];
        w->shock_param     = shock_state[3];
        w->total_shocks    = shock_state[4];
    } else if (ok) {
        w->next_shock_step = w->step_count + 80000 + (int)(splitmix64((uint64_t)w->cfg.seed ^ 0x5A0CULL) % 80000ULL);
    }
    fclose(f);

    if (!ok) {
        world_destroy(w);
        return NULL;
    }
    build_spatial_hash(w);
    return w;
}
