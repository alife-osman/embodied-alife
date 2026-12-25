#ifndef EMBODIED_WORLD_H
#define EMBODIED_WORLD_H

#include <stdint.h>
#include <stdbool.h>

#define CHEM_K        8
#define GRID_N        64    // Default 1x chemical grid width
#define GRID_N_MAX    128   // Max chemical grid width (2x archipelago = 128x128)
#define MAX_BLUEPRINT 16   // Blueprint nodes (mirrored nodes expand up to MAX_BODY_CELLS)
#define MAX_BODY_CELLS 24
#define MAX_BONDS     32
#define MAX_HINGES    16
#define MAX_SENS      11
#define MAX_HIDDEN    16
#define MAX_OUTS      8
#define N_MARKS       4
#define MAX_ORGS      1600
#define MAX_CELLS     (MAX_ORGS * 12)
#define HASH_N        64
#define HASH_N_MAX    128

typedef enum {
    CELL_GUT    = 0,  // Enzyme metabolism ENZ(param_a -> param_b)
    CELL_MUSCLE = 1,  // Contractile/hinge actuator driven by CTRNN output
    CELL_EYE    = 2,  // Directional vision ray + stereo chemo sensor
    CELL_JAW    = 3,  // Contact predation (B1)
    CELL_ARMOR  = 4,  // Hardened physical shield
    CELL_BRAIN  = 5,  // Unlocks +2 extra CTRNN hidden neurons (when A2 ON)
    CELL_FIN    = 6,  // Hydrodynamic stabilizer / keel fin (low g_par, high lateral yaw damping g_perp)
    CELL_TOXIN  = 7,  // Chemical defense / venom / allelopathy gland (secretes short-lived energy-conserving toxin plume)
    CELL_CILIA  = 8,  // Slip-limited low-Re swimming cilia (1-mutation motility ramp from 1G; shed by large RFT swimmers!)
    CELL_TYPE_COUNT = 9
} CellType;

typedef enum {
    SHOCK_NONE      = 0,
    SHOCK_STORM     = 1, // Super-Storm / Current Reversal: 2.5x reversed Gyre currents + scouring
    SHOCK_UPWELLING = 2, // Chemical Upwelling Shift: non-cradle inflow shifts C0 -> C1/C2
    SHOCK_BLEACH    = 3  // Reef Bleaching / Relocation: rapid coral dissolution in 1 quadrant + opposite bloom
} ShockType;

typedef enum {
    ECO_E0  = 0, // Clamped static
    ECO_E0M = 1, // Clamped moving patches + alternating inflow
    ECO_E1  = 2, // Depletable + cross-feeding (no predation)
    ECO_E2  = 3  // Depletable + cross-feeding + predation
} EcologyMode;

typedef struct {
    int8_t  parent;       // -1 for root cell (node 0), else index in blueprint
    int8_t  type;         // CellType
    int8_t  mirror;       // 1 = spawn bilateral twin at -angle (when parent >= 0 & angle != 0,pi)
    uint8_t param_a;      // GUT: substrate chem a (0..6); MUSCLE: out idx; ARMOR: hardness 1..8
    uint8_t param_b;      // GUT: product chem b (1..7);   MUSCLE: phase/gain; EYE: fov/range
    float   angle;        // Attachment angle relative to parent heading (rad)
    float   rest_len;     // Bond rest length (default ~8.2)
} BlueprintNode;

typedef struct {
    int n_nodes;
    BlueprintNode nodes[MAX_BLUEPRINT];
    int n_hidden;                           // Active CTRNN hidden units (4..MAX_HIDDEN)
    float w_in[MAX_HIDDEN][MAX_SENS];       // Input -> hidden weights
    float w_rec[MAX_HIDDEN][MAX_HIDDEN];    // Hidden -> hidden recurrent weights
    float bias[MAX_HIDDEN];                 // Hidden biases
    float tau[MAX_HIDDEN];                  // Time constants in [0.4, 8.0]
    float w_out[MAX_OUTS][MAX_HIDDEN];      // Hidden -> actuator weights
    float b_out[MAX_OUTS];                  // Actuator biases
    uint8_t surface_tag;                    // 8-bit heritable color/signature tag
    float theta_rep;                        // Reproduction energy threshold
    float marks[N_MARKS];                   // Zero-cost, deletion-immune neutral control genes!
    uint64_t body_hash;                     // Structural body-plan hash (for T_ex)
    uint64_t met_hash;                      // Structural metabolic-edge hash (for T_ex)
} Genome;

typedef struct {
    int   org_idx;
    int   bp_idx;
    int8_t side;        // 0 = center, +1 = left, -1 = right (mirrored)
    int8_t type;
    uint8_t param_a, param_b;
    float x, y;
    float vx, vy;
    float fx, fy;
    float radius;
    float mass;
    float last_act;     // Recent activation / firing level (for live visualization!)
    float ray_hit_dist; // EYE visualization: distance to hit (0..ray_len)
    float ray_dir_x, ray_dir_y;
} PhysCell;

