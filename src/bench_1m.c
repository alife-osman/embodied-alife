// =========================================================================
// Embodied Alife: 1,000,000-Step Long-Run & Evolutionary Barrier Diagnostic
// Measures:
//   - 11 snapshots (0k, 100k, ..., 1000k) with top body-plan breakdown
//   - Full 10-interval time-shift matrix (every 100k + long spans)
//   - Controlled mutant-invasion diagnostics at t=1M:
//       (A) Pre-wired stereo EYE invasion vs 1M residents (cost vs discovery!)
//       (B) Fresh CELL_BRAIN upfront cost vs 1M residents
//       (C) Apex obligate predator invasion into 1M ecosystem (niche viability!)
//       (D) Standard REC/EYE/BRAIN knockouts & self-invasion control
// =========================================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "world.h"

#define MAX_SNAPS 11
#define SNAP_SIZE 64

typedef struct {
    int step;
    int n;
    Genome genomes[SNAP_SIZE];
} Snapshot;

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec;
}

static void capture_snapshot(const World *w, Snapshot *sn, unsigned int *rng) {
    sn->step = w->step_count;
    sn->n = 0;
    int alive_idx[MAX_ORGS], na = 0;
    for (int i = 0; i < w->cfg.max_orgs; i++) {
        if (w->orgs[i].alive) alive_idx[na++] = i;
    }
    if (na == 0) return;
    int take = (na < SNAP_SIZE) ? na : SNAP_SIZE;
    for (int k = 0; k < take; k++) {
        *rng ^= *rng << 13; *rng ^= *rng >> 17; *rng ^= *rng << 5;
        int pick = alive_idx[*rng % (unsigned int)na];
        sn->genomes[sn->n++] = w->orgs[pick].g;
    }
}

static void format_body_sig(const Organism *o, char *buf, size_t sz) {
    int cg = 0, cm = 0, ce = 0, cj = 0, ca = 0, cb = 0, cf = 0, ct = 0, cc = 0;
    for (int k = 0; k < o->n_cells; k++) {
        // Count via blueprint expansion? Better: directly from developed cells? Wait: we want blueprint or mature!
        // Use blueprint expansion directly so juveniles match adults!
        (void)k;
    }
    for (int i = 0; i < o->g.n_nodes; i++) {
        const BlueprintNode *n = &o->g.nodes[i];
        int mult = (n->parent >= 0 && n->mirror >= 3) ? n->mirror
                 : (n->parent >= 0 && n->mirror == 1 && fabsf(sinf(n->angle)) > 0.15f) ? 2 : 1;
        if (n->type == CELL_GUT)    cg += mult;
        if (n->type == CELL_MUSCLE) cm += mult;
        if (n->type == CELL_EYE)    ce += mult;
        if (n->type == CELL_JAW)    cj += mult;
        if (n->type == CELL_ARMOR)  ca += mult;
        if (n->type == CELL_BRAIN)  cb += mult;
        if (n->type == CELL_FIN)    cf += mult;
        if (n->type == CELL_TOXIN)  ct += mult;
        if (n->type == CELL_CILIA)  cc += mult;
    }
    int ah = 0;
    for (int h = 0; h < o->n_hinges; h++) if (o->hinges[h].muscle_out >= 0) ah++;
    size_t pos = 0;
    if (cg) pos += (size_t)snprintf(buf + pos, sz - pos, "%dG", cg);
    if (cm) pos += (size_t)snprintf(buf + pos, sz - pos, "%dM", cm);
    if (cc) pos += (size_t)snprintf(buf + pos, sz - pos, "%dC", cc);
    if (ce) pos += (size_t)snprintf(buf + pos, sz - pos, "%dE", ce);
    if (cj) pos += (size_t)snprintf(buf + pos, sz - pos, "%dJ", cj);
    if (ca) pos += (size_t)snprintf(buf + pos, sz - pos, "%dA", ca);
    if (cb) pos += (size_t)snprintf(buf + pos, sz - pos, "%dB", cb);
    if (cf) pos += (size_t)snprintf(buf + pos, sz - pos, "%dF", cf);
    if (ct) pos += (size_t)snprintf(buf + pos, sz - pos, "%dT", ct);
    snprintf(buf + pos, sz - pos, "(%dH)", ah);
}

typedef struct {
    int n_2h_obs;
    int n_mp_obs;
    int n_cpg_obs;
    double mean_myo;
    double mean_du;
} ReflexStats;

