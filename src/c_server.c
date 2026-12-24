// Native -O3 C Simulation Server for Embodied ALife
// Zero external dependencies (POSIX sockets + world.c)
// Streams compact binary frames to web/c_viewer.html at 3,000-6,000+ steps/sec!

#define _POSIX_C_SOURCE 200809L
#include "world.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <dirent.h>
#include <time.h>

static World *g_world = NULL;
static EcologyMode g_eco = ECO_E2;
static int g_founder_mode = 0; // 0 = primordial 1-cell, 1 = seeded swimmers+predators
static int g_scale = 2;        // 1 = 640^2 (4 islands, mu=0.06), 2 = 1280^2 (16 islands, mu=0.02)
static char *g_html_cache = NULL;
static size_t g_html_len = 0;
static uint8_t *g_frame_buf = NULL;
static size_t g_frame_cap = 0;

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec;
}

static void load_html_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "ERROR: Could not open %s\n", path);
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz > 0) {
        free(g_html_cache);
        g_html_cache = malloc((size_t)sz + 1);
        g_html_len = fread(g_html_cache, 1, (size_t)sz, f);
        g_html_cache[g_html_len] = '\0';
    }
    fclose(f);
}

static void reset_sim(EcologyMode eco, int founder_mode, int scale, int inflow_mode, unsigned int seed) {
    WorldConfig cfg = world_config_scaled(eco, scale, seed ? seed : (unsigned int)(time(NULL) ^ 0x5A3C91u));
    if (g_world) {
        cfg.sw_A2_expandable = g_world->cfg.sw_A2_expandable;
        cfg.sw_A3_pleiotropy = g_world->cfg.sw_A3_pleiotropy;
        // Keep custom mu if same scale; reset mu to scale-matched default when changing scale!
        if (scale == g_scale) cfg.sw_C1_mu = g_world->cfg.sw_C1_mu;
        cfg.sw_C1_h_mix      = g_world->cfg.sw_C1_h_mix;
        cfg.sw_X1_exploit    = g_world->cfg.sw_X1_exploit;
        cfg.sw_radial_seg    = g_world->cfg.sw_radial_seg;
        cfg.sw_alloc_alpha   = g_world->cfg.sw_alloc_alpha;
        cfg.sw_gated_eyes    = g_world->cfg.sw_gated_eyes;
        cfg.sw_niche_struct  = g_world->cfg.sw_niche_struct;
        cfg.sw_v5_flags      = g_world->cfg.sw_v5_flags;
        world_destroy(g_world);
    }
    cfg.sw_inflow_mode = (inflow_mode >= 0 && inflow_mode <= 2) ? inflow_mode : 0;
    g_eco = eco;
    g_founder_mode = founder_mode;
    g_scale = (scale >= 2) ? 2 : 1;
    g_world = world_create(&cfg);
    int area_mult = (g_scale >= 2) ? 4 : 1;
    if (founder_mode == 0) {
        world_seed_primordial(g_world, 48 * area_mult);
    } else {
        world_seed_ecosystem(g_world, 40 * area_mult, (eco == ECO_E2) ? (10 * area_mult) : 0);
    }
}

// =========================================================================
// Binary Frame Packing (little-endian, ~25-50 KB per frame!)
// =========================================================================
typedef struct {
    uint8_t *buf;
    size_t pos;
    size_t cap;
} Writer;

static void w_ensure(Writer *wr, size_t need) {
    if (wr->pos + need <= wr->cap) return;
    size_t ncap = wr->cap ? wr->cap * 2 : (256 * 1024);
    while (ncap < wr->pos + need) ncap *= 2;
    wr->buf = realloc(wr->buf, ncap);
    wr->cap = ncap;
    g_frame_buf = wr->buf;
    g_frame_cap = wr->cap;
}
static inline void w_u8(Writer *wr, uint8_t v)   { w_ensure(wr, 1); wr->buf[wr->pos++] = v; }
static inline void w_i8(Writer *wr, int8_t v)    { w_u8(wr, (uint8_t)v); }
static inline void w_u32(Writer *wr, uint32_t v) { w_ensure(wr, 4); memcpy(wr->buf + wr->pos, &v, 4); wr->pos += 4; }
static inline void w_i32(Writer *wr, int32_t v)  { w_ensure(wr, 4); memcpy(wr->buf + wr->pos, &v, 4); wr->pos += 4; }
static inline void w_f32(Writer *wr, float v)    { w_ensure(wr, 4); memcpy(wr->buf + wr->pos, &v, 4); wr->pos += 4; }

