#include "world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec;
}

// =========================================================================
// TEST 1: Exact Energy Conservation Ledger across E0, E0m, E1, E2 + X1!
// =========================================================================
static int test1_energy_ledger(void) {
    printf("\n[TEST 1] Exact Energy Ledger Conservation across E0, E0m, E1, E2 + X1 exploit (1000 steps each)\n");
    const char *names[5] = { "E0 (Clamped)", "E0m (Moving)", "E1 (CrossFeed)", "E2 (Predation)", "E2 + X1 Exploit" };
    int all_pass = 1;
    for (int m = 0; m < 5; m++) {
        EcologyMode eco = (m < 4) ? (EcologyMode)m : ECO_E2;
        WorldConfig cfg = world_default_config(eco, 1001u + (unsigned int)m * 17u);
        if (m == 4) cfg.sw_X1_exploit = true;
        World *w = world_create(&cfg);
        world_seed_ecosystem(w, 25, (eco == ECO_E2) ? 8 : 0);

        double max_err = 0.0;
        for (int t = 0; t < 1000; t++) {
            world_step(w);
            double err = world_ledger_error(w);
            if (err > max_err) max_err = err;
        }
        double denom = w->ledger.I + fabs(w->ledger.R) + w->ledger.initial_energy + 1.0;
        double rel_err = max_err / denom;
        int pass = (rel_err < 1e-10);
        printf("  %-16s | rel|dE|=%.3e | I=%.0f H=%.0f S=%.0f R=%.0f X=%.0f | alive=%d | %s\n",
               names[m], rel_err, w->ledger.I, w->ledger.H, w->ledger.S, w->ledger.R, w->ledger.X,
               world_compute_stats(w).alive, pass ? "PASS" : "FAIL");
        if (!pass) all_pass = 0;
        world_destroy(w);
    }
    return all_pass;
}

// =========================================================================
// TEST 2: Real Anisotropic-Drag Swimming & Stereo Steering (zero thrusters!)
// =========================================================================
static int test2_physical_swimming(void) {
    printf("\n[TEST 2] Real Newton-3rd-Law Anisotropic Swimming & Left/Right Steering (500 steps)\n");
    WorldConfig cfg = world_default_config(ECO_E1, 2002u);
    cfg.inflow_rho = 0;
    World *w = world_create(&cfg);
    memset(w->chem, 0, sizeof(w->chem));
    w->ledger.initial_energy = 0.0;
    Genome g = genome_founder_swimmer(NULL);
    g.theta_rep = 9999.0f; // Disable reproduction during solo swimming physics test!
    int slot = world_spawn_org(w, &g, 320.0f, 320.0f, 0.0f, 500.0, 0, 0, 0, true);
    Organism *o = &w->orgs[slot];
    int n_hinges = o->n_hinges;

    double dist_fwd = 0.0;
    float prev_x = w->cells[o->cell_ids[0]].x, prev_y = w->cells[o->cell_ids[0]].y;
    for (int t = 0; t < 500; t++) {
        world_step(w);
        float cx = w->cells[o->cell_ids[0]].x, cy = w->cells[o->cell_ids[0]].y;
        float dx = cx - prev_x, dy = cy - prev_y;
        if (dx >  320.0f) dx -= 640.0f; if (dx < -320.0f) dx += 640.0f;
        if (dy >  320.0f) dy -= 640.0f; if (dy < -320.0f) dy += 640.0f;
        dist_fwd += dx; // started heading = 0 (+x)
        prev_x = cx; prev_y = cy;
    }
    double err = world_ledger_error(w);
    world_destroy(w);

    // Steering check: left bias vs right bias on hinge 0
    float dhead[2] = { 0, 0 };
    for (int side = 0; side < 2; side++) {
        World *ws = world_create(&cfg);
        memset(ws->chem, 0, sizeof(ws->chem));
        ws->ledger.initial_energy = 0.0;
        Genome gs = genome_founder_swimmer(NULL);
        gs.theta_rep = 9999.0f;
        gs.b_out[0] = (side == 0) ? 0.38f : -0.38f;
        gs.b_out[1] = (side == 0) ? 0.22f : -0.22f;
        int sl = world_spawn_org(ws, &gs, 320.0f, 320.0f, 0.0f, 500.0, 0, 0, 0, true);
        float h_acc = 0.0f, prev_h = ws->orgs[sl].heading;
        for (int t = 0; t < 500; t++) {
            world_step(ws);
            float dh = ws->orgs[sl].heading - prev_h;
            if (dh >  3.14159f) dh -= 6.283185f;
            if (dh < -3.14159f) dh += 6.283185f;
            h_acc += dh;
            prev_h = ws->orgs[sl].heading;
        }
        dhead[side] = h_acc;
        world_destroy(ws);
    }

    int pass = (n_hinges >= 2 && dist_fwd > 25.0 && (dhead[0] * dhead[1] < -0.25f) && err < 1e-6);
    printf("  hinges=%d | net_x_disp=%+.1f px | turn_bias(+/-)=(%+.2f, %+.2f) rad | |dE|=%.2e | %s\n",
           n_hinges, dist_fwd, dhead[0], dhead[1], err, pass ? "PASS" : "FAIL");
    return pass;
}

