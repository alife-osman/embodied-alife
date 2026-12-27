// =========================================================================
// Embodied ALife: Long-Horizon (10M+ Step) Equilibrium & Open-Endedness Bench
// Tracks at every checkpoint (default 200k steps):
//   - Full organ, trophic, niche-construction, CPG & energy-ledger telemetry
//   - Shannon diversity (H_sh) of body-plan signatures
//   - Body-plan Bray-Curtis / L1 turnover vs prev checkpoint (D_prev) & 1M ago (D_1M)
//   - Bedau-Packard adaptive novelty: brand-new body signatures reaching >= 3%
//   - Dominant clade reign length (DomAge, in checkpoints)
//   - Periodic .emb world snapshots (every 2M steps) for viewer replay
//   - Full 11-epoch (0M..10M) time-shift matrix + final causal knockouts
// =========================================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <sys/stat.h>
#include "world.h"

#define MAX_EPOCH_SNAPS 11
#define SNAP_SIZE 64
#define MAX_SIGS_CKPT 96
#define MAX_SEEN_SIGS 4096
#define MAX_CKPT_HIST 256

typedef struct {
    int step;
    int n;
    Genome genomes[SNAP_SIZE];
} EpochSnap;

typedef struct {
    int step;
    int n_sigs;
    char sigs[MAX_SIGS_CKPT][24];
    float fracs[MAX_SIGS_CKPT];
    int N;
    double mean_c, mean_H, ah3_pct, pr_pct, h_sh, d_prev, d_1m;
    int new_nov, dom_age;
} CkptRecord;

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec;
}