static size_t build_binary_frame(int sel_id, double step_ms, int steps_run) {
    World *w = g_world;
    Writer wr = { g_frame_buf, 0, g_frame_cap };
    w_ensure(&wr, 128 * 1024);

    // Count alive & find selected slot
    int n_alive = 0, max_gen = 0, sel_slot = -1;
    for (int i = 0; i < w->cfg.max_orgs; i++) {
        const Organism *o = &w->orgs[i];
        if (!o->alive || o->n_cells == 0) continue;
        n_alive++;
        if (o->generation > max_gen) max_gen = o->generation;
        if (o->id == sel_id) sel_slot = i;
    }

    double err = world_ledger_error(w);
    double denom = w->ledger.I + fabs(w->ledger.R) + w->ledger.initial_energy + 1.0;
    float rel_err = (float)(err / denom);

    int gn = w->grid_n;
    int tiles_per_side = gn / 32;
    int n_islands = (w->cfg.sw_inflow_mode == 0) ? (tiles_per_side * tiles_per_side) : 0;

    // Header ("EMB2" protocol with dynamic W, grid_n, n_islands!)
    w_u32(&wr, 0x454D4232u); // Magic "EMB2"
    w_f32(&wr, w->cfg.W);
    w_i32(&wr, gn);
    w_i32(&wr, n_islands);
    w_i32(&wr, w->step_count);
    w_i32(&wr, n_alive);
    w_i32(&wr, w->total_births);
    w_i32(&wr, w->total_deaths);
    w_i32(&wr, max_gen);
    w_i32(&wr, w->total_pred_kills);
    w_f32(&wr, rel_err);
    w_f32(&wr, (float)step_ms);
    w_i32(&wr, steps_run);
    w_i32(&wr, sel_slot >= 0 ? 1 : 0);

    // Current island vent centers & bloom/drought/cradle state (n_islands x 2 floats, sign-encoded with zero byte bloat!)
    if (n_islands > 0) {
        for (int iy = 0; iy < tiles_per_side; iy++) {
            for (int ix = 0; ix < tiles_per_side; ix++) {
                float wx = 0.0f, wy = 0.0f;
                int st = world_island_state(w, ix, iy, &wx, &wy);
                if (st == 0)      wx = -(wx + 1.0f);
                else if (st == 2) wy = -(wy + 1.0f);
                w_f32(&wr, wx);
                w_f32(&wr, wy);
            }
        }
    }

    // 1. Pre-tonemapped gn x gn RGB chemical field (distinct C0..C6 palette matching viewer Gut C: 0..6 legend)
    // C0=#2de39a, C1=#b7f23a, C2=#ff9f2e, C3=#ff6b6b, C4=#f056c7, C5=#4d88ff, C6=#e63956
    static const double CHEM_R[7]    = {  31.0, 146.0, 209.0, 209.0, 197.0,  65.0, 189.0 };
    static const double CHEM_G[7]    = { 154.0, 194.0, 130.0,  88.0,  71.0, 114.0,  47.0 };
    static const double CHEM_B[7]    = { 105.0,  46.0,  38.0,  88.0, 163.0, 214.0,  71.0 };
    static const double CHEM_GAIN[7] = {  0.22,  0.55,  0.55,  0.55,  0.55,  0.55,  0.45 };
    static const double CHEM_PRIO[7] = {  0.35,  1.00,  1.00,  1.00,  1.00,  1.00,  1.00 };
    int n_tiles = gn * gn;
    w_ensure(&wr, (size_t)n_tiles * 3);
    uint8_t *rgb = wr.buf + wr.pos;
    bool show_biomes = (w->cfg.sw_v5_flags & V5_BIOMES) != 0;
    float tile_w = w->cfg.W / (float)gn;
    for (int i = 0; i < n_tiles; i++) {
        double cr = 0.0, cg = 0.0, cb = 0.0;
        double w_tot = 0.0, a_tot = 0.0, a_max = 0.0;
        int n_chem = 0;
        for (int k = 0; k < 7; k++) {
            int64_t val = w->chem[k][i];
            if (val <= 0) continue;
            double a = (val >= 64) ? 1.0 : (1.0 - exp(-(double)val * CHEM_GAIN[k]));
            double wk = a * a * CHEM_PRIO[k];
            cr += wk * CHEM_R[k];
            cg += wk * CHEM_G[k];
            cb += wk * CHEM_B[k];
            w_tot += wk;
            a_tot += a;
            if (a > a_max) a_max = a;
            n_chem++;
        }
        if (n_chem > 0) {
            double env = (n_chem == 1) ? a_max : (1.0 - (1.0 - a_max) * exp(-(a_tot - a_max) * 0.7));
            double inv = env / w_tot;
            cr *= inv;
            cg *= inv;
            cb *= inv;
        }
        double r_f = 4.0  + cr;
        double g_f = 9.0  + cg;
        double b_f = 17.0 + cb;
        if (show_biomes) {
            float bw[3];
            int gx = i % gn, gy = i / gn;
            world_biome_at(w->cfg.W, ((float)gx + 0.5f) * tile_w, ((float)gy + 0.5f) * tile_w, bw, NULL, NULL);
            // Subtle ocean biome backdrop: sapphire pelagic gyre, teal sunlit shallows, dark indigo abyss
            r_f += 2.0 * bw[0] +  5.0 * bw[1] - 4.0 * bw[2];
            g_f += 6.0 * bw[0] + 18.0 * bw[1] - 7.0 * bw[2];
            b_f += 16.0 * bw[0] + 14.0 * bw[1] + 2.0 * bw[2];
        }
        if (w->cfg.sw_niche_struct) {
            int64_t mat = w->matrix[i];
            if (mat > 0) {
                double gmat = 1.0 - exp(-(double)mat * 0.16);
                double gcor = (mat > 6) ? fmin(1.0, (double)(mat - 6) / 14.0) : 0.0;
                double att = 1.0 - 0.35 * gmat - 0.35 * gcor;
                r_f = r_f * att + 85.0 * gmat + 135.0 * gcor;
                g_f = g_f * att + 60.0 * gmat +  88.0 * gcor;
                b_f = b_f * att + 18.0 * gmat +  42.0 * gcor;
            }
        }
        int r = (int)r_f;
        int g = (int)g_f;
        int b = (int)b_f;
        rgb[i * 3 + 0] = (uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r));
        rgb[i * 3 + 1] = (uint8_t)(g < 0 ? 0 : (g > 255 ? 255 : g));
        rgb[i * 3 + 2] = (uint8_t)(b < 0 ? 0 : (b > 255 ? 255 : b));
    }
    wr.pos += (size_t)n_tiles * 3;

    // 2. All living organisms
    for (int i = 0; i < w->cfg.max_orgs; i++) {
        const Organism *o = &w->orgs[i];
        if (!o->alive || o->n_cells == 0) continue;

        // Count structural bonds (stiffness >= 8.0)
        int n_sb = 0;
        for (int bi = 0; bi < o->n_bonds; bi++) {
            if (o->bonds[bi].stiffness >= 8.0f) n_sb++;
        }

        w_i32(&wr, o->id);
        w_i32(&wr, o->founder_id);
        w_i32(&wr, o->generation);
        w_u32(&wr, (uint32_t)(o->g.body_hash & 0xFFFFFFFFu));
        w_u32(&wr, (uint32_t)(o->g.met_hash  & 0xFFFFFFFFu));
        w_f32(&wr, o->heading);
        w_f32(&wr, (float)o->E);
        w_f32(&wr, o->g.theta_rep);
        w_f32(&wr, (float)o->energy_from_chem);
        w_f32(&wr, (float)o->energy_from_pred);
        w_f32(&wr, o->out[3]);
        w_f32(&wr, o->g.marks[0]);
        w_u8(&wr, (uint8_t)o->n_cells);
        w_u8(&wr, (uint8_t)o->target_cells);
        w_u8(&wr, (uint8_t)o->g.n_hidden);
        w_u8(&wr, o->g.surface_tag);
        w_u8(&wr, (uint8_t)n_sb);
        w_u8(&wr, 0); w_u8(&wr, 0); w_u8(&wr, 0); // 4-byte align

        for (int k = 0; k < o->n_cells; k++) {
            const PhysCell *c = &w->cells[o->cell_ids[k]];
            w_f32(&wr, c->x);
            w_f32(&wr, c->y);
            w_f32(&wr, c->radius);
            w_f32(&wr, c->last_act);
            w_f32(&wr, c->ray_dir_x);
            w_f32(&wr, c->ray_dir_y);
            w_f32(&wr, c->ray_hit_dist);
            w_u8(&wr, (uint8_t)c->type);
            w_i8(&wr, c->side);
            w_u8(&wr, c->param_a);
            w_u8(&wr, c->param_b);
        }
        for (int bi = 0; bi < o->n_bonds; bi++) {
            if (o->bonds[bi].stiffness < 8.0f) continue;
            w_u8(&wr, (uint8_t)o->bonds[bi].a);
            w_u8(&wr, (uint8_t)o->bonds[bi].b);
        }
        // Pad to 4-byte alignment
        while (wr.pos & 3) w_u8(&wr, 0);
    }

    // 3. Selected organism live CTRNN detail (if present)
    if (sel_slot >= 0) {
        const Organism *s = &w->orgs[sel_slot];
        int H = s->g.n_hidden;
        w_i32(&wr, H);
        for (int j = 0; j < MAX_SENS; j++) w_f32(&wr, s->sens[j]);
        for (int i = 0; i < H; i++)        w_f32(&wr, s->h[i]);
        for (int oi = 0; oi < 4; oi++)     w_f32(&wr, s->out[oi]);
        for (int i = 0; i < H; i++)
            for (int j = 0; j < MAX_SENS; j++) w_f32(&wr, s->g.w_in[i][j]);
        for (int i = 0; i < H; i++)
            for (int k = 0; k < H; k++)        w_f32(&wr, s->g.w_rec[i][k]);
        for (int oi = 0; oi < 4; oi++)
            for (int i = 0; i < H; i++)        w_f32(&wr, s->g.w_out[oi][i]);
    }

    return wr.pos;
}