// =========================================================================
// TEST 3: Physical Armor Geometry vs Soft Core Predation (eff = 0.70 exact)
// =========================================================================
static int test3_armor_geometry(void) {
    printf("\n[TEST 3] Physical Armor vs Soft Core Contact Predation (eff = 0.70, exact ledger)\n");
    double loss_soft = 0.0, loss_armor = 0.0;
    double max_err = 0.0;
    for (int armored = 0; armored < 2; armored++) {
        WorldConfig cfg = world_default_config(ECO_E2, 3003u);
        cfg.inflow_rho = 0;
        World *w = world_create(&cfg);

        // Simple 2-cell jaw attacker facing +x with jaw locked open (b_out[3] = +3)
        Genome ga = genome_founder_predator(NULL);
        ga.n_nodes = 2;
        ga.nodes[0] = (BlueprintNode){ -1, CELL_GUT, 0, 6, 7, 0.0f, 8.0f };
        ga.nodes[1] = (BlueprintNode){  0, CELL_JAW, 0, 0, 0, 0.0f, 8.0f };
        ga.b_out[3] = 3.0f;
        // Stationary 1-cell target (soft GUT vs ARMOR hardness=6) right in front of jaw!
        Genome gv = genome_founder_swimmer(NULL);
        gv.n_nodes = 1;
        gv.nodes[0] = (BlueprintNode){ -1, armored ? CELL_ARMOR : CELL_GUT, 0, armored ? 6 : 0, 1, 0.0f, 8.0f };
        gv.w_out[0][0] = 0; gv.w_out[1][1] = 0;

        int sa = world_spawn_org(w, &ga, 300.0f, 320.0f, 0.0f, 100.0, 0, 0, 0, true);
        int sv = world_spawn_org(w, &gv, 313.5f, 320.0f, 0.0f, 100.0, 0, 0, 0, true);
        double ev0 = w->orgs[sv].E;
        for (int t = 0; t < 5; t++) world_step(w);
        double loss = ev0 - (w->orgs[sv].alive ? w->orgs[sv].E : 0.0);
        double err = world_ledger_error(w);
        if (err > max_err) max_err = err;
        if (armored) loss_armor = loss; else loss_soft = loss;
        (void)sa;
        world_destroy(w);
    }
    double ratio = loss_armor > 1e-6 ? loss_soft / loss_armor : 999.0;
    int pass = (loss_soft > 10.0 && ratio > 5.0 && max_err < 1e-6);
    printf("  soft_loss=%.2f vs armor_loss=%.2f (protection=%.1fx) | max|dE|=%.2e | %s\n",
           loss_soft, loss_armor, ratio, max_err, pass ? "PASS" : "FAIL");
    return pass;
}

// =========================================================================
// TEST 4: Live Evolution & Performance Benchmark (E1 vs E2, 6000 steps)
// =========================================================================
static int test4_evolution_benchmark(void) {
    printf("\n[TEST 4] Evolution & Speed Benchmark: E1 (CrossFeed) vs E2 (Predation), 6000 steps\n");
    int all_pass = 1;
    for (int m = 0; m < 2; m++) {
        EcologyMode eco = (m == 0) ? ECO_E1 : ECO_E2;
        WorldConfig cfg = world_default_config(eco, 4004u + (unsigned int)m * 31u);
        World *w = world_create(&cfg);
        world_seed_ecosystem(w, 40, (eco == ECO_E2) ? 10 : 0);

        double t0 = now_sec();
        for (int t = 0; t < 6000; t++) world_step(w);
        double dt_s = now_sec() - t0;
        WorldStats st = world_compute_stats(w);
        double rel_err = st.total_energy_err / (w->ledger.I + w->ledger.initial_energy + 1.0);
        int pass = (st.alive >= 15 && st.alive <= cfg.max_orgs && st.births >= 50 && st.max_gen >= 5 && rel_err < 1e-10);
        printf("  %-4s | alive=%3d cells=%4d | births=%4d maxG=%2d | bodyH=%2d metH=%2d | pred=%.0f%% | spd=%.2f | rel|dE|=%.2e | %.2f ms/st (%.0f st/s) | %s\n",
               m == 0 ? "E1" : "E2", st.alive, st.total_cells, st.births, st.max_gen,
               st.unique_body_hashes, st.unique_met_hashes, 100.0 * st.frac_predators, st.mean_speed,
               rel_err, 1000.0 * dt_s / 6000.0, 6000.0 / dt_s,
               pass ? "PASS" : "FAIL");
        if (!pass) all_pass = 0;
        world_destroy(w);
    }
    return all_pass;
}

// =========================================================================
// TEST 5: Bit-Exact Binary Snapshot Save / Load Deterministic Resume
// =========================================================================
static int test5_snapshot_roundtrip(void) {
    printf("\n[TEST 5] Bit-Exact World Snapshot Save / Load Round-Trip (500 + 500 steps)\n");
    WorldConfig cfg = world_default_config(ECO_E2, 5005u);
    cfg.sw_inflow_mode = 2;
    World *w1 = world_create(&cfg);
    world_seed_ecosystem(w1, 30, 8);
    for (int t = 0; t < 500; t++) world_step(w1);

    const char *snap_path = "/tmp/embodied_test_snap.emb";
    bool saved = world_save(w1, snap_path);
    World *w2 = saved ? world_load(snap_path) : NULL;

    int pass = 0;
    if (saved && w2) {
        for (int t = 0; t < 500; t++) {
            world_step(w1);
            world_step(w2);
        }
        WorldStats s1 = world_compute_stats(w1);
        WorldStats s2 = world_compute_stats(w2);
        double e_diff = fabs(world_energy_orgs(w1) - world_energy_orgs(w2))
                      + fabs(world_energy_chem(w1) - world_energy_chem(w2));
        double denom = w2->ledger.I + fabs(w2->ledger.R) + w2->ledger.initial_energy + 1.0;
        double rel_err = world_ledger_error(w2) / denom;
        pass = (w1->step_count == w2->step_count &&
                w1->rng == w2->rng &&
                s1.alive == s2.alive &&
                s1.births == s2.births &&
                w1->total_pred_kills == w2->total_pred_kills &&
                e_diff == 0.0 &&
                rel_err < 1e-10);
        printf("  orig: alive=%d births=%d kills=%d rng=%u | resumed: alive=%d births=%d kills=%d rng=%u | dE=%.1e rel=%.2e | %s\n",
               s1.alive, s1.births, w1->total_pred_kills, w1->rng,
               s2.alive, s2.births, w2->total_pred_kills, w2->rng,
               e_diff, rel_err, pass ? "PASS" : "FAIL");
    } else {
        printf("  save/load failed! | FAIL\n");
    }
    if (w2) world_destroy(w2);
    world_destroy(w1);
    return pass;
}

