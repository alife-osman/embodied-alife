#ifndef EMBODIED_FRAME_PACK_H
#define EMBODIED_FRAME_PACK_H

#include "world.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct {
    uint8_t *buf;
    size_t pos;
    size_t cap;
} FrameWriter;

static inline void fw_ensure(FrameWriter *wr, size_t need) {
    if (wr->pos + need <= wr->cap) return;
    size_t ncap = wr->cap ? wr->cap * 2 : (256 * 1024);
    while (ncap < wr->pos + need) ncap *= 2;
    wr->buf = (uint8_t *)realloc(wr->buf, ncap);
    wr->cap = ncap;
}
static inline void fw_u8(FrameWriter *wr, uint8_t v)   { fw_ensure(wr, 1); wr->buf[wr->pos++] = v; }
static inline void fw_i8(FrameWriter *wr, int8_t v)    { fw_u8(wr, (uint8_t)v); }
static inline void fw_u32(FrameWriter *wr, uint32_t v) { fw_ensure(wr, 4); memcpy(wr->buf + wr->pos, &v, 4); wr->pos += 4; }
static inline void fw_i32(FrameWriter *wr, int32_t v)  { fw_ensure(wr, 4); memcpy(wr->buf + wr->pos, &v, 4); wr->pos += 4; }
static inline void fw_f32(FrameWriter *wr, float v)    { fw_ensure(wr, 4); memcpy(wr->buf + wr->pos, &v, 4); wr->pos += 4; }

