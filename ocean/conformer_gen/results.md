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