// =========================================================================
// TEST 6: Persistent Biofilm / Coral Matrix Niche Construction & Refuge
// =========================================================================
static int test6_niche_construction(void) {
    printf("\n[TEST 6] Persistent Biofilm / Coral Matrix: Refuge Cover & Exact Ledger\n");
    // 6a: Coral cover damage reduction (mat=20 vs mat=0 on identical soft victim, exact ledger!)
    double loss[2] = {0.0, 0.0};
    double max_err = 0.0;
    for (int trial = 0; trial < 2; trial++) {
        WorldConfig cfg = world_default_config(ECO_E2, 6006u);
        cfg.inflow_rho = 0;
        cfg.sw_niche_struct = true;
        World *w = world_create(&cfg);
        memset(w->chem, 0, sizeof(w->chem));
        if (trial == 1) {
            int gn = w->grid_n;
            int gx = (int)(327.0f * (float)gn / cfg.W) & (gn - 1);
            int gy = (int)(320.0f * (float)gn / cfg.W) & (gn - 1);
            w->matrix[gy * gn + gx] = MATRIX_MAX;
        }
        w->ledger.initial_energy = world_energy_matrix(w);

        Genome atk = {0}, vic = {0};
        atk.n_nodes = 1; atk.nodes[0] = (BlueprintNode){ -1, CELL_JAW, 0, 0x2Au, 4, 0.0f, 9.0f };
        atk.n_hidden = 1; atk.tau[0] = 1.0f; atk.b_out[3] = 2.0f; atk.theta_rep = 9999.0f;
        vic.n_nodes = 1; vic.nodes[0] = (BlueprintNode){ -1, CELL_GUT, 0, 0, 1, 0.0f, 9.0f };
        vic.n_hidden = 1; vic.tau[0] = 1.0f; vic.surface_tag = 0x2Au; vic.theta_rep = 9999.0f;
        int sa = world_spawn_org(w, &atk, 320.0f, 320.0f, 0.0f, 100.0, 0, 0, 0, true);
        int sv = world_spawn_org(w, &vic, 326.5f, 320.0f, 0.0f, 100.0, 0, 0, 0, true);
        (void)sa;
        for (int t = 0; t < 2; t++) {
            world_step(w);
            double err = world_ledger_error(w);
            if (err > max_err) max_err = err;
        }
        loss[trial] = w->orgs[sv].alive ? (100.0 - w->orgs[sv].E) : 100.0;
        world_destroy(w);
    }

    // 6b: Active secretion + weathering + coral-chipping + v2 snapshot round-trip (1000 + 300 steps)
    WorldConfig cfg = world_default_config(ECO_E2, 6060u);
    cfg.sw_inflow_mode = 2;
    cfg.sw_niche_struct = true;
    World *w = world_create(&cfg);
    world_seed_ecosystem(w, 30, 8);
    // Encourage initial secretion on half the founders so matrix builds quickly
    for (int i = 0; i < w->cfg.max_orgs; i++) {
        if (w->orgs[i].alive && (i & 1)) w->orgs[i].g.b_out[4] = 2.0f;
    }
    for (int t = 0; t < 1000; t++) world_step(w);
    double mat_e = world_energy_matrix(w);
    double denom = w->ledger.I + fabs(w->ledger.R) + w->ledger.initial_energy + 1.0;
    double rel_err = world_ledger_error(w) / denom;

    const char *snap_path = "/tmp/embodied_test_niche_v2.emb";
    bool saved = world_save(w, snap_path);
    World *w2 = saved ? world_load(snap_path) : NULL;
    double snap_dE = 1.0;
    bool rng_ok = false;
    if (w2) {
        for (int t = 0; t < 300; t++) { world_step(w); world_step(w2); }
        snap_dE = fabs(world_energy_matrix(w) - world_energy_matrix(w2))
                + fabs(world_energy_orgs(w) - world_energy_orgs(w2))
                + fabs(world_energy_chem(w) - world_energy_chem(w2));
        rng_ok = (w->rng == w2->rng);
        world_destroy(w2);
    }
    world_destroy(w);

    double cover_ratio = (loss[1] > 1e-6) ? (loss[0] / loss[1]) : 99.0;
    int pass = (cover_ratio >= 2.5 && max_err < 1e-9 && mat_e > 0.0 && rel_err < 1e-10 && snap_dE == 0.0 && rng_ok);
    printf("  open_loss=%.2f vs reef_loss=%.2f (cover=%.2fx) | matE=%.0f | rel|dE|=%.2e | v2_snap_dE=%.1e | %s\n",
           loss[0], loss[1], cover_ratio, mat_e, rel_err, snap_dE, pass ? "PASS" : "FAIL");
    return pass;
}