static void capture_epoch_snap(const World *w, EpochSnap *sn, unsigned int *rng) {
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

// Total variation / Bray-Curtis distance in [0, 1] between two signature distributions
static double sig_l1_dist(const CkptRecord *a, const CkptRecord *b) {
    if (!a || !b || a->n_sigs == 0 || b->n_sigs == 0) return 0.0;
    double l1 = 0.0;
    for (int i = 0; i < a->n_sigs; i++) {
        float fb = 0.0f;
        for (int j = 0; j < b->n_sigs; j++) {
            if (strcmp(a->sigs[i], b->sigs[j]) == 0) { fb = b->fracs[j]; break; }
        }
        l1 += fabs((double)a->fracs[i] - (double)fb);
    }
    for (int j = 0; j < b->n_sigs; j++) {
        bool in_a = false;
        for (int i = 0; i < a->n_sigs; i++) {
            if (strcmp(a->sigs[i], b->sigs[j]) == 0) { in_a = true; break; }
        }
        if (!in_a) l1 += (double)b->fracs[j];
    }
    double tv = 0.5 * l1;
    return tv > 1.0 ? 1.0 : tv;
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

typedef struct {
    char sigs[MAX_SEEN_SIGS][24];
    int count;
    char prev_dom[24];
    int dom_age;
} NoveltyTracker;

static int record_novelty(NoveltyTracker *nt, const CkptRecord *rec) {
    int newly = 0;
    for (int i = 0; i < rec->n_sigs; i++) {
        if (rec->fracs[i] < 0.03f) continue;
        bool seen = false;
        for (int j = 0; j < nt->count; j++) {
            if (strcmp(nt->sigs[j], rec->sigs[i]) == 0) { seen = true; break; }
        }
        if (!seen && nt->count < MAX_SEEN_SIGS) {
            strcpy(nt->sigs[nt->count++], rec->sigs[i]);
            newly++;
        }
    }
    if (rec->n_sigs > 0) {
        if (strcmp(nt->prev_dom, rec->sigs[0]) == 0) nt->dom_age++;
        else { strcpy(nt->prev_dom, rec->sigs[0]); nt->dom_age = 1; }
    } else {
        nt->prev_dom[0] = '\0';
        nt->dom_age = 0;
    }
    return newly;
}

static void log_checkpoint(const World *w, int ckpt_idx, double cpg_pct, double wall_s, int steps_done,
                           CkptRecord *hist, int *n_hist, NoveltyTracker *nt, int lag_1m_ckpts) {
    WorldStats st = world_compute_stats(w);
    int na = 0;
    int n_mus = 0, n_cil = 0, n_ah1 = 0, n_ah2 = 0, n_ah3 = 0;
    int n_eye = 0, n_jaw = 0, n_arm = 0, n_brn = 0, n_fin = 0, n_tox = 0;
    int n_pred = 0, n_obl_pred = 0;
    int sub_cnt[CHEM_K] = {0};
    double sum_cells = 0.0, sum_H = 0.0;

    CkptRecord rec;
    memset(&rec, 0, sizeof(rec));
    rec.step = w->step_count;
    int sig_cnt[MAX_SIGS_CKPT] = {0};

    for (int i = 0; i < w->cfg.max_orgs; i++) {
        const Organism *o = &w->orgs[i];
        if (!o->alive || o->n_cells == 0) continue;
        na++;
        sum_cells += (double)o->target_cells;
        sum_H += (double)o->g.n_hidden;

        bool hm = 0, hc = 0, he = 0, hj = 0, ha = 0, hb = 0, hf = 0, ht = 0;
        for (int k = 0; k < o->g.n_nodes; k++) {
            const BlueprintNode *nd = &o->g.nodes[k];
            if (nd->type == CELL_MUSCLE) hm = 1;
            else if (nd->type == CELL_EYE) he = 1;
            else if (nd->type == CELL_ARMOR) ha = 1;
            else if (nd->type == CELL_BRAIN) hb = 1;
            else if (nd->type == CELL_FIN) hf = 1;
            else if (nd->type == CELL_TOXIN) ht = 1;
            else if (nd->type == CELL_CILIA) hc = 1;
            else if (nd->type == CELL_JAW) hj = 1;
            else if (nd->type == CELL_GUT) sub_cnt[nd->param_a % CHEM_K]++;
        }
        int ah = 0;
        for (int h = 0; h < o->n_hinges; h++) if (o->hinges[h].muscle_out >= 0) ah++;
        if (hm) n_mus++;
        if (hc) n_cil++;
        if (ah == 1) n_ah1++;
        if (ah >= 2) n_ah2++;
        if (ah >= 3) n_ah3++;
        if (he) n_eye++;
        if (hj) n_jaw++;
        if (ha) n_arm++;
        if (hb) n_brn++;
        if (hf) n_fin++;
        if (ht) n_tox++;

        double tot_in = o->energy_from_chem + o->energy_from_pred;
        if (tot_in > 1e-6) {
            double pf = o->energy_from_pred / tot_in;
            if (pf >= 0.25) n_pred++;
            if (pf >= 0.75) n_obl_pred++;
        }

        char sig[24];
        format_body_sig(o, sig, sizeof(sig));
        int f = -1;
        for (int s = 0; s < rec.n_sigs; s++) if (strcmp(rec.sigs[s], sig) == 0) { f = s; break; }
        if (f >= 0) sig_cnt[f]++;
        else if (rec.n_sigs < MAX_SIGS_CKPT) { strcpy(rec.sigs[rec.n_sigs], sig); sig_cnt[rec.n_sigs++] = 1; }
    }

    // Sort signatures by descending count
    for (int a = 0; a < rec.n_sigs; a++) {
        for (int b = a + 1; b < rec.n_sigs; b++) {
            if (sig_cnt[b] > sig_cnt[a]) {
                int tc = sig_cnt[a]; sig_cnt[a] = sig_cnt[b]; sig_cnt[b] = tc;
                char ts[24]; strcpy(ts, rec.sigs[a]); strcpy(rec.sigs[a], rec.sigs[b]); strcpy(rec.sigs[b], ts);
            }
        }
    }
    double h_sh = 0.0;
    for (int s = 0; s < rec.n_sigs; s++) {
        double p = na > 0 ? (double)sig_cnt[s] / (double)na : 0.0;
        rec.fracs[s] = (float)p;
        if (p > 1e-12) h_sh -= p * log(p);
    }

    int new_nov = record_novelty(nt, &rec);
    double d_prev = (*n_hist > 0) ? sig_l1_dist(&rec, &hist[*n_hist - 1]) : 0.0;
    double d_1m   = (*n_hist >= lag_1m_ckpts) ? sig_l1_dist(&rec, &hist[*n_hist - lag_1m_ckpts]) : -1.0;

    rec.N       = na;
    rec.mean_c  = na ? sum_cells / na : 0.0;
    rec.mean_H  = na ? sum_H / na : 0.0;
    rec.ah3_pct = na ? 100.0 * n_ah3 / na : 0.0;
    rec.pr_pct  = na ? 100.0 * n_pred / na : 0.0;
    rec.h_sh    = h_sh;
    rec.d_prev  = d_prev;
    rec.d_1m    = d_1m;
    rec.new_nov = new_nov;
    rec.dom_age = nt->dom_age;

    if (*n_hist < MAX_CKPT_HIST) hist[(*n_hist)++] = rec;

    int tot_g = 0;
    for (int c = 0; c < CHEM_K; c++) tot_g += sub_cnt[c];
    int n_c3p = sub_cnt[3] + sub_cnt[4] + sub_cnt[5];
    int n_tiles = w->grid_n * w->grid_n, n_mat_t = 0, n_reef_t = 0;
    if (w->cfg.sw_niche_struct) {
        for (int ti = 0; ti < n_tiles; ti++) {
            if (w->matrix[ti] > 0) n_mat_t++;
            if (w->matrix[ti] >= 8) n_reef_t++;
        }
    }
    double rel_dE = world_ledger_error(w) / (w->ledger.initial_energy + w->ledger.I + 1.0);
    double sps = wall_s > 0.1 ? (double)steps_done / wall_s : 0.0;

    char d1m_buf[16];
    if (d_1m >= 0.0) snprintf(d1m_buf, sizeof(d1m_buf), "%.2f", d_1m);
    else strcpy(d1m_buf, " -- ");

    printf("  Ckpt[%2d] t=%8d | N=%4d G=%5d c=%4.1f H=%3.1f | CIL=%2.0f%% MUS=%3.0f%% AH1=%2.0f%% AH2=%2.0f%% AH3=%2.0f%% EYE=%2.0f%% JAW=%2.0f%% ARM=%2.0f%% BRN=%2.0f%% FIN=%2.0f%% TOX=%2.0f%% | C0/1/2/3+/6=%2.0f/%2.0f/%2.0f/%2.0f/%2.0f | Pr=%2.0f%%(Ob=%2.0f%%) | Rf=%2.0f%% | CPG=%3.0f%% | Hsh=%.2f Dp=%.2f D1M=%s Nov=+%d(%d) Age=%2d | dE=%.1e %.0fst/s | top:",
           ckpt_idx, w->step_count, na, st.max_gen, rec.mean_c, rec.mean_H,
           na ? 100.0*n_cil/na : 0, na ? 100.0*n_mus/na : 0, na ? 100.0*n_ah1/na : 0,
           na ? 100.0*n_ah2/na : 0, na ? 100.0*n_ah3/na : 0,
           na ? 100.0*n_eye/na : 0, na ? 100.0*n_jaw/na : 0, na ? 100.0*n_arm/na : 0,
           na ? 100.0*n_brn/na : 0, na ? 100.0*n_fin/na : 0, na ? 100.0*n_tox/na : 0,
           tot_g ? 100.0*sub_cnt[0]/tot_g : 0, tot_g ? 100.0*sub_cnt[1]/tot_g : 0, tot_g ? 100.0*sub_cnt[2]/tot_g : 0,
           tot_g ? 100.0*n_c3p/tot_g : 0, tot_g ? 100.0*sub_cnt[6]/tot_g : 0,
           na ? 100.0*n_pred/na : 0, na ? 100.0*n_obl_pred/na : 0,
           100.0 * n_reef_t / n_tiles, cpg_pct,
           h_sh, d_prev, d1m_buf, new_nov, nt->count, nt->dom_age,
           rel_dE, sps);
    (void)n_mat_t;
    for (int s = 0; s < rec.n_sigs && s < 3; s++) {
        printf(" %s:%.0f%%", rec.sigs[s], 100.0 * rec.fracs[s]);
    }
    printf("\n");
    fflush(stdout);
}

int main(int argc, char **argv) {
    unsigned int seed  = (argc > 1) ? (unsigned int)atoi(argv[1]) : 404u;
    int total_steps    = (argc > 2) ? atoi(argv[2]) : 10000000;
    int ckpt_every     = (argc > 3) ? atoi(argv[3]) : 200000;
    const char *save_dir    = (argc > 4 && argv[4][0] && strcmp(argv[4], "-") != 0) ? argv[4] : NULL;
    const char *resume_path = (argc > 5 && argv[5][0] && strcmp(argv[5], "-") != 0) ? argv[5] : NULL;

    if (ckpt_every < 1000) ckpt_every = 1000;
    int save_every = total_steps / 5; // 5 periodic .emb snapshots (e.g., every 2M for 10M run)
    if (save_every < ckpt_every) save_every = ckpt_every;

    if (save_dir) mkdir(save_dir, 0755);

    WorldConfig cfg = world_config_scaled(ECO_E2, 2, seed);
    cfg.sw_inflow_mode  = 2;
    cfg.sw_alloc_alpha  = 1.40f;
    cfg.sw_gated_eyes   = true;
    cfg.sw_niche_struct = true;
    cfg.sw_radial_seg   = true;
    cfg.sw_v5_flags     = (uint8_t)(V5_RECOMB | V5_BIOMES | V5_TOXIN | V5_SHOCKS | V6_PURE_RFT);

    double t0 = now_sec();
    World *w = NULL;
    if (resume_path) {
        w = world_load(resume_path);
        if (!w) { fprintf(stderr, "ERROR: Failed to resume %s\n", resume_path); return 1; }
        cfg = w->cfg;
        printf("=== BENCH_LONG (RESUME %s @ t=%d) | seed=%u +steps=%d ckpt=%d save_every=%d ===\n",
               resume_path, w->step_count, cfg.seed, total_steps, ckpt_every, save_every);
    } else {
        printf("=== BENCH_LONG (v6.9.1 DE NOVO) | mode=2 alpha=1.40 v5=%d seed=%u steps=%d ckpt=%d save_every=%d ===\n",
               (int)cfg.sw_v5_flags, seed, total_steps, ckpt_every, save_every);
        w = world_create(&cfg);
        world_seed_primordial(w, 192);
    }
    fflush(stdout);

    int epoch_steps[MAX_EPOCH_SNAPS];
    for (int i = 0; i < MAX_EPOCH_SNAPS; i++) epoch_steps[i] = (int)((long long)total_steps * i / (MAX_EPOCH_SNAPS - 1));

    static EpochSnap esnaps[MAX_EPOCH_SNAPS];
    memset(esnaps, 0, sizeof(esnaps));
    static CkptRecord hist[MAX_CKPT_HIST];
    int n_hist = 0;
    static NoveltyTracker nt;
    memset(&nt, 0, sizeof(nt));

    unsigned int s_rng = seed ^ 0x12345678u;
    int lag_1m_ckpts = (total_steps / 10) / ckpt_every;
    if (lag_1m_ckpts < 1) lag_1m_ckpts = 1;

    capture_epoch_snap(w, &esnaps[0], &s_rng);
    log_checkpoint(w, 0, 0.0, 0.0, 0, hist, &n_hist, &nt, lag_1m_ckpts);
    int next_ep = 1;
    int next_ckpt = ckpt_every;
    int ckpt_idx = 1;

    static int prev_id[MAX_ORGS];
    static float prev_out[MAX_ORGS][MAX_OUTS];
    static double acc_myo[MAX_ORGS];
    static int acc_cnt[MAX_ORGS];

    int min_alive_post = 999999, max_alive_post = 0;
    bool extinct = false;
    int steps_completed = 0;

    for (int t = 1; t <= total_steps; t++) {
        bool measure_win = (next_ckpt - t < 40 && next_ckpt <= total_steps);
        if (measure_win) {
            if (next_ckpt - t == 39) {
                memset(acc_myo, 0, sizeof(acc_myo));
                memset(acc_cnt, 0, sizeof(acc_cnt));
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
        steps_completed = t;

        if ((t % 1000) == 0) {
            int na_now = 0;
            for (int i = 0; i < w->cfg.max_orgs; i++) if (w->orgs[i].alive) na_now++;
            if (t >= total_steps / 10) {
                if (na_now < min_alive_post) min_alive_post = na_now;
                if (na_now > max_alive_post) max_alive_post = na_now;
            }
            if (na_now == 0) {
                printf("  !!! EXTINCTION DETECTED at t=%d (+%d steps, wall=%.1fs) !!!\n",
                       w->step_count, t, now_sec() - t0);
                fflush(stdout);
                extinct = true;
                break;
            }
        }

        if (measure_win) {
            for (int i = 0; i < w->cfg.max_orgs; i++) {
                const Organism *o = &w->orgs[i];
                if (!o->alive || o->id != prev_id[i]) continue;
                int n_ah = 0;
                for (int h = 0; h < o->n_hinges; h++) if (o->hinges[h].muscle_out >= 0) n_ah++;
                if (n_ah < 1) continue;
                double sm = 0.0;
                for (int h = 0; h < o->n_hinges; h++) {
                    int mo = o->hinges[h].muscle_out;
                    if (mo < 0) continue;
                    float du = fabsf(o->out[mo] - prev_out[i][mo]);
                    float mw = 1.0f - 10.0f * du;
                    if (mw < 0.0f) mw = 0.0f;
                    if (mw > 1.0f) mw = 1.0f;
                    sm += (double)mw;
                }
                acc_myo[i] += sm / (double)n_ah;
                acc_cnt[i]++;
            }
        }

        if (next_ep < MAX_EPOCH_SNAPS && t == epoch_steps[next_ep]) {
            capture_epoch_snap(w, &esnaps[next_ep], &s_rng);
            next_ep++;
        }

        if (t == next_ckpt) {
            int n_obs = 0, n_cpg = 0;
            for (int i = 0; i < w->cfg.max_orgs; i++) {
                if (acc_cnt[i] >= 10 && w->orgs[i].alive) {
                    n_obs++;
                    if (acc_myo[i] / (double)acc_cnt[i] < 0.75) n_cpg++;
                }
            }
            double cpg_pct = n_obs > 0 ? 100.0 * n_cpg / n_obs : 0.0;
            log_checkpoint(w, ckpt_idx++, cpg_pct, now_sec() - t0, t, hist, &n_hist, &nt, lag_1m_ckpts);
            if (save_dir && (t % save_every) == 0) {
                char spath[512];
                snprintf(spath, sizeof(spath), "%s/t%dk.emb", save_dir, w->step_count / 1000);
                bool ok = world_save(w, spath);
                printf("  [Saved %s (%s)]\n", spath, ok ? "OK" : "FAIL");
                fflush(stdout);
            }
            next_ckpt += ckpt_every;
        }
    }

    double rel_dE = world_ledger_error(w) / (w->ledger.initial_energy + w->ledger.I + 1.0);
    double sim_sec = now_sec() - t0;
    printf("\n=== SIMULATION COMPLETE (%s) ===\n", extinct ? "EXTINCT" : "SURVIVED");
    printf("  Steps=+%d (final t=%d) | Wall=%.1fs (%.2fh, %.0f st/s) | rel|dE|=%.3e\n",
           steps_completed, w->step_count, sim_sec, sim_sec / 3600.0,
           sim_sec > 0.1 ? (double)steps_completed / sim_sec : 0.0, rel_dE);
    printf("  Births=%d | Recombs=%d | Deaths=%d | Kills=%d | Shocks=%d | N_range=[%d..%d] | TotalUniqueSigs(>=3%%)=%d\n",
           w->total_births, w->total_recombs, w->total_deaths, w->total_pred_kills, w->total_shocks,
           min_alive_post == 999999 ? 0 : min_alive_post, max_alive_post, nt.count);
    world_destroy(w);

    // 1. 5-Era Equilibrium & Open-Endedness Summary Table
    printf("\n--- EQUILIBRIUM & TURNOVER SUMMARY BY ERA (5 equal eras) ---\n");
    printf("  Era       |  meanN | mean_c | mean_H |  AH3+ |   Pr%% |  H_sh | D_prev |  D_1M | NewSigs | MaxDomAge\n");
    int eras = 5;
    int ckpts_per_era = (n_hist > 1) ? ((n_hist - 1 + eras - 1) / eras) : 1;
    for (int e = 0; e < eras; e++) {
        int i0 = 1 + e * ckpts_per_era;
        int i1 = i0 + ckpts_per_era;
        if (i0 >= n_hist) break;
        if (i1 > n_hist) i1 = n_hist;
        int cnt = 0, sum_nov = 0, max_age = 0, d1m_cnt = 0;
        double sN = 0, sc = 0, sH = 0, s3 = 0, sPr = 0, sHsh = 0, sDp = 0, sD1 = 0;
        for (int i = i0; i < i1; i++) {
            sN += hist[i].N; sc += hist[i].mean_c; sH += hist[i].mean_H;
            s3 += hist[i].ah3_pct; sPr += hist[i].pr_pct; sHsh += hist[i].h_sh;
            sDp += hist[i].d_prev;
            if (hist[i].d_1m >= 0.0) { sD1 += hist[i].d_1m; d1m_cnt++; }
            sum_nov += hist[i].new_nov;
            if (hist[i].dom_age > max_age) max_age = hist[i].dom_age;
            cnt++;
        }
        if (cnt > 0) {
            printf("  Era %d/%d  | %6.1f | %6.2f | %6.2f | %4.1f%% | %4.1f%% | %5.2f | %6.3f | %5.3f | %7d | %9d\n",
                   e + 1, eras, sN/cnt, sc/cnt, sH/cnt, s3/cnt, sPr/cnt, sHsh/cnt, sDp/cnt,
                   d1m_cnt ? sD1/d1m_cnt : 0.0, sum_nov, max_age);
        }
    }

    // 2. Full Epoch Time-Shift Matrix across captured surviving epochs
    int n_valid_ep = next_ep;
    if (n_valid_ep >= 2) {
        printf("\n--- EPOCH TIME-SHIFT MATRIX (T=3500, 3 reps, %d epochs) ---\n", n_valid_ep);
        int a_dir = 0, a_coex = 0, a_rev = 0;
        for (int i = 1; i < n_valid_ep; i++) {
            if (esnaps[i].n == 0 || esnaps[i - 1].n == 0) continue;
            int j = i - 1;
            double s50 = 0, sij = 0, sji = 0;
            for (int rep = 0; rep < 3; rep++) {
                int eA, eB;
                unsigned int cs = seed * 1000u + (unsigned int)(i * 41 + j * 13 + rep * 137);
                s50 += compete_pops(&cfg, esnaps[i].genomes, esnaps[i].n, 40, esnaps[j].genomes, esnaps[j].n, 40, 3500, cs, &eA, &eB);
                sij += compete_pops(&cfg, esnaps[i].genomes, esnaps[i].n, 10, esnaps[j].genomes, esnaps[j].n, 70, 3500, cs + 1, &eA, &eB);
                sji += compete_pops(&cfg, esnaps[j].genomes, esnaps[j].n, 10, esnaps[i].genomes, esnaps[i].n, 70, 3500, cs + 2, &eA, &eB);
            }
            s50 /= 3.0; sij /= 3.0; sji /= 3.0;
            const char *reg = (sij > 0.10 && sji > 0.10) ? "COEXISTENCE"
                            : (s50 > 0.10 && sij > 0.08) ? "DIRECTIONAL+"
                            : (s50 < -0.10)              ? "REVERSAL!"
                            : "NEUTRAL";
            if (s50 > 0.10 && sij > 0.08) a_dir++;
            if (sij > 0.10 && sji > 0.10) a_coex++;
            if (s50 < -0.10) a_rev++;
            printf("  ADJ  t=%5dk vs %5dk | s50=%+.3f | s_ij=%+.3f | s_ji=%+.3f | %s\n",
                   esnaps[i].step/1000, esnaps[j].step/1000, s50, sij, sji, reg);
        }
        int last = n_valid_ep - 1;
        for (int j = 0; j < last; j += 2) {
            if (esnaps[last].n == 0 || esnaps[j].n == 0) continue;
            double s50 = 0, sij = 0, sji = 0;
            for (int rep = 0; rep < 3; rep++) {
                int eA, eB;
                unsigned int cs = seed * 2000u + (unsigned int)(last * 43 + j * 17 + rep * 149);
                s50 += compete_pops(&cfg, esnaps[last].genomes, esnaps[last].n, 40, esnaps[j].genomes, esnaps[j].n, 40, 3500, cs, &eA, &eB);
                sij += compete_pops(&cfg, esnaps[last].genomes, esnaps[last].n, 10, esnaps[j].genomes, esnaps[j].n, 70, 3500, cs + 1, &eA, &eB);
                sji += compete_pops(&cfg, esnaps[j].genomes, esnaps[j].n, 10, esnaps[last].genomes, esnaps[last].n, 70, 3500, cs + 2, &eA, &eB);
            }
            s50 /= 3.0; sij /= 3.0; sji /= 3.0;
            printf("  SPAN t=%5dk vs %5dk | s50=%+.3f | s_ij=%+.3f | s_ji=%+.3f\n",
                   esnaps[last].step/1000, esnaps[j].step/1000, s50, sij, sji);
        }
        printf("  SUMMARY ADJ: dir=%d/%d coex=%d/%d rev=%d/%d\n",
               a_dir, n_valid_ep - 1, a_coex, n_valid_ep - 1, a_rev, n_valid_ep - 1);

        // 3. Final Causal Knockouts on the last surviving epoch
        EpochSnap *fin = &esnaps[last];
        if (fin->n > 0) {
            Genome no_rec[SNAP_SIZE], no_eye[SNAP_SIZE], no_brn[SNAP_SIZE];
            int eye_n = 0, brn_n = 0;
            for (int k = 0; k < fin->n; k++) {
                no_rec[k] = fin->genomes[k];
                no_eye[k] = fin->genomes[k];
                no_brn[k] = fin->genomes[k];
                for (int n = 0; n < fin->genomes[k].n_nodes; n++) {
                    if (fin->genomes[k].nodes[n].type == CELL_EYE) eye_n++;
                    if (fin->genomes[k].nodes[n].type == CELL_BRAIN) brn_n++;
                }
                for (int h = 0; h < MAX_HIDDEN; h++) {
                    for (int s = 2; s <= 5; s++) no_eye[k].w_in[h][s] = 0.0f;
                    for (int h2 = 0; h2 < MAX_HIDDEN; h2++) no_rec[k].w_rec[h][h2] = 0.0f;
                }
                for (int h = 2; h < MAX_HIDDEN; h++) {
                    for (int o = 0; o < MAX_OUTS; o++) no_brn[k].w_out[o][h] = 0.0f;
                    for (int h2 = 0; h2 < MAX_HIDDEN; h2++) no_brn[k].w_rec[h2][h] = 0.0f;
                }
            }
            double s_self = 0, s_rec = 0, s_eye = 0, s_brn = 0;
            for (int rep = 0; rep < 3; rep++) {
                int eA, eB;
                unsigned int base = seed * 3000u + (unsigned int)(rep * 53);
                s_self += compete_pops(&cfg, fin->genomes, fin->n, 15, fin->genomes, fin->n, 75, 3500, base + 1, &eA, &eB);
                s_rec  += compete_pops(&cfg, fin->genomes, fin->n, 40, no_rec,       fin->n, 40, 3500, base + 2, &eA, &eB);
                if (eye_n > 0) s_eye += compete_pops(&cfg, fin->genomes, fin->n, 40, no_eye, fin->n, 40, 3500, base + 3, &eA, &eB);
                if (brn_n > 0) s_brn += compete_pops(&cfg, fin->genomes, fin->n, 40, no_brn, fin->n, 40, 3500, base + 4, &eA, &eB);
            }
            printf("\n--- FINAL CAUSAL KNOCKOUTS AT t=%dk ---\n", fin->step / 1000);
            printf("  SELF negative control (expect ~0) : s_self   = %+.3f\n", s_self / 3.0);
            printf("  REC  knockout (w_rec=0, >0=CPG!)  : s_rec    = %+.3f\n", s_rec / 3.0);
            printf("  EYE  knockout (blinded, n=%2d)     : s_eye_ko = %+.3f\n", eye_n, s_eye / 3.0);
            printf("  BRN  knockout (h2+=0,   n=%2d)     : s_brn_ko = %+.3f\n", brn_n, s_brn / 3.0);
        }
    }
    fflush(stdout);
    return 0;
}