// =========================================================================
// Minimal HTTP Parsing & Response Helpers
// =========================================================================
static bool get_query_param(const char *qs, const char *key, char *out, size_t out_sz) {
    if (!qs) return false;
    size_t klen = strlen(key);
    const char *p = qs;
    while (*p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            const char *v = p + klen + 1;
            size_t i = 0;
            while (v[i] && v[i] != '&' && v[i] != ' ' && i + 1 < out_sz) {
                out[i] = v[i];
                i++;
            }
            out[i] = '\0';
            return true;
        }
        const char *amp = strchr(p, '&');
        if (!amp) break;
        p = amp + 1;
    }
    return false;
}

static void send_all(int fd, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, p + sent, len - sent, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            break;
        }
        sent += (size_t)n;
    }
}

static void send_response(int fd, const char *status, const char *ctype, const void *body, size_t len) {
    char hdr[512];
    int hlen = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Cache-Control: no-store\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n\r\n",
        status, ctype, len);
    send_all(fd, hdr, (size_t)hlen);
    if (len > 0 && body) send_all(fd, body, len);
}

static void handle_client(int fd) {
    char req[4096];
    ssize_t n = recv(fd, req, sizeof(req) - 1, 0);
    if (n <= 0) return;
    req[n] = '\0';

    char method[16] = {0}, target[1024] = {0};
    if (sscanf(req, "%15s %1023s", method, target) != 2) return;

    char *qmark = strchr(target, '?');
    char *qs = NULL;
    if (qmark) { *qmark = '\0'; qs = qmark + 1; }

    if (strcmp(target, "/") == 0 || strcmp(target, "/index.html") == 0) {
        load_html_file("web/c_viewer.html"); // Reload fresh on browser refresh (Cmd+R)!
        if (g_html_cache) {
            send_response(fd, "200 OK", "text/html; charset=utf-8", g_html_cache, g_html_len);
        } else {
            const char *msg = "Missing web/c_viewer.html";
            send_response(fd, "404 Not Found", "text/plain", msg, strlen(msg));
        }
        return;
    }

    if (strcmp(target, "/api/frame") == 0) {
        char val[64];
        int steps = 1, sel_id = -1;
        if (get_query_param(qs, "steps", val, sizeof(val))) steps = atoi(val);
        if (get_query_param(qs, "sel", val, sizeof(val)))   sel_id = atoi(val);
        if (steps < 0) steps = 0;
        if (steps > 1000) steps = 1000;

        double t0 = now_sec();
        for (int s = 0; s < steps; s++) world_step(g_world);
        double step_ms = (now_sec() - t0) * 1000.0;

        size_t flen = build_binary_frame(sel_id, step_ms, steps);
        send_response(fd, "200 OK", "application/octet-stream", g_frame_buf, flen);
        return;
    }

    if (strcmp(target, "/api/reset") == 0) {
        char val[64];
        EcologyMode eco = g_eco;
        int fmode = g_founder_mode;
        int scale = g_scale;
        int imode = g_world ? g_world->cfg.sw_inflow_mode : 2;
        if (get_query_param(qs, "eco", val, sizeof(val))) {
            if (strcmp(val, "E0") == 0) eco = ECO_E0;
            else if (strcmp(val, "E0m") == 0) eco = ECO_E0M;
            else if (strcmp(val, "E1") == 0) eco = ECO_E1;
            else eco = ECO_E2;
        }
        if (get_query_param(qs, "founder", val, sizeof(val))) {
            fmode = (strcmp(val, "seeded") == 0) ? 1 : 0;
        }
        if (get_query_param(qs, "scale", val, sizeof(val))) {
            scale = (atoi(val) >= 2) ? 2 : 1;
        }
        if (get_query_param(qs, "inflow", val, sizeof(val))) {
            imode = atoi(val);
        }
        unsigned int req_seed = 0;
        if (get_query_param(qs, "seed", val, sizeof(val)) && val[0] != '\0') {
            req_seed = (unsigned int)strtoul(val, NULL, 10);
        }
        reset_sim(eco, fmode, scale, imode, req_seed);
        char resp[160];
        snprintf(resp, sizeof(resp), "{\"ok\":true,\"mu\":%.3f,\"scale\":%d,\"inflow\":%d,\"alpha\":%.2f,\"seed\":%u}",
                 g_world->cfg.sw_C1_mu, g_scale, g_world->cfg.sw_inflow_mode, g_world->cfg.sw_alloc_alpha, g_world->cfg.seed);
        send_response(fd, "200 OK", "application/json", resp, strlen(resp));
        return;
    }

    if (strcmp(target, "/api/info") == 0) {
        char resp[128];
        snprintf(resp, sizeof(resp), "{\"seed\":%u,\"step\":%d}",
                 g_world ? g_world->cfg.seed : 0u, g_world ? g_world->step_count : 0);
        send_response(fd, "200 OK", "application/json", resp, strlen(resp));
        return;
    }

    if (strcmp(target, "/api/config") == 0) {
        char val[64];
        WorldConfig *c = &g_world->cfg;
        if (get_query_param(qs, "a2", val, sizeof(val)))     c->sw_A2_expandable = (atoi(val) != 0);
        if (get_query_param(qs, "b1", val, sizeof(val)))     c->sw_B1_predation  = (atoi(val) != 0);
        if (get_query_param(qs, "b2", val, sizeof(val)))     c->sw_B2_depletable = (atoi(val) != 0);
        if (get_query_param(qs, "b3", val, sizeof(val)))     c->sw_B3_crossfeed  = (atoi(val) != 0);
        if (get_query_param(qs, "x1", val, sizeof(val)))     c->sw_X1_exploit    = (atoi(val) != 0);
        if (get_query_param(qs, "orbit", val, sizeof(val))) {
            c->seasonal_blooms = (atoi(val) != 0);
            c->inflow_interval = c->seasonal_blooms ? 32 : 44;
        }
        if (get_query_param(qs, "radial", val, sizeof(val))) c->sw_radial_seg    = (atoi(val) != 0);
        if (get_query_param(qs, "gated", val, sizeof(val)))  c->sw_gated_eyes    = (atoi(val) != 0);
        if (get_query_param(qs, "niche", val, sizeof(val)))  c->sw_niche_struct  = (atoi(val) != 0);
        if (get_query_param(qs, "recomb", val, sizeof(val)))  { if (atoi(val)) c->sw_v5_flags |= V5_RECOMB;  else c->sw_v5_flags &= (uint8_t)~V5_RECOMB; }
        if (get_query_param(qs, "stretch", val, sizeof(val))) { if (atoi(val)) c->sw_v5_flags |= V5_STRETCH; else c->sw_v5_flags &= (uint8_t)~V5_STRETCH; }
        if (get_query_param(qs, "biomes", val, sizeof(val)))  { if (atoi(val)) c->sw_v5_flags |= V5_BIOMES;  else c->sw_v5_flags &= (uint8_t)~V5_BIOMES; }
        if (get_query_param(qs, "alpha", val, sizeof(val)))  c->sw_alloc_alpha   = (float)atof(val);
        if (get_query_param(qs, "inflow", val, sizeof(val))) c->sw_inflow_mode   = atoi(val);
        if (get_query_param(qs, "mu", val, sizeof(val)))     c->sw_C1_mu         = (float)atof(val);
        if (get_query_param(qs, "a3", val, sizeof(val)))     c->sw_A3_pleiotropy = (float)atof(val);
        if (get_query_param(qs, "hmix", val, sizeof(val)))   c->sw_C1_h_mix      = (float)atof(val);
        const char *ok = "{\"ok\":true}";
        send_response(fd, "200 OK", "application/json", ok, strlen(ok));
        return;
    }

    if (strcmp(target, "/api/action") == 0) {
        char tool[32] = {0}, vx[32] = {0}, vy[32] = {0};
        get_query_param(qs, "tool", tool, sizeof(tool));
        get_query_param(qs, "x", vx, sizeof(vx));
        get_query_param(qs, "y", vy, sizeof(vy));
        float wx = (float)atof(vx), wy = (float)atof(vy);
        int spawned_id = -1;
        if (strcmp(tool, "grazer") == 0) {
            Genome g = genome_founder_swimmer(&g_world->rng);
            int sl = world_spawn_org(g_world, &g, wx, wy, 0.0f, 72.0, 0, 0, 0, true);
            if (sl >= 0) spawned_id = g_world->orgs[sl].id;
        } else if (strcmp(tool, "pred") == 0) {
            Genome g = genome_founder_predator(&g_world->rng);
            int sl = world_spawn_org(g_world, &g, wx, wy, 0.0f, 86.0, 0, 0, 0, true);
            if (sl >= 0) spawned_id = g_world->orgs[sl].id;
        } else if (strcmp(tool, "feed") == 0) {
            int gn = g_world->grid_n, gmask = gn - 1;
            int gx0 = ((int)(wx * (float)gn / g_world->cfg.W)) & gmask;
            int gy0 = ((int)(wy * (float)gn / g_world->cfg.W)) & gmask;
            for (int dy = -3; dy <= 3; dy++) {
                for (int dx = -3; dx <= 3; dx++) {
                    if (dx * dx + dy * dy > 10) continue;
                    int idx = ((gy0 + dy) & gmask) * gn + ((gx0 + dx) & gmask);
                    g_world->chem[0][idx] += 4;
                    g_world->ledger.I += 4.0 * (double)CHEM_POT[0];
                }
            }
        }
        char resp[64];
        snprintf(resp, sizeof(resp), "{\"id\":%d}", spawned_id);
        send_response(fd, "200 OK", "application/json", resp, strlen(resp));
        return;
    }

    if (strcmp(target, "/api/snapshots") == 0) {
        mkdir("snapshots", 0755);
        DIR *d = opendir("snapshots");
        char resp[8192];
        size_t pos = 0;
        pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "{\"files\":[");
        int cnt = 0;
        if (d) {
            struct dirent *ent;
            while ((ent = readdir(d)) != NULL) {
                size_t len = strlen(ent->d_name);
                if (len > 4 && strcmp(ent->d_name + len - 4, ".emb") == 0) {
                    if (pos + len + 16 < sizeof(resp)) {
                        pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "%s\"%s\"", cnt ? "," : "", ent->d_name);
                        cnt++;
                    }
                }
            }
            closedir(d);
        }
        snprintf(resp + pos, sizeof(resp) - pos, "]}");
        send_response(fd, "200 OK", "application/json", resp, strlen(resp));
        return;
    }

    if (strcmp(target, "/api/save") == 0) {
        mkdir("snapshots", 0755);
        char raw[96] = {0}, clean[96] = {0};
        get_query_param(qs, "name", raw, sizeof(raw));
        size_t ci = 0;
        for (size_t i = 0; raw[i] && ci + 5 < sizeof(clean); i++) {
            char ch = raw[i];
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.') {
                clean[ci++] = ch;
            }
        }
        clean[ci] = '\0';
        if (ci == 0) {
            snprintf(clean, sizeof(clean), "snap_t%dk.emb", g_world->step_count / 1000);
        } else if (ci < 4 || strcmp(clean + ci - 4, ".emb") != 0) {
            strncat(clean, ".emb", sizeof(clean) - strlen(clean) - 1);
        }
        char path[256];
        snprintf(path, sizeof(path), "snapshots/%s", clean);
        bool ok = world_save(g_world, path);
        char resp[256];
        snprintf(resp, sizeof(resp), "{\"ok\":%s,\"name\":\"%s\",\"step\":%d}",
                 ok ? "true" : "false", clean, g_world->step_count);
        send_response(fd, "200 OK", "application/json", resp, strlen(resp));
        return;
    }

    if (strcmp(target, "/api/load") == 0) {
        char raw[96] = {0};
        get_query_param(qs, "name", raw, sizeof(raw));
        bool safe = (raw[0] != '\0' && strchr(raw, '/') == NULL && strstr(raw, "..") == NULL);
        char path[256];
        World *nw = NULL;
        if (safe) {
            snprintf(path, sizeof(path), "snapshots/%s", raw);
            nw = world_load(path);
        }
        if (nw) {
            if (g_world) world_destroy(g_world);
            g_world = nw;
            g_scale = (nw->grid_n >= 128) ? 2 : 1;
            g_eco = nw->cfg.sw_B1_predation ? ECO_E2 : (nw->cfg.sw_B2_depletable ? ECO_E1 : ECO_E0);
            char resp[360];
            snprintf(resp, sizeof(resp),
                     "{\"ok\":true,\"step\":%d,\"seed\":%u,\"scale\":%d,\"inflow\":%d,\"alpha\":%.2f,\"mu\":%.3f,\"a2\":%d,\"b1\":%d,\"b2\":%d,\"b3\":%d,\"gated\":%d,\"niche\":%d,\"recomb\":%d,\"stretch\":%d,\"biomes\":%d}",
                     nw->step_count, nw->cfg.seed, g_scale, nw->cfg.sw_inflow_mode, nw->cfg.sw_alloc_alpha, nw->cfg.sw_C1_mu,
                     nw->cfg.sw_A2_expandable ? 1 : 0, nw->cfg.sw_B1_predation ? 1 : 0,
                     nw->cfg.sw_B2_depletable ? 1 : 0, nw->cfg.sw_B3_crossfeed ? 1 : 0,
                     nw->cfg.sw_gated_eyes ? 1 : 0, nw->cfg.sw_niche_struct ? 1 : 0,
                     (nw->cfg.sw_v5_flags & V5_RECOMB) ? 1 : 0,
                     (nw->cfg.sw_v5_flags & V5_STRETCH) ? 1 : 0,
                     (nw->cfg.sw_v5_flags & V5_BIOMES) ? 1 : 0);
            send_response(fd, "200 OK", "application/json", resp, strlen(resp));
        } else {
            const char *err = "{\"ok\":false}";
            send_response(fd, "200 OK", "application/json", err, strlen(err));
        }
        return;
    }

    const char *nf = "Not found";
    send_response(fd, "404 Not Found", "text/plain", nf, strlen(nf));
}