// =========================================================================
// TEST 7: v5 Modules — Recombination, Local Stretch-Reflex vs CPG, Biomes
// =========================================================================
static int test7_v5_modules(void) {
    printf("\n[TEST 7] v5 Modules: Local Stretch-Reflex vs CPG, 3 Ocean Biomes, Recombination & Exact Ledger\n");

    // 7a: Purely local stretch-reflex (tonic DC brain, ZERO global clock) vs oscillating neural CPG speed jump
    double disp_reflex = 0.0, disp_cpg = 0.0;
    for (int mode = 0; mode < 2; mode++) {
        WorldConfig cfg = world_default_config(ECO_E1, 7007u);
        cfg.inflow_rho = 0;
        cfg.sw_v5_flags = V5_STRETCH; // isolate stretch-reflex without biome current bias
        World *w = world_create(&cfg);
        memset(w->chem, 0, sizeof(w->chem));
        w->ledger.initial_energy = 0.0;
        Genome g = genome_founder_swimmer(NULL);
        g.n_nodes = 4; // clean 4-cell 2G2M spine
        g.theta_rep = 9999.0f;
        if (mode == 0) {
            // Tonic steady brain (du=0 -> pure local mechanical stretch-reflex!)
            memset(g.w_rec, 0, sizeof(g.w_rec));
            memset(g.w_out, 0, sizeof(g.w_out));
            memset(g.b_out, 0, sizeof(g.b_out));
            g.b_out[0] = 2.0f; g.b_out[1] = 2.0f;
        } else {
            // Legacy v5.0 V5_STRETCH phase-matched CPG oscillator
            g.tau[0] = 0.65f; g.tau[1] = 0.65f;
            g.w_rec[0][0] =  1.1f; g.w_rec[0][1] =  2.6f;
            g.w_rec[1][0] = -2.6f; g.w_rec[1][1] =  1.1f;
        }
        int sl = world_spawn_org(w, &g, 320.0f, 320.0f, 0.0f, 500.0, 0, 0, 0, true);
        float px = w->cells[w->orgs[sl].cell_ids[0]].x;
        float py = w->cells[w->orgs[sl].cell_ids[0]].y;
        double fwd_sum = 0.0;
        for (int t = 0; t < 500; t++) {
            world_step(w);
            float cx = w->cells[w->orgs[sl].cell_ids[0]].x;
            float cy = w->cells[w->orgs[sl].cell_ids[0]].y;
            float dx = cx - px, dy = cy - py;
            if (dx >  320.0f) dx -= 640.0f;
            if (dx < -320.0f) dx += 640.0f;
            if (dy >  320.0f) dy -= 640.0f;
            if (dy < -320.0f) dy += 640.0f;
            fwd_sum += dx * cos(w->orgs[sl].heading) + dy * sin(w->orgs[sl].heading);
            px = cx; py = cy;
        }
        if (mode == 0) disp_reflex = fwd_sum; else disp_cpg = fwd_sum;
        world_destroy(w);
    }

    // 7b: 3 Ocean Biomes area partition & gyre flow speed check
    int b_dom[3] = {0, 0, 0};
    float max_flow = 0.0f;
    for (int gy = 0; gy < 64; gy++) {
        for (int gx = 0; gx < 64; gx++) {
            float bw[3], ux, uy;
            world_biome_at(640.0f, ((float)gx + 0.5f) * 10.0f, ((float)gy + 0.5f) * 10.0f, bw, &ux, &uy);
            int d = (bw[1] >= bw[0] && bw[1] >= bw[2]) ? 1 : (bw[2] >= bw[0] ? 2 : 0);
            b_dom[d]++;
            float spd = hypotf(ux, uy);
            if (spd > max_flow) max_flow = spd;
        }
    }
    double f_gyre = 100.0 * b_dom[0] / 4096.0;
    double f_reef = 100.0 * b_dom[1] / 4096.0;
    double f_abys = 100.0 * b_dom[2] / 4096.0;

    // 7c: Full V5_ALL 1500-step ecosystem run (recombination fires, exact energy ledger, bit-exact v3 snapshot!)
    WorldConfig cfg = world_default_config(ECO_E2, 7070u);
    cfg.sw_inflow_mode = 2;
    cfg.sw_v5_flags = V5_ALL;
    World *w = world_create(&cfg);
    world_seed_ecosystem(w, 40, 10);
    for (int t = 0; t < 1500; t++) world_step(w);
    int n_rec = w->total_recombs;
    double denom = w->ledger.I + fabs(w->ledger.R) + w->ledger.initial_energy + 1.0;
    double rel_err = world_ledger_error(w) / denom;

    const char *snap_path = "/tmp/embodied_test_v5_v3.emb";
    bool saved = world_save(w, snap_path);
    World *w2 = saved ? world_load(snap_path) : NULL;
    double snap_dE = 1.0;
    bool rng_ok = false;
    if (w2) {
        for (int t = 0; t < 300; t++) { world_step(w); world_step(w2); }
        snap_dE = fabs(world_energy_matrix(w) - world_energy_matrix(w2))
                + fabs(world_energy_orgs(w) - world_energy_orgs(w2))
                + fabs(world_energy_chem(w) - world_energy_chem(w2));
        rng_ok = (w->rng == w2->rng);
        world_destroy(w2);
    }
    world_destroy(w);

    // 7d: Verify CELL_BRAIN tail-splint exploit is DEAD while dedicated CELL_FIN stabilizer honestly boosts forward swimming!
    double fwd_1h = 0.0, fwd_2b = 0.0, fwd_2f = 0.0;
    for (int var = 0; var < 3; var++) {
        WorldConfig cfg_f = world_default_config(ECO_E1, 7099u);
        cfg_f.inflow_rho = 0; cfg_f.sw_v5_flags = 0;
        World *wf = world_create(&cfg_f);
        memset(wf->chem, 0, sizeof(wf->chem));
        Genome g = genome_founder_protocell(NULL);
        g.theta_rep = 9999.0f;
        g.n_nodes = 3;
        g.nodes[1] = (BlueprintNode){ 0, CELL_MUSCLE, 0, 0, 1, 3.14159f, 9.0f };
        g.nodes[2] = (BlueprintNode){ 1, CELL_GUT,    0, 0, 1, 0.0f,     9.0f };
        if (var == 1) {
            // Mirror 2x CELL_BRAIN onto muscle pivot at +-0.46 rad (the exact snap_t266k splint geometry!)
            g.n_nodes = 4;
            g.nodes[3] = (BlueprintNode){ 1, CELL_BRAIN, 1, 0, 1, 0.46f, 9.0f };
        } else if (var == 2) {
            // Dedicated bilateral CELL_FIN caudal tail flukes (medium span=4, stiffness=3) on tail node 2!
            g.n_nodes = 4;
            g.nodes[3] = (BlueprintNode){ 2, CELL_FIN,   1, 4, 3, 0.80f, 9.0f };
        }
        memset(g.w_out, 0, sizeof(g.w_out)); memset(g.b_out, 0, sizeof(g.b_out));
        g.b_out[0] = 2.5f;
        int sl = world_spawn_org(wf, &g, 320.0f, 320.0f, 0.0f, 500.0, 0, 0, 0, true);
        float px = wf->cells[wf->orgs[sl].cell_ids[0]].x, py = wf->cells[wf->orgs[sl].cell_ids[0]].y;
        double fsum = 0.0;
        for (int t = 0; t < 500; t++) {
            world_step(wf);
            float cx = wf->cells[wf->orgs[sl].cell_ids[0]].x, cy = wf->cells[wf->orgs[sl].cell_ids[0]].y;
            float dx = cx - px, dy = cy - py;
            if (dx >  320.0f) dx -= 640.0f; if (dx < -320.0f) dx += 640.0f;
            if (dy >  320.0f) dy -= 640.0f; if (dy < -320.0f) dy += 640.0f;
            fsum += dx * cos(wf->orgs[sl].heading) + dy * sin(wf->orgs[sl].heading);
            px = cx; py = cy;
        }
        if (var == 0) fwd_1h = fsum; else if (var == 1) fwd_2b = fsum; else fwd_2f = fsum;
        world_destroy(wf);
    }

    double cpg_ratio = (disp_reflex > 1.0) ? (disp_cpg / disp_reflex) : 0.0;
    int pass = (disp_reflex > 90.0 && cpg_ratio >= 1.80 &&
                f_gyre > 20.0 && f_reef > 20.0 && f_abys > 15.0 && max_flow > 0.15f &&
                n_rec > 0 && rel_err < 1e-10 && snap_dE == 0.0 && rng_ok &&
                fwd_2b < fwd_1h * 1.25 && fwd_2f > fwd_1h * 1.50);
    printf("  stretch_reflex=%+.1fpx vs CPG=%+.1fpx (%.2fx) | biomes G/R/A=%.0f%%/%.0f%%/%.0f%% flow=%.2f | recombs=%d | 1H=%.0f 2B=%.0f 2F=%.0f | rel|dE|=%.2e | v3_dE=%.1e | %s\n",
           disp_reflex, disp_cpg, cpg_ratio, f_gyre, f_reef, f_abys, max_flow, n_rec, fwd_1h, fwd_2b, fwd_2f, rel_err, snap_dE, pass ? "PASS" : "FAIL");
    return pass;
}

