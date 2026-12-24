// =========================================================================
// Embodied ALife — WebAssembly Bridge (Emscripten)
// Exposes the exact native C engine + EMB4 binary frame protocol to
// web/c_viewer.html for zero-install in-browser execution (GitHub Pages!).
// =========================================================================
#include "world.h"
#include "frame_pack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define WASM_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define WASM_EXPORT
#endif

static World *g_world = NULL;
static int g_scale = 2;
static uint8_t *g_frame_buf = NULL;
static size_t   g_frame_cap = 0;
static char     g_info_json[512];

static void init_world_wasm(int eco, int founder_mode, int scale, int inflow_mode, unsigned int seed) {
    if (seed == 0u) seed = (unsigned int)time(NULL) ^ 0x9E3779B9u;
    WorldConfig cfg = world_config_scaled((EcologyMode)eco, scale, seed);
    if (g_world) {
        cfg.sw_A2_expandable = g_world->cfg.sw_A2_expandable;
        cfg.sw_A3_pleiotropy = g_world->cfg.sw_A3_pleiotropy;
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
    cfg.sw_inflow_mode = (inflow_mode >= 0 && inflow_mode <= 2) ? inflow_mode : 2;
    g_scale = (scale >= 2) ? 2 : 1;
    g_world = world_create(&cfg);
    int area_mult = (g_scale >= 2) ? 4 : 1;
    if (founder_mode == 0) {
        world_seed_primordial(g_world, 48 * area_mult);
    } else {
        world_seed_ecosystem(g_world, 40 * area_mult, (eco == ECO_E2) ? (10 * area_mult) : 0);
    }
}

WASM_EXPORT void wasm_init(int eco, int founder, int scale, int inflow, unsigned int seed) {
    init_world_wasm(eco, founder, scale, inflow, seed);
}

WASM_EXPORT uint32_t wasm_seed(void) {
    return g_world ? (uint32_t)g_world->cfg.seed : 0u;
}

WASM_EXPORT int wasm_step_frame(int steps, int sel_id) {
    if (!g_world) init_world_wasm(ECO_E2, 0, 2, 2, 0u);
    if (steps < 0) steps = 0;
    if (steps > 1000) steps = 1000;
    for (int i = 0; i < steps; i++) world_step(g_world);
    size_t flen = pack_emb4_frame(g_world, sel_id, 0.0, steps, &g_frame_buf, &g_frame_cap);
    return (int)flen;
}

WASM_EXPORT uint8_t *wasm_frame_ptr(void) {
    return g_frame_buf;
}

WASM_EXPORT void wasm_config(const char *key, double val) {
    if (!g_world || !key) return;
    WorldConfig *c = &g_world->cfg;
    int iv = (int)val;
    if      (strcmp(key, "a2") == 0)      c->sw_A2_expandable = (iv != 0);
    else if (strcmp(key, "b1") == 0)      c->sw_B1_predation  = (iv != 0);
    else if (strcmp(key, "b2") == 0)      c->sw_B2_depletable = (iv != 0);
    else if (strcmp(key, "b3") == 0)      c->sw_B3_crossfeed  = (iv != 0);
    else if (strcmp(key, "x1") == 0)      c->sw_X1_exploit    = (iv != 0);
    else if (strcmp(key, "orbit") == 0)   { c->seasonal_blooms = (iv != 0); c->inflow_interval = c->seasonal_blooms ? 32 : 44; }
    else if (strcmp(key, "radial") == 0)  c->sw_radial_seg    = (iv != 0);
    else if (strcmp(key, "gated") == 0)   c->sw_gated_eyes    = (iv != 0);
    else if (strcmp(key, "niche") == 0)   c->sw_niche_struct  = (iv != 0);
    else if (strcmp(key, "recomb") == 0)  { if (iv) c->sw_v5_flags |= V5_RECOMB;  else c->sw_v5_flags &= (uint8_t)~V5_RECOMB; }
    else if (strcmp(key, "stretch") == 0) { if (iv) c->sw_v5_flags |= V5_STRETCH; else c->sw_v5_flags &= (uint8_t)~V5_STRETCH; }
    else if (strcmp(key, "biomes") == 0)  { if (iv) c->sw_v5_flags |= V5_BIOMES;  else c->sw_v5_flags &= (uint8_t)~V5_BIOMES; }
    else if (strcmp(key, "toxin") == 0)   { if (iv) c->sw_v5_flags |= V5_TOXIN;    else c->sw_v5_flags &= (uint8_t)~V5_TOXIN; }
    else if (strcmp(key, "shocks") == 0)  { if (iv) c->sw_v5_flags |= V5_SHOCKS;   else c->sw_v5_flags &= (uint8_t)~V5_SHOCKS; }
    else if (strcmp(key, "purerft") == 0) { if (iv) c->sw_v5_flags |= V6_PURE_RFT; else c->sw_v5_flags &= (uint8_t)~V6_PURE_RFT; }
    else if (strcmp(key, "alpha") == 0)   c->sw_alloc_alpha   = (float)val;
    else if (strcmp(key, "inflow") == 0)  c->sw_inflow_mode   = iv;
    else if (strcmp(key, "mu") == 0)      c->sw_C1_mu         = (float)val;
    else if (strcmp(key, "a3") == 0)      c->sw_A3_pleiotropy = (float)val;
    else if (strcmp(key, "hmix") == 0)    c->sw_C1_h_mix      = (float)val;
}

WASM_EXPORT void wasm_shock(int shock_type, int duration) {
    if (!g_world) return;
    if (shock_type > 0) g_world->cfg.sw_v5_flags |= V5_SHOCKS;
    world_trigger_shock(g_world, shock_type, duration);
}

WASM_EXPORT int wasm_action(const char *tool, float wx, float wy) {
    if (!g_world || !tool) return -1;
    if (strcmp(tool, "grazer") == 0) {
        Genome g = genome_founder_swimmer(&g_world->rng);
        int sl = world_spawn_org(g_world, &g, wx, wy, 0.0f, 72.0, 0, 0, 0, true);
        return (sl >= 0) ? g_world->orgs[sl].id : -1;
    } else if (strcmp(tool, "pred") == 0) {
        Genome g = genome_founder_predator(&g_world->rng);
        int sl = world_spawn_org(g_world, &g, wx, wy, 0.0f, 86.0, 0, 0, 0, true);
        return (sl >= 0) ? g_world->orgs[sl].id : -1;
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
    return -1;
}

WASM_EXPORT int wasm_save_file(const char *path) {
    if (!g_world || !path) return 0;
    return world_save(g_world, path) ? 1 : 0;
}

WASM_EXPORT const char *wasm_load_file(const char *path) {
    World *nw = path ? world_load(path) : NULL;
    if (!nw) return "{\"ok\":false}";
    if (g_world) world_destroy(g_world);
    g_world = nw;
    g_scale = (nw->grid_n >= 128) ? 2 : 1;
    snprintf(g_info_json, sizeof(g_info_json),
             "{\"ok\":true,\"step\":%d,\"seed\":%u,\"scale\":%d,\"inflow\":%d,\"alpha\":%.2f,\"mu\":%.3f,"
             "\"a2\":%d,\"b1\":%d,\"b2\":%d,\"b3\":%d,\"gated\":%d,\"niche\":%d,"
             "\"recomb\":%d,\"stretch\":%d,\"biomes\":%d,\"toxin\":%d,\"shocks\":%d,\"purerft\":%d}",
             nw->step_count, nw->cfg.seed, g_scale, nw->cfg.sw_inflow_mode, nw->cfg.sw_alloc_alpha, nw->cfg.sw_C1_mu,
             nw->cfg.sw_A2_expandable ? 1 : 0, nw->cfg.sw_B1_predation ? 1 : 0,
             nw->cfg.sw_B2_depletable ? 1 : 0, nw->cfg.sw_B3_crossfeed ? 1 : 0,
             nw->cfg.sw_gated_eyes ? 1 : 0, nw->cfg.sw_niche_struct ? 1 : 0,
             (nw->cfg.sw_v5_flags & V5_RECOMB) ? 1 : 0,
             (nw->cfg.sw_v5_flags & V5_STRETCH) ? 1 : 0,
             (nw->cfg.sw_v5_flags & V5_BIOMES) ? 1 : 0,
             (nw->cfg.sw_v5_flags & V5_TOXIN) ? 1 : 0,
             (nw->cfg.sw_v5_flags & V5_SHOCKS) ? 1 : 0,
             (nw->cfg.sw_v5_flags & V6_PURE_RFT) ? 1 : 0);
    return g_info_json;
}
