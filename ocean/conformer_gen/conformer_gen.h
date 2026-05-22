#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "rdkit/cffiwrapper.h"

#define CONFORMER_DATASET_ROOT "ocean/conformer_gen/dataset"
#define MOLECULE_FAMILY_ALKANE 0
#define MOLECULE_FAMILY_LIGNIN 1
#define MOLECULE_FAMILY_BOTH 2
#define MAX_HEAVY_ATOMS 130
#define MAX_NONRING_ROTATABLE_TORSIONS 65
#define MAX_PROPOSALS 220
#define MMFF_MAX_ITERS 700
#define MMFF_INTERMEDIATE_ITERS 4
#define TFD_THRESHOLD 0.12
#define COORD_SCALE 10.0f
#define LOG_GIBBS_FLOOR -100.0
#define PROPOSE_REWARD_BONUS 0.001f
#define EDIT_STEP_PENALTY -0.00005f
#define DUPLICATE_PROPOSE_PENALTY -0.0003f
#define ENERGY_IMPROVEMENT_SCALE 0.002f
#define ENERGY_IMPROVEMENT_CLAMP 5.0

// actions: set one non-ring torsion to one of six 60-degree buckets, or propose current conformer
#define ACTIONS_PER_TORSION 6
#define NUM_TORSION_ACTIONS (ACTIONS_PER_TORSION * MAX_NONRING_ROTATABLE_TORSIONS)
#define NUM_PROPOSE_ACTIONS 2
#define ACTION_PROPOSE NUM_TORSION_ACTIONS
#define NUM_ACTIONS (NUM_TORSION_ACTIONS + NUM_PROPOSE_ACTIONS)

// Give the agent enough edit actions to touch every torsion once before each proposal.
#define MAX_STEPS (12 * MAX_PROPOSALS)

// observations:
// globals: heavy atom count, torsion count, proposals, accepts, total log Gibbs score
// atoms: valid mask, atomic number, x/y/z for each padded heavy atom slot
// torsions: valid mask, gathered i/j/k/l atom features, sin/cos current bucket
#define GLOBAL_OBS_SIZE 5
#define ATOM_OBS_SIZE 5
#define TORSION_ATOM_FEATURE_SIZE 4
#define TORSION_OBS_SIZE (1 + 4 * TORSION_ATOM_FEATURE_SIZE + 2)
#define ATOM_OBS_OFFSET GLOBAL_OBS_SIZE
#define TORSION_OBS_OFFSET (ATOM_OBS_OFFSET + MAX_HEAVY_ATOMS * ATOM_OBS_SIZE)
#define OBS_SIZE (TORSION_OBS_OFFSET + MAX_NONRING_ROTATABLE_TORSIONS * TORSION_OBS_SIZE)

#define PI_F 3.14159265358979323846f

typedef struct {
    float perf;
    float score;
    float proposed;
    float accepted;
    float episode_return;
    float episode_length;
    float mmff_ms;
    float init_embed_ms;
    float n;
} Log;

typedef struct {
    char* json_path;
    char* smiles;
    char* molfile_path;
    double E0;
    double Z0;
    double tau;
} ConformerMolecule;

typedef struct {
    Log log;

    float* observations;
    float* actions;
    float* rewards;
    float* terminals;

    int num_agents;
    unsigned int rng;
    int owns_buffers;

    int episode_length;
    float episode_return;

    int num_proposed;
    int num_accepted;
    double total_log_gibbs_score;
    double finalized_log_gibbs_score;
    int pending_reset;

    int molecule_index;
    int molecule_family;
    int num_molecules;
    ConformerMolecule* molecules;

    ChemMol* mol_handle;
    int working_conf_id;
    int n_heavy_atoms;
    int n_nonring_rotatable_torsions;
    int valid_atom_mask[MAX_HEAVY_ATOMS];
    int atomic_numbers[MAX_HEAVY_ATOMS];
    int nonring_rotatable_torsion_atoms[MAX_NONRING_ROTATABLE_TORSIONS][4];
    int valid_nonring_rotatable_torsion_mask[MAX_NONRING_ROTATABLE_TORSIONS];
    double E0;
    double Z0;
    double tau;

    int current_torsion_bucket[MAX_NONRING_ROTATABLE_TORSIONS];
    float working_coords[MAX_HEAVY_ATOMS][3];

    int accepted_conf_ids[MAX_PROPOSALS];
    double episode_mmff_ms;
    double episode_init_embed_ms;
} ConformerGen;