// =========================================================================
// TEST 8: Creature-Emitted Toxins, Aposematic Contact Venom & Anti-Exploit
// =========================================================================
static int test8_toxins_and_venom(void) {
    printf("\n[TEST 8] Creature-Emitted Toxins, Contact Venom, Kin Immunity & Anti-Splint\n");
    // 8a: Plume emission (out[5] > 0.5) + fast decay -> Heat H + kin immunity vs foreign damage + sens[0]
    WorldConfig cfg = world_default_config(ECO_E2, 8008u);
    cfg.inflow_rho = 0;
    cfg.sw_v5_flags = V5_TOXIN;
    World *w = world_create(&cfg);
    memset(w->chem, 0, sizeof(w->chem));
    w->ledger.initial_energy = 0.0;

    Genome em = {0};
    em.n_nodes = 2;
    em.nodes[0] = (BlueprintNode){ -1, CELL_GUT,   0, 0, 1, 0.0f, 9.0f };
    em.nodes[1] = (BlueprintNode){  0, CELL_TOXIN, 0, 0x0Fu, 6, 3.14159f, 9.0f };
    em.n_hidden = 1; em.tau[0] = 1.0f; em.b_out[4] = 3.0f; em.surface_tag = 0x0Fu; em.theta_rep = 9999.0f;

    Genome kin = {0}, foreign = {0};
    kin.n_nodes = 1;     kin.nodes[0]     = (BlueprintNode){ -1, CELL_GUT, 0, 0, 1, 0.0f, 9.0f };
    kin.n_hidden = 1;    kin.tau[0] = 1.0f;     kin.surface_tag = 0x0Eu;     kin.theta_rep = 9999.0f; // Hamming 1 -> immune!
    foreign.n_nodes = 1; foreign.nodes[0] = (BlueprintNode){ -1, CELL_GUT, 0, 0, 1, 0.0f, 9.0f };
    foreign.n_hidden = 1; foreign.tau[0] = 1.0f; foreign.surface_tag = 0xF0u; foreign.theta_rep = 9999.0f; // Hamming 8 -> damaged!

    int se = world_spawn_org(w, &em,      320.0f, 320.0f, 0.0f, 200.0, 0, 0, 0, true);
    int sk = world_spawn_org(w, &kin,     314.0f, 320.0f, 0.0f, 100.0, 0, 0, 0, true);
    int sf = world_spawn_org(w, &foreign, 314.0f, 320.0f, 0.0f, 100.0, 0, 0, 0, true);
    (void)se;
    double ek0 = w->orgs[sk].E, ef0 = w->orgs[sf].E;
    double peak_tox_e = 0.0;
    float max_sens0_f = 0.0f, max_sens0_k = 0.0f;
    for (int t = 0; t < 40; t++) {
        world_step(w);
        double te = world_energy_toxin(w);
        if (te > peak_tox_e) peak_tox_e = te;
        if (w->orgs[sf].sens[0] > max_sens0_f) max_sens0_f = w->orgs[sf].sens[0];
        if (w->orgs[sk].sens[0] > max_sens0_k) max_sens0_k = w->orgs[sk].sens[0];
    }
    double loss_kin = ek0 - w->orgs[sk].E;
    double loss_for = ef0 - w->orgs[sf].E;
    // Stop emission and verify fast decay back toward 0 -> Heat H with exact conservation!
    w->orgs[se].g.b_out[4] = -3.0f;
    for (int t = 0; t < 160; t++) world_step(w);
    double end_tox_e = world_energy_toxin(w);
    double err_plume = world_ledger_error(w);
    world_destroy(w);

    // 8b: Contact venom on predation bite (foreign predator takes extra venom burn & pain!)
    double pred_loss[2] = {0.0, 0.0};
    float pred_pain[2] = {0.0f, 0.0f};
    double err_ven = 0.0;
    for (int toxic = 0; toxic < 2; toxic++) {
        WorldConfig cv = world_default_config(ECO_E2, 8018u);
        cv.inflow_rho = 0; cv.sw_v5_flags = V5_TOXIN;
        World *wv = world_create(&cv);
        memset(wv->chem, 0, sizeof(wv->chem));
        wv->ledger.initial_energy = 0.0;
        Genome atk = {0}, vic = {0};
        atk.n_nodes = 1; atk.nodes[0] = (BlueprintNode){ -1, CELL_JAW, 0, 0xF0u, 4, 0.0f, 9.0f };
        atk.n_hidden = 1; atk.tau[0] = 1.0f; atk.b_out[3] = 3.0f; atk.surface_tag = 0x0Fu; atk.theta_rep = 9999.0f;
        vic.n_nodes = toxic ? 2 : 1;
        vic.nodes[0] = (BlueprintNode){ -1, CELL_GUT, 0, 0, 1, 0.0f, 9.0f };
        if (toxic) vic.nodes[1] = (BlueprintNode){ 0, CELL_TOXIN, 0, 0xF0u, 7, 3.14159f, 9.0f };
        vic.n_hidden = 1; vic.tau[0] = 1.0f; vic.surface_tag = 0xF0u; vic.theta_rep = 9999.0f;
        int sa = world_spawn_org(wv, &atk, 320.0f, 320.0f, 0.0f, 120.0, 0, 0, 0, true);
        int sv = world_spawn_org(wv, &vic, 326.5f, 320.0f, 0.0f, 100.0, 0, 0, 0, true);
        (void)sv;
        double ea0 = wv->orgs[sa].E;
        for (int t = 0; t < 4; t++) {
            world_step(wv);
            if (wv->orgs[sa].pain_accum > pred_pain[toxic]) pred_pain[toxic] = wv->orgs[sa].pain_accum;
        }
        pred_loss[toxic] = ea0 - wv->orgs[sa].E;
        double e = world_ledger_error(wv);
        if (e > err_ven) err_ven = e;
        world_destroy(wv);
    }

    // 8c: Anti-splint check: 2x CELL_TOXIN mirrored on muscle pivot must NOT boost 1H swimming!
    double fwd_1h = 0.0, fwd_2t = 0.0;
    for (int var = 0; var < 2; var++) {
        WorldConfig ct = world_default_config(ECO_E1, 8099u);
        ct.inflow_rho = 0; ct.sw_v5_flags = V5_TOXIN;
        World *wt = world_create(&ct);
        memset(wt->chem, 0, sizeof(wt->chem));
        Genome g = genome_founder_protocell(NULL);
        g.theta_rep = 9999.0f;
        g.n_nodes = 3;
        g.nodes[1] = (BlueprintNode){ 0, CELL_MUSCLE, 0, 0, 1, 3.14159f, 9.0f };
        g.nodes[2] = (BlueprintNode){ 1, CELL_GUT,    0, 0, 1, 0.0f,     9.0f };
        if (var == 1) {
            g.n_nodes = 4;
            g.nodes[3] = (BlueprintNode){ 1, CELL_TOXIN, 1, 0x0Fu, 4, 0.46f, 9.0f };
        }
        memset(g.w_out, 0, sizeof(g.w_out)); memset(g.b_out, 0, sizeof(g.b_out));
        g.b_out[0] = 2.5f;
        int sl = world_spawn_org(wt, &g, 320.0f, 320.0f, 0.0f, 500.0, 0, 0, 0, true);
        float px = wt->cells[wt->orgs[sl].cell_ids[0]].x, py = wt->cells[wt->orgs[sl].cell_ids[0]].y;
        double fsum = 0.0;
        for (int t = 0; t < 500; t++) {
            world_step(wt);
            float cx = wt->cells[wt->orgs[sl].cell_ids[0]].x, cy = wt->cells[wt->orgs[sl].cell_ids[0]].y;
            float dx = cx - px, dy = cy - py;
            if (dx >  320.0f) dx -= 640.0f; if (dx < -320.0f) dx += 640.0f;
            if (dy >  320.0f) dy -= 640.0f; if (dy < -320.0f) dy += 640.0f;
            fsum += dx * cos(wt->orgs[sl].heading) + dy * sin(wt->orgs[sl].heading);
            px = cx; py = cy;
        }
        if (var == 0) fwd_1h = fsum; else fwd_2t = fsum;
        world_destroy(wt);
    }

    int pass = (peak_tox_e > 4.0 && end_tox_e < peak_tox_e * 0.15 &&
                loss_for > loss_kin + 5.0 && max_sens0_f > 0.25f && max_sens0_k == 0.0f &&
                pred_pain[1] > 1.5f && pred_loss[1] > pred_loss[0] + 5.0 &&
                fwd_2t < fwd_1h * 1.15 && err_plume < 1e-8 && err_ven < 1e-8);
    printf("  plume peak=%.0f->end=%.1f | dE kin=%.1f vs foreign=%.1f (s0=%.2f/%.2f) | venom pain=%.1f extra=%.1f | 1H=%.0f 2T=%.0f | |dE|=%.1e | %s\n",
           peak_tox_e, end_tox_e, loss_kin, loss_for, max_sens0_k, max_sens0_f,
           pred_pain[1], pred_loss[1] - pred_loss[0], fwd_1h, fwd_2t,
           fmax(err_plume, err_ven), pass ? "PASS" : "FAIL");
    return pass;
}