static void log_snapshot_eco(const World *w, int snap_idx, const ReflexStats *rf) {
    WorldStats st = world_compute_stats(w);
    int na = 0;
    float xs[MAX_ORGS], ys[MAX_ORGS];
    int n_mus = 0, n_cil = 0, n_ah1 = 0, n_ah2 = 0, n_eye = 0, n_jaw = 0, n_arm = 0, n_brn = 0, n_fin = 0, n_tox = 0, n_rad = 0;
    int n_pred = 0, n_obl_pred = 0, n_nogut = 0;
    int sub_cnt[CHEM_K] = {0};
    double sum_cells = 0.0, sum_H = 0.0, sum_fsp = 0.0, sum_fst = 0.0;
    int n_fin_nodes = 0;

    char sigs[64][24];
    int sig_cnt[64];
    int n_sigs = 0;

    for (int i = 0; i < w->cfg.max_orgs; i++) {
        const Organism *o = &w->orgs[i];
        if (!o->alive || o->n_cells == 0) continue;
        const PhysCell *r = &w->cells[o->cell_ids[0]];
        xs[na] = r->x; ys[na] = r->y;
        na++;
        sum_cells += (double)o->target_cells;
        sum_H += (double)o->g.n_hidden;

        bool hm = 0, hc = 0, he = 0, hj = 0, ha = 0, hb = 0, hf = 0, ht = 0, hgut = 0, hrad = 0;
        for (int k = 0; k < o->g.n_nodes; k++) {
            const BlueprintNode *nd = &o->g.nodes[k];
            if (nd->parent >= 0 && nd->mirror >= 3) hrad = 1;
            if (nd->type == CELL_MUSCLE) hm = 1;
            else if (nd->type == CELL_EYE) he = 1;
            else if (nd->type == CELL_ARMOR) ha = 1;
            else if (nd->type == CELL_BRAIN) hb = 1;
            else if (nd->type == CELL_FIN) {
                hf = 1;
                sum_fsp += (nd->param_a < 1) ? 4.0 : (double)(nd->param_a > 8 ? 8 : nd->param_a);
                sum_fst += (nd->param_b < 1) ? 3.0 : (double)(nd->param_b > 8 ? 8 : nd->param_b);
                n_fin_nodes++;
            }
            else if (nd->type == CELL_TOXIN) ht = 1;
            else if (nd->type == CELL_CILIA) hc = 1;
            else if (nd->type == CELL_JAW) hj = 1;
            else if (nd->type == CELL_GUT) {
                hgut = 1;
                sub_cnt[nd->param_a % CHEM_K]++;
            }
        }
        if (!hgut && hj) n_nogut++;
        int ah = 0;
        for (int h = 0; h < o->n_hinges; h++) if (o->hinges[h].muscle_out >= 0) ah++;
        if (hm) n_mus++;
        if (hc) n_cil++;
        if (ah == 1) n_ah1++;
        if (ah >= 2) n_ah2++;
        if (he) n_eye++;
        if (hj) n_jaw++;
        if (ha) n_arm++;
        if (hb) n_brn++;
        if (hf) n_fin++;
        if (ht) n_tox++;
        if (hrad) n_rad++;

        double tot_in = o->energy_from_chem + o->energy_from_pred;
        if (tot_in > 1e-6) {
            double pf = o->energy_from_pred / tot_in;
            if (pf >= 0.25) n_pred++;
            if (pf >= 0.75) n_obl_pred++;
        }

        char sig[24];
        format_body_sig(o, sig, sizeof(sig));
        int f = -1;
        for (int s = 0; s < n_sigs; s++) if (strcmp(sigs[s], sig) == 0) { f = s; break; }
        if (f >= 0) sig_cnt[f]++;
        else if (n_sigs < 64) { strcpy(sigs[n_sigs], sig); sig_cnt[n_sigs++] = 1; }
    }

    // Sort top 3 body signatures
    for (int a = 0; a < n_sigs && a < 3; a++) {
        for (int b = a + 1; b < n_sigs; b++) {
            if (sig_cnt[b] > sig_cnt[a]) {
                int tc = sig_cnt[a]; sig_cnt[a] = sig_cnt[b]; sig_cnt[b] = tc;
                char ts[24]; strcpy(ts, sigs[a]); strcpy(sigs[a], sigs[b]); strcpy(sigs[b], ts);
            }
        }
    }

    (void)xs; (void)ys;
    int tot_g = 0;
    for (int c = 0; c < CHEM_K; c++) tot_g += sub_cnt[c];
    int n_c3p = sub_cnt[3] + sub_cnt[4] + sub_cnt[5];
    int n_tiles = w->grid_n * w->grid_n, n_mat_t = 0, n_reef_t = 0, n_in_mat = 0;
    if (w->cfg.sw_niche_struct) {
        for (int ti = 0; ti < n_tiles; ti++) {
            if (w->matrix[ti] > 0) n_mat_t++;
            if (w->matrix[ti] >= 8) n_reef_t++;
        }
        int gn = w->grid_n, gmask = gn - 1;
        for (int i = 0; i < w->cfg.max_orgs; i++) {
            const Organism *o = &w->orgs[i];
            if (!o->alive || o->n_cells == 0) continue;
            const PhysCell *r = &w->cells[o->cell_ids[0]];
            int gx = ((int)(r->x * (float)gn / w->cfg.W)) & gmask;
            int gy = ((int)(r->y * (float)gn / w->cfg.W)) & gmask;
            if (w->matrix[gy * gn + gx] > 0) n_in_mat++;
        }
    }
    printf("  Snap[%2d] t=%7d | N=%4d G=%4d c=%.1f H=%.1f | CIL=%2.0f%% MUS=%3.0f%% AH1=%2.0f%% AH2=%2.0f%% EYE=%2.0f%% JAW=%2.0f%% ARM=%2.0f%% BRN=%2.0f%% FIN=%2.0f%%(%.1f,%.1f) TOX=%2.0f%% | C0/1/2/3+/6=%2.0f/%2.0f/%2.0f/%2.0f/%2.0f | Pr=%2.0f%%(Ob=%2.0f%%) | Mat=%2.0f%%(Rf=%2.0f%%) | CPG=%2.0f%% | shk=%d k=%6d | top:",
           snap_idx, w->step_count, na, st.max_gen,
           na ? sum_cells / na : 0.0, na ? sum_H / na : 0.0,
           na ? 100.0*n_cil/na : 0, na ? 100.0*n_mus/na : 0, na ? 100.0*n_ah1/na : 0, na ? 100.0*n_ah2/na : 0,
           na ? 100.0*n_eye/na : 0, na ? 100.0*n_jaw/na : 0, na ? 100.0*n_arm/na : 0, na ? 100.0*n_brn/na : 0,
           na ? 100.0*n_fin/na : 0, n_fin_nodes ? sum_fsp/n_fin_nodes : 0.0, n_fin_nodes ? sum_fst/n_fin_nodes : 0.0,
           na ? 100.0*n_tox/na : 0,
           tot_g ? 100.0*sub_cnt[0]/tot_g : 0, tot_g ? 100.0*sub_cnt[1]/tot_g : 0, tot_g ? 100.0*sub_cnt[2]/tot_g : 0,
           tot_g ? 100.0*n_c3p/tot_g : 0, tot_g ? 100.0*sub_cnt[6]/tot_g : 0,
           na ? 100.0*n_pred/na : 0, na ? 100.0*n_obl_pred/na : 0,
           100.0 * n_mat_t / n_tiles, 100.0 * n_reef_t / n_tiles,
           (rf && rf->n_2h_obs > 0) ? 100.0 * rf->n_cpg_obs / rf->n_2h_obs : 0.0,
           w->total_shocks, w->total_pred_kills);
    (void)n_rad; (void)n_nogut; (void)n_in_mat;
    for (int s = 0; s < n_sigs && s < 3; s++) {
        printf(" %s:%.0f%%", sigs[s], na ? 100.0 * sig_cnt[s] / na : 0.0);
    }
    printf("\n");
    fflush(stdout);
}