int main(int argc, char **argv) {
    signal(SIGPIPE, SIG_IGN);
    int port = 8765;
    unsigned int cli_seed = 0;
    const char *snap_path = NULL;
    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "--seed") == 0 || strcmp(argv[i], "-s") == 0) && i + 1 < argc) {
            cli_seed = (unsigned int)strtoul(argv[++i], NULL, 10);
        } else if (strncmp(argv[i], "--seed=", 7) == 0) {
            cli_seed = (unsigned int)strtoul(argv[i] + 7, NULL, 10);
        } else if ((strcmp(argv[i], "--port") == 0 || strcmp(argv[i], "-p") == 0) && i + 1 < argc) {
            int p = atoi(argv[++i]);
            if (p > 0) port = p;
        } else if (strncmp(argv[i], "--port=", 7) == 0) {
            int p = atoi(argv[i] + 7);
            if (p > 0) port = p;
        } else if (strstr(argv[i], ".emb") != NULL) {
            snap_path = argv[i];
        } else {
            int p = atoi(argv[i]);
            if (p > 0) port = p;
        }
    }

    load_html_file("web/c_viewer.html");
    if (snap_path) {
        g_world = world_load(snap_path);
        if (g_world) {
            g_scale = (g_world->grid_n >= 128) ? 2 : 1;
            printf("  Loaded snapshot: %s (t = %d, seed = %u)\n", snap_path, g_world->step_count, g_world->cfg.seed);
        }
    }
    if (!g_world) {
        reset_sim(ECO_E2, 0, 2, 2, cli_seed); // Default: 2x Many Faint Wisps (1280x1280, alpha=1.40, gated eyes, zero dogpiles!)
    }

    int sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd < 0) { perror("socket"); return 1; }
    int yes = 1;
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(0x7f000001u); // 127.0.0.1 loopback
    addr.sin_port = htons((uint16_t)port);

    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(sfd);
        return 1;
    }
    if (listen(sfd, 16) < 0) {
        perror("listen");
        close(sfd);
        return 1;
    }

    printf("\n============================================================\n");
    printf("  Embodied ALife — Native -O3 C Simulation Server\n");
    printf("  Open in your browser:  http://127.0.0.1:%d\n", port);
    printf("  Active RNG seed:       %u\n", g_world->cfg.seed);
    printf("  Press Ctrl+C to stop.\n");
    printf("============================================================\n");
    fflush(stdout);

    for (;;) {
        int cfd = accept(sfd, NULL, NULL);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            break;
        }
        int nodelay = 1;
        setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
        handle_client(cfd);
        close(cfd);
    }

    close(sfd);
    if (g_world) world_destroy(g_world);
    free(g_frame_buf);
    free(g_html_cache);
    return 0;
}