// =========================================================================
// TEST 9: Selective Environmental Shocks (Storm / Upwelling / Bleaching + v4 Save/Load)
// =========================================================================
static int test9_environmental_shocks(void) {
    printf("\n[TEST 9] Selective Environmental Shocks (Storm / Upwelling / Bleaching) & v4 Save/Load\n");
    // 9a: Super-Storm reverses and amplifies Gyre current drift
    float vx_calm = 0.0f, vx_storm = 0.0f;
    for (int st = 0; st < 2; st++) {
        WorldConfig cfg = world_default_config(ECO_E1, 9001u);
        cfg.inflow_rho = 0;
        cfg.sw_v5_flags = V5_BIOMES | V5_SHOCKS;
        World *w = world_create(&cfg);
        memset(w->chem, 0, sizeof(w->chem));
        // Find a tile with strong Gyre current
        float gx = 160.0f, gy = 160.0f, best_u = 0.0f;
        for (int y = 0; y < 64; y++) {
            for (int x = 0; x < 64; x++) {
                float wx = (x + 0.5f) * 10.0f, wy = (y + 0.5f) * 10.0f, uvx = 0, uvy = 0;
                world_biome_at(cfg.W, wx, wy, NULL, &uvx, &uvy);
                if (fabsf(uvx) > best_u) { best_u = fabsf(uvx); gx = wx; gy = wy; }
            }
        }
        if (st == 1) world_trigger_shock(w, SHOCK_STORM, 500);
        Genome g = genome_founder_protocell(NULL);
        g.theta_rep = 9999.0f;
        int sl = world_spawn_org(w, &g, gx, gy, 0.0f, 200.0, 0, 0, 0, true);
        float x0 = w->cells[w->orgs[sl].cell_ids[0]].x;
        for (int t = 0; t < 40; t++) world_step(w);
        float dx = w->cells[w->orgs[sl].cell_ids[0]].x - x0;
        if (dx > 320.0f) dx -= 640.0f; if (dx < -320.0f) dx += 640.0f;
        if (st == 0) vx_calm = dx; else vx_storm = dx;
        world_destroy(w);
    }

    // 9b: Upwelling shifts inflow into C1/C2 + Bleaching erodes target quadrant coral -> exact ledger + v4 roundtrip!
    WorldConfig cu = world_default_config(ECO_E2, 9009u);
    cu.sw_inflow_mode = 2;
    cu.sw_v5_flags = V5_RECOMB | V5_BIOMES | V5_TOXIN | V5_SHOCKS;
    World *wu = world_create(&cu);
    world_seed_ecosystem(wu, 24, 6);
    world_trigger_shock(wu, SHOCK_UPWELLING, 400);
    int target_c = wu->shock_param; // 1 or 2
    int64_t c_before = 0;
    int nt = wu->grid_n * wu->grid_n;
    for (int i = 0; i < nt; i++) c_before += wu->chem[target_c][i];
    for (int t = 0; t < 200; t++) world_step(wu);
    int64_t c_after = 0;
    for (int i = 0; i < nt; i++) c_after += wu->chem[target_c][i];

    // Seed coral evenly across all 4 quadrants, then trigger SHOCK_BLEACH and verify bleached quadrant erodes faster!
    int gn = wu->grid_n;
    double old_mat_e = world_energy_matrix(wu);
    for (int i = 0; i < nt; i++) wu->matrix[i] = 16;
    wu->ledger.initial_energy += (world_energy_matrix(wu) - old_mat_e);
    world_trigger_shock(wu, SHOCK_BLEACH, 600);
    int bq = wu->shock_param & 3;
    // Save mid-shock and test bit-exact v4 reload!
    bool saved = world_save(wu, "/tmp/embodied_v4_shock.emb");
    World *wu2 = saved ? world_load("/tmp/embodied_v4_shock.emb") : NULL;
    for (int t = 0; t < 200; t++) {
        world_step(wu);
        if (wu2) world_step(wu2);
    }
    double mat_bleach = 0.0, mat_other = 0.0;
    for (int y = 0; y < gn; y++) {
        for (int x = 0; x < gn; x++) {
            int q = ((x >= gn / 2) ? 1 : 0) | ((y >= gn / 2) ? 2 : 0);
            if (q == bq) mat_bleach += (double)wu->matrix[y * gn + x];
            else         mat_other  += (double)wu->matrix[y * gn + x];
        }
    }
    mat_bleach /= (double)(nt / 4);
    mat_other  /= (double)(3 * nt / 4);
    double rel_err = world_ledger_error(wu) / (wu->ledger.I + wu->ledger.initial_energy + 1.0);
    double v4_diff = 999.0;
    int v4_ok = 0;
    if (wu2) {
        v4_diff = fabs(world_energy_orgs(wu) - world_energy_orgs(wu2))
                + fabs(world_energy_chem(wu) - world_energy_chem(wu2))
                + fabs(world_energy_matrix(wu) - world_energy_matrix(wu2))
                + fabs(world_energy_toxin(wu) - world_energy_toxin(wu2));
        v4_ok = (wu->rng == wu2->rng && wu->shock_type == wu2->shock_type &&
                 wu->shock_timer == wu2->shock_timer && v4_diff == 0.0);
        world_destroy(wu2);
    }
    world_destroy(wu);

    int pass = (vx_calm * vx_storm < 0.0f && fabsf(vx_storm) > 1.8f * fabsf(vx_calm) &&
                c_after > c_before + 100 && mat_bleach < mat_other - 0.8 &&
                rel_err < 1e-10 && v4_ok);
    printf("  storm dx=%+.2f->%+.2f | upwell C%d %lld->%lld | bleach mat=%.2f vs other=%.2f | rel|dE|=%.2e | v4_dE=%.1e | %s\n",
           vx_calm, vx_storm, target_c, (long long)c_before, (long long)c_after,
           mat_bleach, mat_other, rel_err, v4_diff, pass ? "PASS" : "FAIL");
    return pass;
}