static double compete_pops(const WorldConfig *base_cfg,
                           const Genome *popA, int lenA, int nA,
                           const Genome *popB, int lenB, int nB,
                           int T_steps, unsigned int seed,
                           int *out_endA, int *out_endB) {
    if (lenA <= 0 || lenB <= 0) { *out_endA = 0; *out_endB = 0; return 0.0; }
    WorldConfig cfg = *base_cfg;
    cfg.W = 640.0f;
    cfg.grid_n = 64;
    cfg.max_orgs = 360;
    cfg.sw_C1_mu = 0.0f;
    cfg.sw_C1_h_mix = 0.0f;
    cfg.seed = seed;
    World *w = world_create(&cfg);

    unsigned int r = seed ^ 0x9e3779b9u;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    int offA = (int)(r % (unsigned int)lenA);
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    int offB = (int)(r % (unsigned int)lenB);
    for (int k = 0; k < nA; k++) {
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        float x = (float)(r & 0xFFFFu) / 65536.0f * cfg.W;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        float y = (float)(r & 0xFFFFu) / 65536.0f * cfg.W;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        float ang = (float)(r & 0xFFFFu) / 65536.0f * 6.283185f;
        world_spawn_org(w, &popA[(offA + k) % lenA], x, y, ang, 60.0, 0, 1, 0, true);
    }
    for (int k = 0; k < nB; k++) {
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        float x = (float)(r & 0xFFFFu) / 65536.0f * cfg.W;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        float y = (float)(r & 0xFFFFu) / 65536.0f * cfg.W;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        float ang = (float)(r & 0xFFFFu) / 65536.0f * 6.283185f;
        world_spawn_org(w, &popB[(offB + k) % lenB], x, y, ang, 60.0, 0, 2, 0, true);
    }

    for (int t = 0; t < T_steps; t++) world_step(w);

    int endA = 0, endB = 0;
    for (int i = 0; i < w->cfg.max_orgs; i++) {
        if (!w->orgs[i].alive) continue;
        if (w->orgs[i].founder_id == 1) endA++;
        else if (w->orgs[i].founder_id == 2) endB++;
    }
    world_destroy(w);
    *out_endA = endA;
    *out_endB = endB;
    double r0 = (double)nA / (double)nB;
    double rT = (double)(endA + 1) / (double)(endB + 1);
    return (1000.0 / (double)T_steps) * log(rT / r0);
}