typedef struct {
    int a, b;           // Indices into org->cell_ids (local 0..n_cells-1)
    float rest_len;
    float stiffness;
    int muscle_out;     // -1 if passive, else actuator output index
} Bond;

typedef struct {
    int a, b, c;        // Local cell indices (b is pivot MUSCLE cell)
    float rest_phi;     // Rest bend angle (0 = straight)
    float stiffness;
    int muscle_out;     // CTRNN output index driving target bend
} Hinge;

typedef struct {
    bool alive;
    int id, parent_id, founder_id, generation, birth_step, age;
    double E;                               // Free metabolic energy (quanta)
    Genome g;

    // Developed physical body (references into World->cells)
    int n_cells;                            // Currently grown cells
    int target_cells;                       // Full mature cell count (expanded with mirrors)
    int cell_ids[MAX_BODY_CELLS];           // Indices in World->cells[]
    int n_bonds;
    Bond bonds[MAX_BONDS];
    int n_hinges;
    Hinge hinges[MAX_HINGES];

    // CTRNN live state
    float h[MAX_HIDDEN];
    float sens[MAX_SENS];
    float out[MAX_OUTS];
    float heading;                          // Current body orientation (rad)
    float pain_accum;                       // Tactile/bite damage sensed this step
    double energy_from_chem;
    double energy_from_pred;
} Organism;

typedef struct {
    float W;                    // Continuous torus width (640.0 for 1x, 1280.0 for 2x archipelago)
    int   grid_n;               // Chemical & hash grid width (64 or 128, power of 2!)
    float dt;                   // Physics dt (default 0.12)
    int   max_orgs;             // Default 360 (1x) or 1440 (2x)

    // LMW Switches (exact 1-to-1 mapping!)
    bool  sw_A2_expandable;     // Fixed vs expandable body & CTRNN
    float sw_A3_pleiotropy;     // 0.0 = modular, >0 = developmental coupling
    bool  sw_B1_predation;      // JAW contact biting enabled
    bool  sw_B2_depletable;     // false = clamped fields, true = depletable
    bool  sw_B3_crossfeed;      // false = products/corpses to sink, true = released to grid
    float sw_C1_mu;             // Point mutation rate per birth
    float sw_C1_h_mix;          // Horizontal gene blending probability on contact
    bool  sw_X1_exploit;        // Planted uphill-enzyme free-lunch exploit
    bool  moving_patches;       // Abiotic moving patches + alternating inflow (E0m)
    bool  seasonal_blooms;      // Rotating quadrant blooms & droughts (forces active migration!)
    bool  sw_radial_seg;        // Optional 3x/4x radial symmetry rings + Hox-style segment duplication
    float sw_alloc_alpha;       // LMW F2 shared physiological allocation f(x)=x^alpha (0=independent, 2=specialist!)
    int   sw_inflow_mode;       // 0=Archipelago Islands, 1=Uniform Dispersed, 2=Many Faint Wisps (LMW F2 P3!)
    bool  sw_gated_eyes;        // Developmentally gated eye synaptogenesis (prevents neutral drift on silent eL..tR)
    bool  sw_niche_struct;      // Persistent secreted biofilm/coral matrix (nutrient trapping + physical predator refugia!)
    uint8_t sw_v5_flags;        // v5 modular toggle bitmask (tucked in padding byte -> zero change to sizeof(WorldConfig)!)

    // Chemistry & Ecology constants
    int   inflow_rho;           // Molecules added per patch cell per inflow tick
    int   inflow_interval;      // Steps between inflow pulses (default 4)
    float e_build;              // Structural biomass energy per cell (default 12.0)
    float pred_eff;             // Trophic efficiency eta (default 0.70)
    float maint_base;           // Base maintenance per organism per step
    float maint_cell;           // Maintenance per cell per step
    float copy_cost;            // Energy cost to heat per blueprint node on repro
    int   max_age;              // Senescence cap (0 = none, default 6000)
    unsigned int seed;
} WorldConfig;

typedef struct {
    // Exact Energy Ledger (invariant: E_chem + E_orgs + H + S - I - R - X == const)
    double I;                   // Cumulative inflow energy
    double H;                   // Cumulative heat dissipated
    double S;                   // Cumulative sink outflow
    double R;                   // Cumulative clamped-mode reservoir delta
    double X;                   // Cumulative exploit X1 energy created
    double initial_energy;      // Baseline energy at t=0
} EnergyLedger;

typedef struct {
    int step;
    int alive;
    int total_cells;
    int births;
    int deaths;
    int max_gen;
    int active_founders;
    int unique_body_hashes;
    int unique_met_hashes;
    double mean_cells;
    double mean_hidden;
    double mean_speed;
    double frac_predators;      // Fraction of orgs with >=1 JAW cell
    double total_energy_err;    // |ledger invariant error|
    double mean_mark0;
    double sd_mark0;
} WorldStats;