// =========================================================================
// TEST 10: v6 Arm U+ Pure-Physics Locomotion (CILIA + Galerkin RFT + Jaw Cost)
// =========================================================================
static double run_v6_swim_probe(const Genome *g_in, float dt_val, int steps, double *out_err) {
    WorldConfig cfg = world_default_config(ECO_E1, 10010u);
    cfg.inflow_rho = 0;
    cfg.dt = dt_val;
    cfg.sw_v5_flags = V6_PURE_RFT;
    World *w = world_create(&cfg);
    memset(w->chem, 0, sizeof(w->chem));
    w->ledger.initial_energy = 0.0;
    Genome g = *g_in;
    g.theta_rep = 9999.0f;
    int sl = world_spawn_org(w, &g, 320.0f, 320.0f, 0.0f, 500.0, 0, 0, 0, true);
    float px = w->cells[w->orgs[sl].cell_ids[0]].x;
    double dx_tot = 0.0;
    for (int t = 0; t < steps; t++) {
        world_step(w);
        float cx = w->cells[w->orgs[sl].cell_ids[0]].x;
        float dx = cx - px;
        if (dx >  320.0f) dx -= 640.0f;
        if (dx < -320.0f) dx += 640.0f;
        dx_tot += (double)dx;
        px = cx;
    }
    if (out_err) *out_err = world_ledger_error(w);
    world_destroy(w);
    return dx_tot;
}