// Shared EMB4 binary frame packer used identically by native c_server.c and WebAssembly wasm_bridge.c
static inline size_t pack_emb4_frame(const World *w, int sel_id, double step_ms, int steps_run,
                                     uint8_t **buf_io, size_t *cap_io) {
    FrameWriter wr = { *buf_io, 0, *cap_io };
    fw_ensure(&wr, 128 * 1024);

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

    // Header ("EMB4" protocol: dynamic W/grid_n/islands + shock state + separate reef & toxin layers!)
    fw_u32(&wr, 0x454D4234u); // Magic "EMB4"
    fw_f32(&wr, w->cfg.W);
    fw_i32(&wr, gn);
    fw_i32(&wr, n_islands);
    fw_i32(&wr, w->step_count);
    fw_i32(&wr, n_alive);
    fw_i32(&wr, w->total_births);
    fw_i32(&wr, w->total_deaths);
    fw_i32(&wr, max_gen);
    fw_i32(&wr, w->total_pred_kills);
    fw_f32(&wr, rel_err);
    fw_f32(&wr, (float)step_ms);
    fw_i32(&wr, steps_run);
    fw_i32(&wr, sel_slot >= 0 ? 1 : 0);
    fw_i32(&wr, w->shock_type);
    fw_i32(&wr, w->shock_timer);
    fw_i32(&wr, w->shock_param);

    if (n_islands > 0) {
        for (int iy = 0; iy < tiles_per_side; iy++) {
            for (int ix = 0; ix < tiles_per_side; ix++) {
                float wx = 0.0f, wy = 0.0f;
                int st = world_island_state(w, ix, iy, &wx, &wy);
                if (st == 0)      wx = -(wx + 1.0f);
                else if (st == 2) wy = -(wy + 1.0f);
                fw_f32(&wr, wx);
                fw_f32(&wr, wy);
            }
        }
    }

    static const double CHEM_R[7]    = {  31.0, 146.0, 209.0, 209.0, 197.0,  65.0, 189.0 };
    static const double CHEM_G[7]    = { 154.0, 194.0, 130.0,  88.0,  71.0, 114.0,  47.0 };
    static const double CHEM_B[7]    = { 105.0,  46.0,  38.0,  88.0, 163.0, 214.0,  71.0 };
    static const double CHEM_GAIN[7] = {  0.22,  0.55,  0.55,  0.55,  0.55,  0.55,  0.45 };
    static const double CHEM_PRIO[7] = {  0.35,  1.00,  1.00,  1.00,  1.00,  1.00,  1.00 };
    int n_tiles = gn * gn;
    fw_ensure(&wr, (size_t)n_tiles * 5);
    uint8_t *tile5 = wr.buf + wr.pos;
    bool show_biomes = (w->cfg.sw_v5_flags & V5_BIOMES) != 0;
    bool show_toxin  = (w->cfg.sw_v5_flags & V5_TOXIN)  != 0;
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
            r_f += 2.0 * bw[0] +  5.0 * bw[1] - 4.0 * bw[2];
            g_f += 6.0 * bw[0] + 18.0 * bw[1] - 7.0 * bw[2];
            b_f += 16.0 * bw[0] + 14.0 * bw[1] + 2.0 * bw[2];
        }
        uint8_t mat_u8 = 0;
        if (w->cfg.sw_niche_struct) {
            int64_t mat = w->matrix[i];
            if (mat > 0) mat_u8 = (uint8_t)(mat > 255 ? 255 : mat);
        }
        uint8_t tox_u8 = 0;
        if (show_toxin) {
            int64_t tx = w->toxin[i];
            if (tx > 0) tox_u8 = (uint8_t)(tx > 255 ? 255 : tx);
        }
        int r = (int)r_f;
        int g = (int)g_f;
        int b = (int)b_f;
        tile5[i * 5 + 0] = (uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r));
        tile5[i * 5 + 1] = (uint8_t)(g < 0 ? 0 : (g > 255 ? 255 : g));
        tile5[i * 5 + 2] = (uint8_t)(b < 0 ? 0 : (b > 255 ? 255 : b));
        tile5[i * 5 + 3] = mat_u8;
        tile5[i * 5 + 4] = tox_u8;
    }
    wr.pos += (size_t)n_tiles * 5;

    for (int i = 0; i < w->cfg.max_orgs; i++) {
        const Organism *o = &w->orgs[i];
        if (!o->alive || o->n_cells == 0) continue;

        int n_sb = 0;
        for (int bi = 0; bi < o->n_bonds; bi++) {
            if (o->bonds[bi].stiffness >= 8.0f) n_sb++;
        }

        fw_i32(&wr, o->id);
        fw_i32(&wr, o->founder_id);
        fw_i32(&wr, o->generation);
        fw_u32(&wr, (uint32_t)(o->g.body_hash & 0xFFFFFFFFu));
        fw_u32(&wr, (uint32_t)(o->g.met_hash  & 0xFFFFFFFFu));
        fw_f32(&wr, o->heading);
        fw_f32(&wr, (float)o->E);
        fw_f32(&wr, o->g.theta_rep);
        fw_f32(&wr, (float)o->energy_from_chem);
        fw_f32(&wr, (float)o->energy_from_pred);
        fw_f32(&wr, o->out[3]);
        fw_f32(&wr, o->g.marks[0]);
        fw_u8(&wr, (uint8_t)o->n_cells);
        fw_u8(&wr, (uint8_t)o->target_cells);
        fw_u8(&wr, (uint8_t)o->g.n_hidden);
        fw_u8(&wr, o->g.surface_tag);
        fw_u8(&wr, (uint8_t)n_sb);
        fw_u8(&wr, 0); fw_u8(&wr, 0); fw_u8(&wr, 0);

        for (int k = 0; k < o->n_cells; k++) {
            const PhysCell *c = &w->cells[o->cell_ids[k]];
            fw_f32(&wr, c->x);
            fw_f32(&wr, c->y);
            fw_f32(&wr, c->radius);
            fw_f32(&wr, c->last_act);
            fw_f32(&wr, c->ray_dir_x);
            fw_f32(&wr, c->ray_dir_y);
            fw_f32(&wr, c->ray_hit_dist);
            fw_u8(&wr, (uint8_t)c->type);
            fw_i8(&wr, c->side);
            fw_u8(&wr, c->param_a);
            fw_u8(&wr, c->param_b);
        }
        for (int bi = 0; bi < o->n_bonds; bi++) {
            if (o->bonds[bi].stiffness < 8.0f) continue;
            fw_u8(&wr, (uint8_t)o->bonds[bi].a);
            fw_u8(&wr, (uint8_t)o->bonds[bi].b);
        }
        while (wr.pos & 3) fw_u8(&wr, 0);
    }

    if (sel_slot >= 0) {
        const Organism *s = &w->orgs[sel_slot];
        int H = s->g.n_hidden;
        fw_i32(&wr, H);
        for (int j = 0; j < MAX_SENS; j++) fw_f32(&wr, s->sens[j]);
        for (int i = 0; i < H; i++)        fw_f32(&wr, s->h[i]);
        for (int oi = 0; oi < MAX_OUTS; oi++) fw_f32(&wr, s->out[oi]);
        for (int i = 0; i < H; i++)
            for (int j = 0; j < MAX_SENS; j++) fw_f32(&wr, s->g.w_in[i][j]);
        for (int i = 0; i < H; i++)
            for (int k = 0; k < H; k++)        fw_f32(&wr, s->g.w_rec[i][k]);
        for (int oi = 0; oi < MAX_OUTS; oi++)
            for (int i = 0; i < H; i++)        fw_f32(&wr, s->g.w_out[oi][i]);
    }

    *buf_io = wr.buf;
    *cap_io = wr.cap;
    return wr.pos;
}

#endif // EMBODIED_FRAME_PACK_H
