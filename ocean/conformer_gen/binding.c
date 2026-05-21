#include "conformer_gen.h"

#define NUM_ATNS 1
#define ACT_SIZES {NUM_ACTIONS}
#define OBS_TENSOR_T FloatTensor

#define Env ConformerGen
#include "vecenv.h"

void my_init(Env* env, Dict* kwargs) {
    env->num_agents = 1;
    env->owns_buffers = 0;

    env->molecule_family = (int)dict_get(kwargs, "molecule_family")->value;
    load_conformer_molecules(env);
}

void my_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "proposed", log->proposed);
    dict_set(out, "accepted", log->accepted);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "mmff_ms", log->mmff_ms);
    dict_set(out, "init_embed_ms", log->init_embed_ms);
}