// Return a monotonic timestamp in milliseconds for profiling work.
static double monotonic_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

// Clamp a scalar to [lo, hi].
static double clamp_double(double v, double lo, double hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// Compute log(exp(a) + exp(b)) without avoidable overflow or underflow.
static double logaddexp_stable(double a, double b) {
    if (isinf(a) && a < 0.0 && isinf(b) && b < 0.0) {
        return -INFINITY;
    }
    if (isinf(a) && a < 0.0) {
        return b;
    }
    if (isinf(b) && b < 0.0) {
        return a;
    }
    if (a > b) {
        return a + log1p(exp(b - a));
    }
    return b + log1p(exp(a - b));
}

// Check whether a string ends with the given suffix.
static bool has_suffix(const char* s, const char* suffix) {
    size_t n = strlen(s);
    size_t m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

// Check whether a filesystem path points to a directory.
static bool path_is_directory(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

// Allocate and return a joined filesystem path from two path parts.
static char* path_join(const char* a, const char* b) {
    size_t na = strlen(a);
    size_t nb = strlen(b);
    int need_slash = na > 0 && a[na - 1] != '/';
    char* out = (char*)malloc(na + (size_t)need_slash + nb + 1);

    memcpy(out, a, na);
    if (need_slash) {
        out[na] = '/';
    }
    memcpy(out + na + (size_t)need_slash, b, nb + 1);
    return out;
}

// Read a whole text file into a newly allocated null-terminated buffer.
static char* read_text_file(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    if (size < 0) {
        fclose(file);
        return NULL;
    }
    rewind(file);

    char* data = (char*)malloc((size_t)size + 1);
    if (data == NULL) {
        fclose(file);
        return NULL;
    }
    size_t read = fread(data, 1, (size_t)size, file);
    fclose(file);
    if (read != (size_t)size) {
        free(data);
        return NULL;
    }
    data[size] = '\0';
    return data;
}

// Find the start of a JSON value for a simple top-level key.
static const char* json_find_key(const char* json, const char* key) {
    char pattern[128];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char* pos = strstr(json, pattern);
    if (pos == NULL) {
        return NULL;
    }

    pos += n;
    while (*pos != '\0' && isspace((unsigned char)*pos)) {
        pos++;
    }
    if (*pos != ':') {
        return NULL;
    }
    pos++;
    while (*pos != '\0' && isspace((unsigned char)*pos)) {
        pos++;
    }
    return pos;
}

// Parse a required double value from a simple JSON object.
static bool json_double_required(const char* json, const char* key, double* out) {
    const char* pos = json_find_key(json, key);
    char* end = NULL;
    double value = pos == NULL ? 0.0 : strtod(pos, &end);
    if (pos == NULL || end == pos) {
        return false;
    }

    *out = value;
    return true;
}

// Parse an optional string value from a simple JSON object.
static char* json_string_optional(const char* json, const char* key) {
    const char* pos = json_find_key(json, key);
    if (pos == NULL || *pos != '"') {
        return NULL;
    }
    pos++;

    const char* end = pos;
    while (*end != '\0' && *end != '"') {
        end++;
    }
    if (*end != '"') {
        return NULL;
    }

    size_t n = (size_t)(end - pos);
    char* out = (char*)malloc(n + 1);
    memcpy(out, pos, n);
    out[n] = '\0';
    return out;
}

// Parse a required string value from a simple JSON object.
static bool json_string_required(const char* json, const char* key, char** out) {
    char* value = json_string_optional(json, key);
    if (value == NULL) {
        return false;
    }

    *out = value;
    return true;
}

// Add one more molecule to the environment's molecule list.
static bool add_molecule(ConformerGen* env, ConformerMolecule molecule) {
    ConformerMolecule* molecules = (ConformerMolecule*)realloc(
        env->molecules, (size_t)(env->num_molecules + 1) * sizeof(ConformerMolecule));
    if (molecules == NULL) {
        return false;
    }

    env->molecules = molecules;
    env->molecules[env->num_molecules] = molecule;
    env->num_molecules++;
    return true;
}

// Check whether a dataset path belongs to the selected molecule family.
static bool family_matches_path(int molecule_family, const char* path) {
    if (molecule_family == MOLECULE_FAMILY_BOTH) {
        return true;
    }
    if (molecule_family == MOLECULE_FAMILY_LIGNIN) {
        return strstr(path, "lignin") != NULL;
    }
    return strstr(path, "alkane") != NULL;
}

// Check whether a dataset path looks like a training split.
static bool is_train_path(const char* path) {
    return strstr(path, "_train") != NULL || strstr(path, "/train") != NULL;
}

// Load one molecule metadata JSON file and append it to the environment.
static bool load_molecule_json(ConformerGen* env, const char* dir_path, const char* filename) {
    char* json_path = path_join(dir_path, filename);
    char* json = read_text_file(json_path);
    if (json == NULL) {
        free(json_path);
        return false;
    }

    ConformerMolecule molecule;
    memset(&molecule, 0, sizeof(molecule));
    molecule.json_path = json_path;
    bool valid_constants =
        json_double_required(json, "E0", &molecule.E0) &&
        json_double_required(json, "Z0", &molecule.Z0) &&
        json_double_required(json, "tau", &molecule.tau);
    if (!valid_constants) {
        free(json);
        free(json_path);
        return false;
    }

    char* molfile = json_string_optional(json, "molfile");
    if (molfile != NULL) {
        molecule.molfile_path = path_join(dir_path, molfile);
        free(molfile);
    } else if (!json_string_required(json, "smiles", &molecule.smiles)) {
        free(json);
        free(json_path);
        return false;
    }

    free(json);
    if (!add_molecule(env, molecule)) {
        free(molecule.molfile_path);
        free(molecule.smiles);
        free(json_path);
        return false;
    }
    return true;
}

// Recursively scan the dataset tree and load matching training molecule JSON files.
static void scan_dataset_dir(ConformerGen* env, const char* dir_path) {
    DIR* dir = opendir(dir_path);
    if (dir == NULL) {
        fprintf(stderr, "conformer_gen: failed to open dataset directory: %s\n", dir_path);
        return;
    }

    struct dirent* entry = NULL;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        char* path = path_join(dir_path, entry->d_name);
        if (path_is_directory(path)) {
            scan_dataset_dir(env, path);
        } else if (is_train_path(dir_path) &&
                family_matches_path(env->molecule_family, dir_path) &&
                has_suffix(entry->d_name, ".json") &&
                strcmp(entry->d_name, "summary.json") != 0) {
            load_molecule_json(env, dir_path, entry->d_name);
        }
        free(path);
    }

    closedir(dir);
}

// Lazily load and cache conformer molecules for the selected molecule family. (shared for all vecenvs)
static void load_conformer_molecules(ConformerGen* env) {
    static ConformerMolecule* molecules[3] = {NULL, NULL, NULL};
    static int num_molecules[3] = {0, 0, 0};

    int family = env->molecule_family;
    if (molecules[family] != NULL) {
        env->molecules = molecules[family];
        env->num_molecules = num_molecules[family];
        return;
    }

    scan_dataset_dir(env, CONFORMER_DATASET_ROOT);
    if (env->num_molecules == 0) {
        fprintf(stderr, "conformer_gen: no conformer train molecules loaded\n");
        return;
    }

    molecules[family] = env->molecules;
    num_molecules[family] = env->num_molecules;
}

// Convert a torsion bucket index into its target angle in radians.
static float torsion_bucket_radians(int bucket) {
    float degrees = -180.0f + 60.0f * (float)bucket;
    return degrees * PI_F / 180.0f;
}

// Write one atom's atomic number and coordinates into a torsion observation slot, (leave at 0 if our current molecule does not have the atom)
static void write_atom_feature(float* observations, int offset, ConformerGen* env, int atom_idx) {
    if (!env->valid_atom_mask[atom_idx]) {
        return;
    }
    
    observations[offset + 0] = (float)env->atomic_numbers[atom_idx];
    observations[offset + 1] = env->working_coords[atom_idx][0];
    observations[offset + 2] = env->working_coords[atom_idx][1];
    observations[offset + 3] = env->working_coords[atom_idx][2];
}

// Center and scale molecule coordinates in place.
static void normalize_coords(float coords[MAX_HEAVY_ATOMS][3], int n) {
    float mean[3] = {0.0f, 0.0f, 0.0f};
    for (int i = 0; i < n; i++) {
        mean[0] += coords[i][0];
        mean[1] += coords[i][1];
        mean[2] += coords[i][2];
    }

    if (n > 0) {
        mean[0] /= (float)n;
        mean[1] /= (float)n;
        mean[2] /= (float)n;
    }

    for (int i = 0; i < n; i++) {
        coords[i][0] = (coords[i][0] - mean[0]) / COORD_SCALE;
        coords[i][1] = (coords[i][1] - mean[1]) / COORD_SCALE;
        coords[i][2] = (coords[i][2] - mean[2]) / COORD_SCALE;
    }
}

// Refresh normalized working coordinates from the current RDKit conformer.
static void update_working_coords(ConformerGen* env) {
    memset(env->working_coords, 0, sizeof(env->working_coords));
    int written = 0;
    chem_mol_get_coords(env->mol_handle, &env->working_coords[0][0], MAX_HEAVY_ATOMS, &written);

    normalize_coords(env->working_coords, env->n_heavy_atoms);
}

// Read current torsion buckets from RDKit into environment state.
static void sync_torsion_buckets_from_conformer(ConformerGen* env) {
    for (int i = 0; i < env->n_nonring_rotatable_torsions; i++) {
        int bucket = -1;
        chem_mol_get_torsion_bucket(env->mol_handle, i, &bucket);
        env->current_torsion_bucket[i] = bucket;
    }
}

// Fill the observation buffer from the current molecule and episode state.
static void compute_observations(ConformerGen* env) {
    // zero out the observations
    memset(env->observations, 0, (size_t)OBS_SIZE * sizeof(*env->observations));

    env->observations[0] = (float)env->n_heavy_atoms / (float)MAX_HEAVY_ATOMS;
    env->observations[1] = (float)env->n_nonring_rotatable_torsions / (float)MAX_NONRING_ROTATABLE_TORSIONS;
    env->observations[2] = (float)env->num_proposed / (float)MAX_PROPOSALS;
    env->observations[3] = (float)env->num_accepted / (float)MAX_PROPOSALS;
    env->observations[4] = (float)env->total_log_gibbs_score;

    for (int atom_idx = 0; atom_idx < env->n_heavy_atoms; atom_idx++) {
        int offset = ATOM_OBS_OFFSET + atom_idx * ATOM_OBS_SIZE;
        env->observations[offset + 0] = (float)env->valid_atom_mask[atom_idx];
        env->observations[offset + 1] = (float)env->atomic_numbers[atom_idx];
        env->observations[offset + 2] = env->working_coords[atom_idx][0];
        env->observations[offset + 3] = env->working_coords[atom_idx][1];
        env->observations[offset + 4] = env->working_coords[atom_idx][2];
    }

    for (int torsion_idx = 0; torsion_idx < env->n_nonring_rotatable_torsions; torsion_idx++) {
        int offset = TORSION_OBS_OFFSET + torsion_idx * TORSION_OBS_SIZE;
        env->observations[offset + 0] = (float)env->valid_nonring_rotatable_torsion_mask[torsion_idx];

        int feature_offset = offset + 1;
        for (int atom_slot = 0; atom_slot < 4; atom_slot++) {
            int atom_idx = env->nonring_rotatable_torsion_atoms[torsion_idx][atom_slot];
            write_atom_feature(env->observations, feature_offset, env, atom_idx);
            feature_offset += TORSION_ATOM_FEATURE_SIZE;
        }

        float radians = torsion_bucket_radians(env->current_torsion_bucket[torsion_idx]);
        env->observations[offset + TORSION_OBS_SIZE - 2] = sinf(radians);
        env->observations[offset + TORSION_OBS_SIZE - 1] = cosf(radians);
    }
}

// Allocate standalone buffers and load shared molecule metadata.
void allocate(ConformerGen* env) {
    env->num_agents = 1;
    load_conformer_molecules(env);

    env->observations = (float*)calloc(OBS_SIZE, sizeof(float));
    env->actions = (float*)calloc(1, sizeof(float));
    env->rewards = (float*)calloc(1, sizeof(float));
    env->terminals = (float*)calloc(1, sizeof(float));
    env->owns_buffers = 1;
}

// Free the current RDKit molecule and any buffers owned by this environment.
void deallocate(ConformerGen* env) {
    if (env->mol_handle != NULL) {
        chem_mol_free(env->mol_handle);
    }

    if (env->owns_buffers) {
        free(env->observations);
        free(env->actions);
        free(env->rewards);
        free(env->terminals);
    }

    env->mol_handle = NULL;
    env->observations = NULL;
    env->actions = NULL;
    env->rewards = NULL;
    env->terminals = NULL;
    env->owns_buffers = 0;
}

// Accumulate one finished episode's metrics into the log buffer.
void add_log(ConformerGen* env) {
    // perf: normalized Gibbs set score from accepted conformers, unlogged.
    // score: number of successful proposals, i.e. accepted conformers.
    env->log.perf += (float)(env->num_accepted > 0 ? exp(env->finalized_log_gibbs_score) : 0.0);
    env->log.score += (float)env->num_accepted;
    env->log.proposed += (float)env->num_proposed;
    env->log.accepted += (float)env->num_accepted;
    env->log.episode_return += env->episode_return;
    env->log.episode_length += env->episode_length;
    env->log.mmff_ms += (float)env->episode_mmff_ms;
    env->log.init_embed_ms += (float)env->episode_init_embed_ms;
    env->log.n += 1.0f;
}

// Mark the episode as failed, report why, and return zero reward.
static float fail_episode(ConformerGen* env, const char* message) {
    fprintf(stderr, "conformer_gen: %s\n", message);
    env->pending_reset = 1;
    return 0.0f;
}

// Minimize accepted conformers and compute the final log Gibbs score.
static void finalize_accepted_conformers(ConformerGen* env) {
    if (env->num_accepted <= 0) {
        env->finalized_log_gibbs_score = 0.0;
        return;
    }

    double mmff_start_ms = monotonic_ms();

    chem_mol_minimize_mmff_all_conformers(env->mol_handle, MMFF_MAX_ITERS, 0);
    env->episode_mmff_ms += monotonic_ms() - mmff_start_ms;

    double final_log_score = 0.0;
    bool have_score = false;
    for (int i = 0; i < env->num_accepted; i++) {
        double energy = 0.0;
        chem_mol_energy_mmff(env->mol_handle, env->accepted_conf_ids[i], &energy);
        double log_contribution = -((energy - env->E0) / env->tau) - log(env->Z0);
        if (log_contribution < LOG_GIBBS_FLOOR) {
            log_contribution = LOG_GIBBS_FLOOR;
        }
        final_log_score = have_score ? logaddexp_stable(final_log_score, log_contribution) : log_contribution;
        have_score = true;
    }
    env->finalized_log_gibbs_score = have_score ? final_log_score : 0.0;
}

// Build the selected molecule in RDKit and initialize environment molecule state.
static void load_selected_molecule(ConformerGen* env, const ConformerMolecule* molecule) {
    if (env->mol_handle != NULL) {
        chem_mol_free(env->mol_handle);
        env->mol_handle = NULL;
    }

    if (molecule->molfile_path != NULL) {
        chem_mol_from_molfile(molecule->molfile_path, &env->mol_handle);
    } else {
        chem_mol_from_smiles(molecule->smiles, &env->mol_handle);
    }

    env->E0 = molecule->E0;
    env->Z0 = molecule->Z0;
    env->tau = molecule->tau;
    chem_mol_num_heavy_atoms(env->mol_handle, &env->n_heavy_atoms);
    chem_mol_num_nonring_rotatable_torsions(env->mol_handle, &env->n_nonring_rotatable_torsions);
    if (env->n_heavy_atoms <= 0 || env->n_heavy_atoms > MAX_HEAVY_ATOMS) {
        fprintf(stderr, "conformer_gen: heavy atom count outside env limits: %s\n", molecule->json_path);
        abort();
    }
    if (env->n_nonring_rotatable_torsions < 0 ||
            env->n_nonring_rotatable_torsions > MAX_NONRING_ROTATABLE_TORSIONS) {
        fprintf(stderr, "conformer_gen: torsion count outside env limits: %s\n", molecule->json_path);
        abort();
    }

    for (int i = 0; i < env->n_heavy_atoms; i++) {
        env->valid_atom_mask[i] = 1;
    }
    int written_atomic_numbers = 0;
    chem_mol_get_atomic_numbers(env->mol_handle, env->atomic_numbers, MAX_HEAVY_ATOMS, &written_atomic_numbers);
    if (written_atomic_numbers != env->n_heavy_atoms) {
        fprintf(stderr, "conformer_gen: atomic number count mismatch\n");
        abort();
    }

    for (int i = 0; i < env->n_nonring_rotatable_torsions; i++) {
        env->valid_nonring_rotatable_torsion_mask[i] = 1;
        chem_mol_get_torsion_atoms(env->mol_handle, i, env->nonring_rotatable_torsion_atoms[i]);
    }

    unsigned int embed_seed = env->rng & 0x7fffffffU;
    env->working_conf_id = -1;
    double embed_start_ms = monotonic_ms();
    for (int attempt = 0; attempt < 10 && env->working_conf_id < 0; attempt++) {
        int conf_id = -1;
        if (chem_mol_init_conformer(env->mol_handle, embed_seed, &conf_id)) {
            env->working_conf_id = conf_id;
            break;
        }
        embed_seed = rand_r(&env->rng) & 0x7fffffffU;
    }
    if (env->working_conf_id < 0) {
        fprintf(stderr, "conformer_gen: chem_mol_init_conformer failed after retries: %s\n",
            molecule->json_path);
        abort();
    }
    env->episode_init_embed_ms += monotonic_ms() - embed_start_ms;

    update_working_coords(env);
    sync_torsion_buckets_from_conformer(env);
}

// Reset episode counters, load a random molecule, and recompute observations.
void c_reset(ConformerGen* env) {
    if (env->observations == NULL) {
        allocate(env);
    }

    env->episode_length = 0;
    env->episode_return = 0.0f;
    env->num_proposed = 0;
    env->num_accepted = 0;
    env->total_log_gibbs_score = 0.0;
    env->finalized_log_gibbs_score = 0.0;
    env->pending_reset = 0;
    env->episode_mmff_ms = 0.0;
    env->episode_init_embed_ms = 0.0;

    memset(env->valid_atom_mask, 0, sizeof(env->valid_atom_mask));
    memset(env->atomic_numbers, 0, sizeof(env->atomic_numbers));
    memset(env->nonring_rotatable_torsion_atoms, 0, sizeof(env->nonring_rotatable_torsion_atoms));
    memset(env->valid_nonring_rotatable_torsion_mask, 0, sizeof(env->valid_nonring_rotatable_torsion_mask));
    memset(env->accepted_conf_ids, 0, sizeof(env->accepted_conf_ids));
    memset(env->current_torsion_bucket, 0, sizeof(env->current_torsion_bucket));
    memset(env->working_coords, 0, sizeof(env->working_coords));

    if (env->num_molecules <= 0) {
        fprintf(stderr, "conformer_gen: no molecules available in c_reset\n");
        compute_observations(env);
        return;
    }

    int molecule_index = (int)(rand_r(&env->rng) % (unsigned int)env->num_molecules);
    load_selected_molecule(env, &env->molecules[molecule_index]);
    env->molecule_index = molecule_index;
    compute_observations(env);
}

// Evaluate the current conformation proposal and reward novel low-energy conformers. returns reward
static float propose_conformer(ConformerGen* env) {
    const float propose_bonus = PROPOSE_REWARD_BONUS;
    for (int i = 0; i < env->n_nonring_rotatable_torsions; i++) {
        if (!env->valid_nonring_rotatable_torsion_mask[i]) {
            continue;
        }

        chem_mol_set_torsion_bucket(env->mol_handle, i, env->current_torsion_bucket[i]);
    }

    double energy_before = 0.0;
    chem_mol_energy_mmff(env->mol_handle, env->working_conf_id, &energy_before);

    double mmff_start_ms = monotonic_ms();
    chem_mol_minimize_mmff_conf(env->mol_handle, env->working_conf_id, MMFF_INTERMEDIATE_ITERS);
    env->episode_mmff_ms += monotonic_ms() - mmff_start_ms;

    double energy = 0.0;
    chem_mol_energy_mmff(env->mol_handle, env->working_conf_id, &energy);
    double improvement = clamp_double(energy_before - energy, -ENERGY_IMPROVEMENT_CLAMP, ENERGY_IMPROVEMENT_CLAMP);
    float improvement_reward = (float)(improvement * (double)ENERGY_IMPROVEMENT_SCALE);

    // Log-space Gibbs contribution for this proposal. make sure we cap it so that we dont get NANs for really low
    // energies
    double log_contribution = -((energy - env->E0) / env->tau) - log(env->Z0);
    if (log_contribution < LOG_GIBBS_FLOOR) {
        log_contribution = LOG_GIBBS_FLOOR;
    }
    
    double gibbs_mass = exp(log_contribution);
    if (!isfinite(gibbs_mass)) {
        return fail_episode(env, "non-finite Gibbs mass");
    }

    bool novel = true;
    double min_tfd = 1e9;
    for (int i = 0; i < env->num_accepted; i++) {
        double tfd = 0.0;
        chem_mol_tfd_between_conformers(
            env->mol_handle, env->working_conf_id, env->accepted_conf_ids[i], &tfd);
        if (tfd < min_tfd) {
            min_tfd = tfd;
        }
        if (tfd < TFD_THRESHOLD) {
            novel = false;
            break;
        }
    }

    env->num_proposed += 1;
    if (!novel) {
        // Scale duplicate penalty by how close this is to prior accepted conformers.
        double novelty_frac = clamp_double(min_tfd / TFD_THRESHOLD, 0.0, 1.0);
        float duplicate_penalty = DUPLICATE_PROPOSE_PENALTY * (float)(1.0 + (1.0 - novelty_frac));
        return duplicate_penalty + improvement_reward;
    }
    if (env->num_accepted >= MAX_PROPOSALS) {
        return DUPLICATE_PROPOSE_PENALTY + improvement_reward;
    }

    int conf_id = -1;
    chem_mol_copy_conformer(env->mol_handle, &conf_id);

    env->accepted_conf_ids[env->num_accepted] = conf_id;
    env->num_accepted += 1;

    // Keep online total log Gibbs score for observations/diagnostics.
    env->total_log_gibbs_score = (env->num_accepted > 1) ?
        logaddexp_stable(env->total_log_gibbs_score, log_contribution) :
        log_contribution;

    // TorsionNet-like step reward: normalized Gibbs contribution for this accepted conformer.
    double reward = gibbs_mass;
    if (!isfinite(reward)) {
        return fail_episode(env, "non-finite reward from Gibbs update");
    }
    return propose_bonus + (float)reward + improvement_reward;
}

// Apply the agent action as either a torsion edit or conformer proposal. returns the reward
static float apply_action(ConformerGen* env) {
    int action = (int)env->actions[0];
    if (action >= ACTION_PROPOSE) {
        return propose_conformer(env);
    }

    // choose a torsion we don't currently have (remember torsion space is padded to MAX_TORSIONS)
    int torsion_idx = action / ACTIONS_PER_TORSION;
    int bucket = action % ACTIONS_PER_TORSION;
    if (!env->valid_nonring_rotatable_torsion_mask[torsion_idx]) {
        return EDIT_STEP_PENALTY;
    }

    chem_mol_set_torsion_bucket(env->mol_handle, torsion_idx, bucket);
    env->current_torsion_bucket[torsion_idx] = bucket;
    update_working_coords(env);
    return EDIT_STEP_PENALTY;
}

// Advance the environment by one action and reset on terminal episodes.
void c_step(ConformerGen* env) {
    float reward = 0.0f;
    if (env->mol_handle == NULL || env->num_molecules == 0) {
        reward = fail_episode(env, "step called without a loaded molecule");
    } else {
        reward = apply_action(env);
    }

    env->episode_length++;
    float terminal = (env->pending_reset ||
        env->episode_length >= MAX_STEPS ||
        env->num_proposed == MAX_PROPOSALS) ? 1.0f : 0.0f;

    if (terminal && !env->pending_reset) {
        // Use the final full MMFF minimize to give the agent an accurate terminal signal.
        finalize_accepted_conformers(env);
        reward += (float)exp(env->finalized_log_gibbs_score);
    }

    env->rewards[0] = reward;
    env->terminals[0] = terminal;
    env->episode_return += env->rewards[0];

    compute_observations(env);

    if (env->terminals[0]) {
        add_log(env);
        c_reset(env);
    }
}

// Rendering done here
void c_render(ConformerGen* env) {
    (void)env;
}

// Free environment resources owned by this env, if owned by vecenv, leave it be
void c_close(ConformerGen* env) {
    deallocate(env);
}