typedef struct {
    WorldConfig cfg;
    EnergyLedger ledger;
    int step_count;
    int next_org_id;
    int total_births;
    int total_deaths;
    int total_pred_kills;
    int total_recombs;
    unsigned int rng;

    // Chemical grid (K x grid_n x grid_n exact int64 molecules, up to GRID_N_MAX^2)
    int grid_n;
    int hash_n;
    int64_t chem[CHEM_K][GRID_N_MAX * GRID_N_MAX];
    int64_t chem_tmp[GRID_N_MAX * GRID_N_MAX];
    int64_t chem_clamp_ref[CHEM_K][GRID_N_MAX * GRID_N_MAX];
    int64_t matrix[GRID_N_MAX * GRID_N_MAX]; // Persistent secreted biofilm/coral structural matrix (MATRIX_POT=2 E/unit)

    // Organism & Cell pools
    Organism *orgs;
    PhysCell *cells;
    int max_cells;
    int n_active_cells;         // Rebuilt each step for tight spatial hash & physics

    // Spatial hash (chained linked list, zero allocations per step)
    int hash_head[HASH_N_MAX * HASH_N_MAX];
    int *cell_next;             // Size max_cells
    int *cell_slot_free;        // Free cell stack
    int n_free_cells;

    // Local proprioceptive stretch-fatigue state per hinge (stored outside Organism -> v1/v2 snapshot compat!)
    float hinge_stretch[MAX_ORGS][MAX_HINGES];

    // v5.3 Creature-emitted short-lived toxin plume field (TOXIN_POT=2 E/unit, fast decay -> Heat H)
    int64_t toxin[GRID_N_MAX * GRID_N_MAX];
    uint8_t toxin_tag[GRID_N_MAX * GRID_N_MAX];
    uint8_t toxin_tag_tmp[GRID_N_MAX * GRID_N_MAX];

    // v5.3 Selective environmental shocks / catastrophes (Punctuated Equilibrium)
    int shock_type;      // ShockType (0=none, 1=storm, 2=upwelling, 3=bleach)
    int shock_timer;     // Steps remaining in active shock (0 when calm)
    int next_shock_step; // Step count at which next aperiodic shock begins
    int shock_param;     // Context param (upwelling chem 1/2, bleach quadrant 0..3, storm sign)
    int total_shocks;    // Cumulative shocks triggered
    double ledger_H_comp; // Kahan compensation for w->ledger.H (zero snapshot layout change!)
    double ledger_S_comp; // Kahan compensation for w->ledger.S (zero snapshot layout change!)
} World;

#define MATRIX_POT    1LL
#define MATRIX_MAX    24LL
#define TOXIN_POT     2LL
#define TOXIN_MAX     24LL

#define V5_RECOMB     (1u << 0) // Modular kin-matched recombination (organ subtree + whole-neuron CTRNN crossover)
#define V5_STRETCH    (1u << 1) // Local proprioceptive stretch-reflex (no global clock), capped & costlier than neural CPG
#define V5_BIOMES     (1u << 2) // 3 smooth physical ocean biomes (Pelagic Gyre / Sunlit Shallows / Abyssal Trench) + reef sweet-spot
#define V5_TOXIN      (1u << 3) // Creature-emitted toxins (CELL_TOXIN) + aposematic warning colors
#define V5_SHOCKS     (1u << 4) // Aperiodic selective environmental shocks (Super-Storm / Upwelling / Bleaching)
#define V6_PURE_RFT   (1u << 5) // Arm U+ pure-physics locomotion: Strang-split Galerkin RFT + CELL_CILIA + proprioceptive CPGs (zero k_scull!)
#define V5_ALL        (V5_RECOMB | V5_STRETCH | V5_BIOMES | V5_TOXIN | V5_SHOCKS | V6_PURE_RFT)

extern const int64_t CHEM_POT[CHEM_K];

// Presets & Lifecycle
WorldConfig world_default_config(EcologyMode eco, unsigned int seed);
WorldConfig world_config_scaled(EcologyMode eco, int scale, unsigned int seed);
Genome      genome_founder_protocell(unsigned int *rng);
Genome      genome_founder_swimmer(unsigned int *rng);
Genome      genome_founder_predator(unsigned int *rng);
void        genome_compute_hashes(Genome *g);

World *world_create(const WorldConfig *cfg);
void   world_destroy(World *w);
bool   world_save(const World *w, const char *path);
World *world_load(const char *path);
int    world_spawn_org(World *w, const Genome *g, float wx, float wy, float heading,
                       double start_E, int parent_id, int founder_id, int generation, bool start_mature);
void   world_seed_ecosystem(World *w, int n_swimmers, int n_predators);
void   world_seed_primordial(World *w, int n_protocells);

// Core stepping & diagnostics
void       world_step(World *w);
void       world_trigger_shock(World *w, int shock_type, int duration);
void       world_biome_at(float W, float x, float y, float out_w[3], float *out_vx, float *out_vy);
int        world_island_state(const World *w, int ix, int iy, float *out_wx, float *out_wy);
double     world_energy_chem(const World *w);
double     world_energy_matrix(const World *w);
double     world_energy_toxin(const World *w);
double     world_energy_orgs(const World *w);
double     world_ledger_error(const World *w);
WorldStats world_compute_stats(const World *w);

#endif // EMBODIED_WORLD_H
