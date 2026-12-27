// Native -O3 C Simulation Server for Embodied ALife
// Zero external dependencies (POSIX sockets + world.c)
// Streams compact binary frames to web/c_viewer.html at 3,000-6,000+ steps/sec!

#define _POSIX_C_SOURCE 200809L
#include "world.h"
#include "frame_pack.h"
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
// Binary Frame Packing (shared with WebAssembly via src/frame_pack.h!)
// =========================================================================
static size_t build_binary_frame(int sel_id, double step_ms, int steps_run) {
    return pack_emb4_frame(g_world, sel_id, step_ms, steps_run, &g_frame_buf, &g_frame_cap);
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
        if (get_query_param(qs, "toxin", val, sizeof(val)))   { if (atoi(val)) c->sw_v5_flags |= V5_TOXIN;    else c->sw_v5_flags &= (uint8_t)~V5_TOXIN; }
        if (get_query_param(qs, "shocks", val, sizeof(val)))  { if (atoi(val)) c->sw_v5_flags |= V5_SHOCKS;   else c->sw_v5_flags &= (uint8_t)~V5_SHOCKS; }
        if (get_query_param(qs, "purerft", val, sizeof(val))) { if (atoi(val)) c->sw_v5_flags |= V6_PURE_RFT; else c->sw_v5_flags &= (uint8_t)~V6_PURE_RFT; }
        if (get_query_param(qs, "alpha", val, sizeof(val)))  c->sw_alloc_alpha   = (float)atof(val);
        if (get_query_param(qs, "inflow", val, sizeof(val))) c->sw_inflow_mode   = atoi(val);
        if (get_query_param(qs, "mu", val, sizeof(val)))     c->sw_C1_mu         = (float)atof(val);
        if (get_query_param(qs, "a3", val, sizeof(val)))     c->sw_A3_pleiotropy = (float)atof(val);
        if (get_query_param(qs, "hmix", val, sizeof(val)))   c->sw_C1_h_mix      = (float)atof(val);
        const char *ok = "{\"ok\":true}";
        send_response(fd, "200 OK", "application/json", ok, strlen(ok));
        return;
    }

    if (strcmp(target, "/api/shock") == 0) {
        char val[32] = {0};
        int st = 0, dur = 0;
        if (get_query_param(qs, "type", val, sizeof(val))) st = atoi(val);
        if (get_query_param(qs, "dur",  val, sizeof(val))) dur = atoi(val);
        if (st > 0) g_world->cfg.sw_v5_flags |= V5_SHOCKS;
        world_trigger_shock(g_world, st, dur);
        char resp[128];
        snprintf(resp, sizeof(resp), "{\"ok\":true,\"type\":%d,\"timer\":%d,\"param\":%d}",
                 g_world->shock_type, g_world->shock_timer, g_world->shock_param);
        send_response(fd, "200 OK", "application/json", resp, strlen(resp));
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
        typedef struct { char name[128]; time_t mtime; } SnapItem;
        SnapItem items[256];
        int n_items = 0;
        if (d) {
            struct dirent *ent;
            while ((ent = readdir(d)) != NULL && n_items < 256) {
                size_t len = strlen(ent->d_name);
                if (len > 4 && len < sizeof(items[0].name) && strcmp(ent->d_name + len - 4, ".emb") == 0) {
                    char fpath[256];
                    snprintf(fpath, sizeof(fpath), "snapshots/%s", ent->d_name);
                    struct stat st;
                    time_t mt = (stat(fpath, &st) == 0) ? st.st_mtime : 0;
                    memcpy(items[n_items].name, ent->d_name, len + 1);
                    items[n_items].mtime = mt;
                    n_items++;
                }
            }
            closedir(d);
        }
        // Sort newest-first by modification time (tie-break reverse alphabetical)
        for (int a = 0; a < n_items; a++) {
            for (int b = a + 1; b < n_items; b++) {
                if (items[b].mtime > items[a].mtime ||
                    (items[b].mtime == items[a].mtime && strcmp(items[b].name, items[a].name) > 0)) {
                    SnapItem tmp = items[a]; items[a] = items[b]; items[b] = tmp;
                }
            }
        }
        int limit = (n_items < 10) ? n_items : 10;
        char resp[8192];
        size_t pos = 0;
        pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "{\"sorted\":true,\"files\":[");
        for (int i = 0; i < limit; i++) {
            size_t len = strlen(items[i].name);
            if (pos + len + 16 < sizeof(resp)) {
                pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "%s\"%s\"", i ? "," : "", items[i].name);
            }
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
            char resp[460];
            snprintf(resp, sizeof(resp),
                     "{\"ok\":true,\"step\":%d,\"seed\":%u,\"scale\":%d,\"inflow\":%d,\"alpha\":%.2f,\"mu\":%.3f,\"a2\":%d,\"b1\":%d,\"b2\":%d,\"b3\":%d,\"gated\":%d,\"niche\":%d,\"recomb\":%d,\"stretch\":%d,\"biomes\":%d,\"toxin\":%d,\"shocks\":%d,\"purerft\":%d}",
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
