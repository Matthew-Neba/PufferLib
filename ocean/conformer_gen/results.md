# Conformer Gen Experiment Results

## c3602835 — conformer v29
- Run window: in-progress cycle (requested 30 min windows)
- Source: latest dashboard snapshot shared in chat
- Steps: 158.6M
- Epoch: 605
- SPS: 262.7K
- loss/kl: 2.080
- loss/old_kl: 2.361
- loss/clipfrac: 0.505
- loss/entropy: 2.393
- loss/policy: 0.015
- loss/total: 0.003
- env/perf: 0.000
- env/score: 0.000
- env/episode_length: 9900
- Notes: KL is far above target and clipfrac is elevated, indicating aggressive policy updates and likely clipping-dominated learning.

## bef9e28f — conformer v30
- Run window: ~33 minutes (live console run; target was 30 minutes)
- Changes: added `env/init_embed_ms` logging; reduced `learning_rate` to `8e-5`; reduced `ent_coef` to `5e-4`; tightened `target_kl` to `0.006`.
- Early/mid stability: `loss/kl` mostly `0.011–0.018`, `loss/clipfrac` mostly `0.12–0.14`.
- Notable peak snapshot: `Steps ~20.6M`, `env/perf 0.913`, `env/score 101.5`, `proposed 240`, `accepted 101.5`, `episode_return 0.845`.
- End-of-window snapshot: `Steps ~22.8M`, `loss/kl 0.016`, `loss/clipfrac 0.129`, `env/perf 0.104`, `env/score 63.25`, `env/mmff_ms 2093`, `env/init_embed_ms 40.8`.
- Notes: KL/clipfrac stayed controlled (major improvement), but `env/perf` was not sustained and regressed after the spike.