static int test10_v6_pure_rft_and_jaw_cost(void) {
    printf("\n[TEST 10] v6 Arm U+ Pure-Physics Locomotion (CILIA + Galerkin RFT + dt/2 + Jaw Cost)\n");
    double max_err = 0.0, e = 0.0;

    // 10a: u = 0 zero-drive stillness on 2H swimmer
    Genome g_still = genome_founder_swimmer(NULL);
    memset(g_still.w_out, 0, sizeof(g_still.w_out));
    memset(g_still.b_out, 0, sizeof(g_still.b_out));
    double d_still = fabs(run_v6_swim_probe(&g_still, 0.12f, 500, &e));
    if (e > max_err) max_err = e;

    // 10b: Scallop Theorem on symmetric 1H [G-M-G] under oscillating drive
    Genome g_1h = genome_founder_swimmer(NULL);
    g_1h.n_nodes = 3;
    g_1h.nodes[0] = (BlueprintNode){ -1, CELL_GUT,    0, 0, 1, 0.0f, 9.0f };
    g_1h.nodes[1] = (BlueprintNode){  0, CELL_MUSCLE, 0, 0, 1, 3.14159265f, 9.0f };
    g_1h.nodes[2] = (BlueprintNode){  1, CELL_GUT,    0, 0, 1, 0.0f, 9.0f };
    double d_1h = fabs(run_v6_swim_probe(&g_1h, 0.12f, 800, &e));
    if (e > max_err) max_err = e;

    // 10c: Slip-limited CELL_CILIA 1G1C vs 1G4C stacking cap + dt/2 convergence
    Genome g_cil = genome_founder_protocell(NULL);
    g_cil.n_nodes = 2;
    g_cil.nodes[1] = (BlueprintNode){ 0, CELL_CILIA, 0, 0, 1, 3.14159265f, 9.0f };
    g_cil.b_out[6] = 3.0f;
    double d_cil1 = run_v6_swim_probe(&g_cil, 0.15f, 800, &e);
    if (e > max_err) max_err = e;
    double d_cil1_half = run_v6_swim_probe(&g_cil, 0.075f, 1600, &e);
    if (e > max_err) max_err = e;
    Genome g_cil4 = g_cil;
    g_cil4.n_nodes = 5;
    for (int k = 2; k < 5; k++) g_cil4.nodes[k] = (BlueprintNode){ 0, CELL_CILIA, 0, 0, 1, 3.14159265f, 9.0f };
    double d_cil4 = run_v6_swim_probe(&g_cil4, 0.15f, 800, &e);
    if (e > max_err) max_err = e;

    // 10d: 2H pure-RFT swimmer (4-cell GMMG) dt/2 convergence & beats cilia cleanly (Reynolds crossover!)
    Genome g_2h = genome_founder_swimmer(NULL);
    g_2h.n_nodes = 4;
    double d_2h_a = run_v6_swim_probe(&g_2h, 0.15f, 800, &e);
    if (e > max_err) max_err = e;
    double d_2h_b = run_v6_swim_probe(&g_2h, 0.075f, 1600, &e);
    if (e > max_err) max_err = e;
    double dt2_err = fabs(d_2h_a - d_2h_b) / (fabs(d_2h_b) + 1e-6);

    // 10e: Active jaw-clamping metabolic cost (out[3]=+1 costs significantly more E than out[3]=-1 in empty water!)
    double e_closed = 0.0, e_open = 0.0;
    for (int open = 0; open < 2; open++) {
        WorldConfig cj = world_default_config(ECO_E2, 10020u);
        cj.inflow_rho = 0; cj.sw_v5_flags = V6_PURE_RFT;
        World *wj = world_create(&cj);
        memset(wj->chem, 0, sizeof(wj->chem));
        wj->ledger.initial_energy = 0.0;
        Genome gj = genome_founder_protocell(NULL);
        gj.n_nodes = 2;
        gj.nodes[1] = (BlueprintNode){ 0, CELL_JAW, 0, 0, 4, 0.0f, 9.0f };
        gj.b_out[3] = open ? 4.0f : -4.0f;
        gj.theta_rep = 9999.0f;
        int sl = world_spawn_org(wj, &gj, 320.0f, 320.0f, 0.0f, 200.0, 0, 0, 0, true);
        for (int t = 0; t < 400; t++) world_step(wj);
        if (open) e_open = wj->orgs[sl].E; else e_closed = wj->orgs[sl].E;
        double je = world_ledger_error(wj);
        if (je > max_err) max_err = je;
        world_destroy(wj);
    }

    // 10f: Slip-limited asymmetric cilia steering (no helicopter spin at max rudder, zero spin when u6=0!)
    double cil_idle_rot = 0.0, cil_max_revs = 0.0, cil_max_net = 0.0;
    for (int mode = 0; mode < 2; mode++) {
        WorldConfig cs = world_default_config(ECO_E1, 10030u);
        cs.inflow_rho = 0; cs.sw_v5_flags = V6_PURE_RFT;
        World *ws = world_create(&cs);
        memset(ws->chem, 0, sizeof(ws->chem));
        Genome gs = genome_founder_protocell(NULL);
        gs.n_nodes = 2; gs.theta_rep = 9999.0f;
        gs.nodes[1] = (BlueprintNode){ 0, CELL_CILIA, 0, 0, 1, 3.14159f, 8.5f };
        memset(gs.w_out, 0, sizeof(gs.w_out)); memset(gs.b_out, 0, sizeof(gs.b_out));
        gs.b_out[6] = (mode == 0) ? 0.0f : 3.0f;
        gs.b_out[7] = 3.0f; // MAX steering!
        int sl = world_spawn_org(ws, &gs, 320.0f, 320.0f, 0.0f, 500.0, 0, 0, 0, true);
        float x0 = ws->cells[ws->orgs[sl].cell_ids[0]].x, y0 = ws->cells[ws->orgs[sl].cell_ids[0]].y;
        float hp = ws->orgs[sl].heading;
        double rot = 0.0;
        for (int t = 0; t < 800; t++) {
            world_step(ws);
            float dh = ws->orgs[sl].heading - hp;
            while (dh >  3.14159265f) dh -= 6.2831853f;
            while (dh < -3.14159265f) dh += 6.2831853f;
            rot += fabs(dh); hp = ws->orgs[sl].heading;
        }
        float dx = ws->cells[ws->orgs[sl].cell_ids[0]].x - x0;
        float dy = ws->cells[ws->orgs[sl].cell_ids[0]].y - y0;
        if (dx > 320.0f) dx -= 640.0f; if (dx < -320.0f) dx += 640.0f;
        if (dy > 320.0f) dy -= 640.0f; if (dy < -320.0f) dy += 640.0f;
        if (mode == 0) cil_idle_rot = rot;
        else { cil_max_revs = rot / (2.0 * 3.14159265); cil_max_net = hypot(dx, dy); }
        world_destroy(ws);
    }

    int pass = (d_still < 1e-4 && d_1h < 2.0 &&
                d_cil1 > 35.0 && d_cil1 < 85.0 && fabs(d_cil1 - d_cil1_half) / d_cil1_half < 0.02 &&
                d_cil4 < 80.0 && d_2h_a > d_cil1 * 2.5 && dt2_err < 0.05 &&
                (e_closed - e_open) > 4.0 && max_err < 1e-8 &&
                cil_idle_rot < 1e-4 && cil_max_revs > 0.05 && cil_max_revs < 0.50 && cil_max_net > 35.0);
    printf("  u=0:%.1e | 1H_scal=%.2f | 1G1C=%.1f(4C=%.1f str=%.2frev/%.0fpx) | 2H_RFT=%.1f vs %.1f (dt/2=%.2f%%) | jaw_dE=%.2f | |dE|=%.1e | %s\n",
           d_still, d_1h, d_cil1, d_cil4, cil_max_revs, cil_max_net, d_2h_a, d_2h_b, 100.0 * dt2_err,
           e_closed - e_open, max_err, pass ? "PASS" : "FAIL");
    return pass;
}

int main(void) {
    int p1 = test1_energy_ledger();
    int p2 = test2_physical_swimming();
    int p3 = test3_armor_geometry();
    int p4 = test4_evolution_benchmark();
    int p5 = test5_snapshot_roundtrip();
    int p6 = test6_niche_construction();
    int p7 = test7_v5_modules();
    int p8 = test8_toxins_and_venom();
    int p9 = test9_environmental_shocks();
    int p10 = test10_v6_pure_rft_and_jaw_cost();
    printf("\n=== EMBODIED-ALIFE UNIT TEST SUMMARY: %d/10 PASSED ===\n", p1 + p2 + p3 + p4 + p5 + p6 + p7 + p8 + p9 + p10);
    return (p1 && p2 && p3 && p4 && p5 && p6 && p7 && p8 && p9 && p10) ? 0 : 1;
}