int main(int argc, char **argv) {
    unsigned int seed = (argc > 1) ? (unsigned int)atoi(argv[1]) : 101u;
    int total_steps   = (argc > 2) ? atoi(argv[2]) : 1000000;
    int inflow_mode   = (argc > 3) ? atoi(argv[3]) : 2;
    float alpha       = (argc > 4) ? (float)atof(argv[4]) : 1.40f;
    const char *save_path   = (argc > 5 && argv[5][0] && strcmp(argv[5], "-") != 0) ? argv[5] : NULL;
    const char *resume_path = (argc > 6 && argv[6][0] && strcmp(argv[6], "-") != 0) ? argv[6] : NULL;
    int niche_on            = (argc > 7) ? atoi(argv[7]) : 1;
    int radial_on           = (argc > 8) ? atoi(argv[8]) : 1;
    int v5_flags            = (argc > 9) ? (atoi(argv[9]) & 63) : (int)(V5_RECOMB | V5_BIOMES | V5_TOXIN | V5_SHOCKS | V6_PURE_RFT);

    WorldConfig cfg = world_config_scaled(ECO_E2, 2, seed);
    cfg.sw_inflow_mode  = inflow_mode;
    cfg.sw_alloc_alpha  = alpha;
    cfg.sw_gated_eyes   = true;
    cfg.sw_niche_struct = (niche_on != 0);
    cfg.sw_radial_seg   = (radial_on != 0);
    cfg.sw_v5_flags     = (uint8_t)v5_flags;

    double t0 = now_sec();
    World *w = NULL;
    if (resume_path) {
        w = world_load(resume_path);
        if (!w) { fprintf(stderr, "ERROR: Failed to resume snapshot %s\n", resume_path); return 1; }
        cfg = w->cfg;
        printf("=== BENCH_1M (RESUME %s @ t=%d) | mode=%d alpha=%.2f niche=%d rad=%d v5=%d(R%dS%dB%d) seed=%u +steps=%d ===\n",
               resume_path, w->step_count, cfg.sw_inflow_mode, cfg.sw_alloc_alpha,
               cfg.sw_niche_struct ? 1 : 0, cfg.sw_radial_seg ? 1 : 0,
               (int)cfg.sw_v5_flags, (cfg.sw_v5_flags & V5_RECOMB) ? 1 : 0,
               (cfg.sw_v5_flags & V5_STRETCH) ? 1 : 0, (cfg.sw_v5_flags & V5_BIOMES) ? 1 : 0,
               cfg.seed, total_steps);
    } else {
        printf("=== BENCH_1M | mode=%d alpha=%.2f gated=1 niche=%d rad=%d v5=%d(R%dS%dB%d) seed=%u steps=%d ===\n",
               inflow_mode, alpha, niche_on != 0 ? 1 : 0, radial_on != 0 ? 1 : 0,
               v5_flags, (v5_flags & V5_RECOMB) ? 1 : 0, (v5_flags & V5_STRETCH) ? 1 : 0,
               (v5_flags & V5_BIOMES) ? 1 : 0, seed, total_steps);
        w = world_create(&cfg);
        world_seed_primordial(w, 192);
    }
    fflush(stdout);

    int snap_steps[MAX_SNAPS];
    for (int i = 0; i < MAX_SNAPS; i++) snap_steps[i] = (int)((long long)total_steps * i / (MAX_SNAPS - 1));

    Snapshot snaps[MAX_SNAPS];
    memset(snaps, 0, sizeof(snaps));
    unsigned int s_rng = seed ^ 0x12345678u;
    capture_snapshot(w, &snaps[0], &s_rng);
    ReflexStats rf0 = {0, 0, 0, 1.0, 0.0};
    log_snapshot_eco(w, 0, &rf0);
    int next_sn = 1;

    static int prev_id[MAX_ORGS];
    static float prev_out[MAX_ORGS][MAX_OUTS];
    static double acc_myo[MAX_ORGS], acc_du[MAX_ORGS];
    static int acc_cnt[MAX_ORGS], acc_mp[MAX_ORGS];
    memset(acc_cnt, 0, sizeof(acc_cnt));

    int min_alive_post = 999999;
    for (int t = 1; t <= total_steps; t++) {
        bool measure_win = (next_sn < MAX_SNAPS && snap_steps[next_sn] - t < 40);
        if (measure_win) {
            if (snap_steps[next_sn] - t == 39) {
                memset(acc_myo, 0, sizeof(acc_myo));
                memset(acc_du, 0, sizeof(acc_du));
                memset(acc_cnt, 0, sizeof(acc_cnt));
                memset(acc_mp, 0, sizeof(acc_mp));
            }
            for (int i = 0; i < w->cfg.max_orgs; i++) {
                const Organism *o = &w->orgs[i];
                prev_id[i] = o->alive ? o->id : -1;
                if (o->alive) {
                    for (int k = 0; k < MAX_OUTS; k++) prev_out[i][k] = o->out[k];
                }
            }
        }
        world_step(w);
        if (t >= total_steps / 5 && (t % 500) == 0) {
            int na_now = 0;
            for (int i = 0; i < w->cfg.max_orgs; i++) if (w->orgs[i].alive) na_now++;
            if (na_now < min_alive_post) min_alive_post = na_now;
        }
        if (measure_win) {
            for (int i = 0; i < w->cfg.max_orgs; i++) {
                const Organism *o = &w->orgs[i];
                if (!o->alive || o->id != prev_id[i]) continue;
                int n_ah = 0;
                unsigned int hm_mask = 0;
                for (int h = 0; h < o->n_hinges; h++) {
                    int mo = o->hinges[h].muscle_out;
                    if (mo >= 0) { n_ah++; hm_mask |= (1u << (mo & 3)); }
                }
                if (n_ah < 1) continue;
                bool mp = (__builtin_popcount(hm_mask) >= 2) || ((w->cfg.sw_v5_flags & V6_PURE_RFT) && n_ah >= 1);
                double sm = 0.0, sd = 0.0;
                for (int h = 0; h < o->n_hinges; h++) {
                    int mo = o->hinges[h].muscle_out;
                    if (mo < 0) continue;
                    float du = fabsf(o->out[mo] - prev_out[i][mo]);
                    float mw = !mp ? 1.0f : (1.0f - 10.0f * du);
                    if (mw < 0.0f) mw = 0.0f;
                    if (mw > 1.0f) mw = 1.0f;
                    sm += (double)mw;
                    sd += (double)du;
                }
                acc_myo[i] += sm / (double)n_ah;
                acc_du[i]  += sd / (double)n_ah;
                acc_mp[i]   = mp ? 1 : 0;
                acc_cnt[i]++;
            }
        }
        if (next_sn < MAX_SNAPS && t == snap_steps[next_sn]) {
            ReflexStats rf = {0, 0, 0, 1.0, 0.0};
            double tot_m = 0.0, tot_d = 0.0;
            for (int i = 0; i < w->cfg.max_orgs; i++) {
                if (acc_cnt[i] >= 10 && w->orgs[i].alive) {
                    double m = acc_myo[i] / (double)acc_cnt[i];
                    double d = acc_du[i]  / (double)acc_cnt[i];
                    rf.n_2h_obs++;
                    if (acc_mp[i]) rf.n_mp_obs++;
                    if (m < 0.75)  rf.n_cpg_obs++;
                    tot_m += m;
                    tot_d += d;
                }
            }
            if (rf.n_2h_obs > 0) {
                rf.mean_myo = tot_m / (double)rf.n_2h_obs;
                rf.mean_du  = tot_d / (double)rf.n_2h_obs;
            }
            capture_snapshot(w, &snaps[next_sn], &s_rng);
            log_snapshot_eco(w, next_sn, &rf);
            next_sn++;
        }
    }

    if (save_path) {
        bool ok = world_save(w, save_path);
        printf("  Saved snapshot %s (%s, t=%d)\n", save_path, ok ? "OK" : "FAIL", w->step_count);
    }

    double rel_dE = world_ledger_error(w) / (w->ledger.initial_energy + w->ledger.I + 1.0);
    double sim_sec = now_sec() - t0;
    printf("  Sim finished in %.1fs (%.0f st/s) | rel|dE|=%.3e | births=%d recombs=%d deaths=%d kills=%d minN_trough=%d\n",
           sim_sec, (double)total_steps / sim_sec, rel_dE, w->total_births, w->total_recombs, w->total_deaths, w->total_pred_kills, min_alive_post);
    world_destroy(w);

    // 1. Full 10-interval adjacent + long-span time-shift matrix
    printf("\n--- 1M TIME-SHIFT MATRIX (T=3500, 3 reps) ---\n");
    int a_dir = 0, a_coex = 0, a_rev = 0;
    for (int i = 1; i < MAX_SNAPS; i++) {
        int j = i - 1;
        double s50 = 0, sij = 0, sji = 0;
        for (int rep = 0; rep < 3; rep++) {
            int eA, eB;
            unsigned int cs = seed * 1000u + (unsigned int)(i * 41 + j * 13 + rep * 137);
            s50 += compete_pops(&cfg, snaps[i].genomes, snaps[i].n, 40, snaps[j].genomes, snaps[j].n, 40, 3500, cs, &eA, &eB);
            sij += compete_pops(&cfg, snaps[i].genomes, snaps[i].n, 10, snaps[j].genomes, snaps[j].n, 70, 3500, cs + 1, &eA, &eB);
            sji += compete_pops(&cfg, snaps[j].genomes, snaps[j].n, 10, snaps[i].genomes, snaps[i].n, 70, 3500, cs + 2, &eA, &eB);
        }
        s50 /= 3.0; sij /= 3.0; sji /= 3.0;
        const char *reg = (sij > 0.10 && sji > 0.10) ? "COEXISTENCE"
                        : (s50 > 0.10 && sij > 0.08) ? "DIRECTIONAL+"
                        : (s50 < -0.10)              ? "REVERSAL!"
                        : "NEUTRAL";
        if (s50 > 0.10 && sij > 0.08) a_dir++;
        if (sij > 0.10 && sji > 0.10) a_coex++;
        if (s50 < -0.10) a_rev++;
        printf("  ADJ  t=%4dk vs %4dk | s50=%+.3f | s_ij=%+.3f | s_ji=%+.3f | %s\n",
               snaps[i].step/1000, snaps[j].step/1000, s50, sij, sji, reg);
    }

    const int spans[][2] = { {5, 0}, {10, 0}, {10, 2}, {10, 4}, {10, 6}, {10, 8} };
    for (int p = 0; p < 6; p++) {
        int i = spans[p][0], j = spans[p][1];
        double s50 = 0, sij = 0, sji = 0;
        for (int rep = 0; rep < 3; rep++) {
            int eA, eB;
            unsigned int cs = seed * 2000u + (unsigned int)(i * 43 + j * 17 + rep * 149);
            s50 += compete_pops(&cfg, snaps[i].genomes, snaps[i].n, 40, snaps[j].genomes, snaps[j].n, 40, 3500, cs, &eA, &eB);
            sij += compete_pops(&cfg, snaps[i].genomes, snaps[i].n, 10, snaps[j].genomes, snaps[j].n, 70, 3500, cs + 1, &eA, &eB);
            sji += compete_pops(&cfg, snaps[j].genomes, snaps[j].n, 10, snaps[i].genomes, snaps[i].n, 70, 3500, cs + 2, &eA, &eB);
        }
        s50 /= 3.0; sij /= 3.0; sji /= 3.0;
        printf("  SPAN t=%4dk vs %4dk | s50=%+.3f | s_ij=%+.3f | s_ji=%+.3f\n",
               snaps[i].step/1000, snaps[j].step/1000, s50, sij, sji);
    }
    printf("  SUMMARY ADJ: dir=%d/10 coex=%d/10 rev=%d/10\n", a_dir, a_coex, a_rev);

    // 2. Functional Ablations & Controlled Barrier / Mutant-Invasion Diagnostics at t=1M
    Snapshot *fin = &snaps[MAX_SNAPS - 1];
    if (fin->n > 0) {
        Genome no_rec[SNAP_SIZE], no_eye[SNAP_SIZE], no_brn[SNAP_SIZE];
        Genome plus_eye_raw[SNAP_SIZE], plus_eye_wired[SNAP_SIZE], plus_brn[SNAP_SIZE];
        int eye_nodes = 0, brn_nodes = 0;
        for (int k = 0; k < fin->n; k++) {
            no_rec[k] = fin->genomes[k];
            no_eye[k] = fin->genomes[k];
            no_brn[k] = fin->genomes[k];
            for (int n = 0; n < fin->genomes[k].n_nodes; n++) {
                if (fin->genomes[k].nodes[n].type == CELL_EYE) eye_nodes++;
                if (fin->genomes[k].nodes[n].type == CELL_BRAIN) brn_nodes++;
            }
            for (int h = 0; h < MAX_HIDDEN; h++) {
                for (int s = 2; s <= 5; s++) no_eye[k].w_in[h][s] = 0.0f;
                for (int h2 = 0; h2 < MAX_HIDDEN; h2++) no_rec[k].w_rec[h][h2] = 0.0f;
            }
            for (int h = 2; h < MAX_HIDDEN; h++) {
                for (int o = 0; o < MAX_OUTS; o++) no_brn[k].w_out[o][h] = 0.0f;
                for (int h2 = 0; h2 < MAX_HIDDEN; h2++) no_brn[k].w_rec[h2][h] = 0.0f;
            }

            // (A1) Raw unwired EYE added to root (measures pure physical/maint/drag cost of an EYE!)
            plus_eye_raw[k] = fin->genomes[k];
            if (plus_eye_raw[k].n_nodes < MAX_BLUEPRINT) {
                plus_eye_raw[k].nodes[plus_eye_raw[k].n_nodes++] = (BlueprintNode){ 0, CELL_EYE, 1, 0, 75, 0.72f, 8.8f };
                genome_compute_hashes(&plus_eye_raw[k]);
            }

            // (A2) Pre-wired stereo EYE + BRAIN (steers toward glowing wisps via opponent sens[4]=tag_L-tag_R on supraspinal rudder out[7]!)
            plus_eye_wired[k] = plus_eye_raw[k];
            if (plus_eye_wired[k].n_hidden < 4) plus_eye_wired[k].n_hidden = 4;
            plus_eye_wired[k].tau[2] = 0.8f;
            plus_eye_wired[k].w_in[2][4] = 3.0f;
            plus_eye_wired[k].w_out[7][2] = -2.2f;

            // (B) Fresh CELL_BRAIN added to root (+2 zeroed hidden units -> measures pure upfront cost of BRAIN!)
            plus_brn[k] = fin->genomes[k];
            if (plus_brn[k].n_nodes < MAX_BLUEPRINT) {
                plus_brn[k].nodes[plus_brn[k].n_nodes++] = (BlueprintNode){ 0, CELL_BRAIN, 0, 0, 0, 0.0f, 8.6f };
                if (plus_brn[k].n_hidden + 2 <= MAX_HIDDEN) plus_brn[k].n_hidden += 2;
                genome_compute_hashes(&plus_brn[k]);
            }
        }

        // (C) Hand-built 2-hinge Founder Swimmer & Apex Predator invasion into 1M evolved population!
        unsigned int prng = seed ^ 0x55555555u;
        Genome f_swim[4], f_pred[4];
        for (int k = 0; k < 4; k++) {
            f_swim[k] = genome_founder_swimmer(&prng);
            f_pred[k] = genome_founder_predator(&prng);
            // Match predator jaw target to the 1M population's actual dominant surface_tag!
            f_pred[k].nodes[5].param_a = fin->genomes[k % fin->n].surface_tag;
            f_pred[k].nodes[5].param_b = 3; // specialist jaw (high 62% efficiency!)
            genome_compute_hashes(&f_pred[k]);
        }

        double s_self = 0, s_rec = 0, s_eye_ko = 0, s_brn_ko = 0, s_eye_raw = 0, s_eye_wired = 0, s_brn_cost = 0, s_fswim = 0, s_fpred = 0;
        int endP_tot = 0, endR_tot = 0;
        for (int rep = 0; rep < 3; rep++) {
            int eA, eB;
            unsigned int base = seed * 3000u + (unsigned int)(rep * 53);
            s_self      += compete_pops(&cfg, fin->genomes,    fin->n, 15, fin->genomes, fin->n, 75, 3500, base + 1, &eA, &eB);
            s_rec       += compete_pops(&cfg, fin->genomes,    fin->n, 40, no_rec,       fin->n, 40, 3500, base + 2, &eA, &eB);
            if (eye_nodes > 0) s_eye_ko += compete_pops(&cfg, fin->genomes, fin->n, 40, no_eye, fin->n, 40, 3500, base + 8, &eA, &eB);
            if (brn_nodes > 0) s_brn_ko += compete_pops(&cfg, fin->genomes, fin->n, 40, no_brn, fin->n, 40, 3500, base + 9, &eA, &eB);
            s_eye_raw   += compete_pops(&cfg, plus_eye_raw,    fin->n, 40, fin->genomes, fin->n, 40, 3500, base + 3, &eA, &eB);
            s_eye_wired += compete_pops(&cfg, plus_eye_wired,  fin->n, 40, fin->genomes, fin->n, 40, 3500, base + 4, &eA, &eB);
            s_brn_cost  += compete_pops(&cfg, plus_brn,        fin->n, 40, fin->genomes, fin->n, 40, 3500, base + 5, &eA, &eB);
            s_fswim     += compete_pops(&cfg, f_swim,          4,      40, fin->genomes, fin->n, 40, 3500, base + 6, &eA, &eB);
            s_fpred     += compete_pops(&cfg, f_pred,          4,      20, fin->genomes, fin->n, 60, 4000, base + 7, &eA, &eB);
            endP_tot += eA; endR_tot += eB;
        }
        printf("\n--- BARRIER & INVASION DIAGNOSTICS AT t=%dk (mutant vs 1M residents; >0 = mutant beats 1M!) ---\n", fin->step/1000);
        printf("  SELF negative control (15 vs 75, expect ~0)       : s_self      = %+.3f\n", s_self / 3.0);
        printf("  REC  knockout (intact 1M vs w_rec=0, >0=needed!)  : s_rec       = %+.3f\n", s_rec / 3.0);
        printf("  EYE  knockout (intact 1M vs blinded, n=%2d)        : s_eye_ko    = %+.3f\n", eye_nodes, s_eye_ko / 3.0);
        printf("  BRN  knockout (intact 1M vs h2+=0,   n=%2d)        : s_brn_ko    = %+.3f\n", brn_nodes, s_brn_ko / 3.0);
        printf("  EYE  raw cost (+stereo EYE, unwired vs 1M)        : s_eye_raw   = %+.3f\n", s_eye_raw / 3.0);
        printf("  EYE  pre-wired (+stereo EYE wired to wisps vs 1M) : s_eye_wired = %+.3f\n", s_eye_wired / 3.0);
        printf("  BRN  upfront cost (+CELL_BRAIN zeroed vs 1M)      : s_brn_cost  = %+.3f\n", s_brn_cost / 3.0);
        printf("  2H   Founder Swimmer (7-cell 2H vs 1M residents)  : s_fswim     = %+.3f\n", s_fswim / 3.0);
        printf("  PRED Apex Predator (20 pred vs 60 1M, tag-matched): s_fpred     = %+.3f (endP=%.1f, endR=%.1f)\n",
               s_fpred / 3.0, endP_tot / 3.0, endR_tot / 3.0);
    }
    fflush(stdout);
    return 0;
}
