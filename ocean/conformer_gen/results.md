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

## c9bc05ef — conformer v31
- Run window: 30 minutes (`timeout --signal=INT 1800`)
- Changes: `MMFF_MAX_ITERS 420 -> 500`, `ent_coef 0.0005 -> 0.0002`, `target_kl 0.006 -> 0.005`.
- Stability: `loss/kl` stayed controlled around `0.011–0.017`; `loss/clipfrac` around `0.125–0.139`.
- End-of-window snapshot: `Steps ~22.1M`, `env/perf 0.341`, `env/score 88.9`, `proposed 180.7`, `accepted 88.9`, `episode_return 0.269`, `episode_length 2835`, `env/mmff_ms 2089.7`, `env/init_embed_ms 23.9`.
- Peak snapshot seen in window: `env/perf 0.386` (with `proposed 240`, `accepted 64`, `episode_return 0.271`).
- Notes: better than v30 end-state and still stable, but `perf` remains far from sustained `>= 1.0`.

## 44429e64 — conformer v32
- Run window: 30 minutes (`timeout --signal=INT 1800`, stopped at ~30m)
- Changes: `MMFF_MAX_ITERS 500 -> 600`, `learning_rate 8e-5 -> 1e-4`.
- Stability: `loss/kl` stayed around `0.011–0.018`; `loss/clipfrac` around `0.127–0.139`; no OOM/crash loops.
- Notable peak snapshot: `env/perf 0.529`, `env/score 102.0`, `proposed 240`, `accepted 102.0`, `episode_return 0.466`.
- End-of-window snapshot: `Uptime ~30m31s`, `Steps ~18.8M`, `env/perf 0.179`, `env/score 80.357`, `proposed 233.786`, `accepted 80.357`, `episode_return 0.127`, `episode_length 1976.5`, `env/mmff_ms 1914.853`, `env/init_embed_ms 23.836`.
- Notes: stronger peaks than v31 but still non-sustained; performance collapses after proposal saturation phases.

## 98e87941 — conformer v33
- Run window: long live run (manual stop after sustained samples)
- Changes: `MAX_PROPOSALS 240 -> 200`, `NUM_PROPOSE_ACTIONS 2 -> 1`.
- Stability: remained stable with no OOM/crash loops; `loss/kl` roughly `0.012–0.023`, `loss/clipfrac` roughly `0.126–0.160`.
- Representative late snapshot: `Steps ~16.0M`, `env/perf 0.026`, `env/score 11.686`, `proposed 12.693`, `accepted 11.686`, `episode_return -0.082`, `episode_length 2400`, `env/mmff_ms 404.496`, `env/init_embed_ms 23.709`.
- Notes: proposal pressure reduction was too strong; exploration/proposal throughput collapsed, and `perf` stayed far below prior runs.

## ac344727 — conformer v34
- Run window: early-stop validation window (manual interrupt after stable representative samples)
- Changes: restored `MAX_PROPOSALS` to `240` while keeping `NUM_PROPOSE_ACTIONS = 1`.
- Stability: no OOM/crash loop; `loss/kl` around `0.013`, `loss/clipfrac` around `0.129–0.138`.
- Representative snapshot: `Steps ~4.8M`, `env/perf 0.024`, `env/score 8.129`, `proposed 8.404`, `accepted 8.129`, `episode_return -0.112`, `episode_length 2880`, `env/mmff_ms 304.295`, `env/init_embed_ms 23.616`.
- Notes: still too little proposal throughput; underexplores and underperforms.

## 0f6b4b3f — conformer v35
- Run window: full 30-minute live window (manual stop after crossing 30m uptime)
- Changes: restored `NUM_PROPOSE_ACTIONS 1 -> 2` (kept `MAX_PROPOSALS=240`, `MMFF_MAX_ITERS=600`, `learning_rate=1e-4`).
- Stability: no OOM/crash loops; `loss/kl` generally `0.010–0.018`; `loss/clipfrac` generally `0.129–0.145`.
- Notable peak snapshot: `env/perf 0.340`, `env/score 82.400`, `proposed 231.733`, `accepted 82.400`, `episode_return 0.282`.
- End-of-window snapshot: `Uptime ~30m18s`, `Steps ~18.8M`, `env/perf 0.340`, `env/score 82.400`, `episode_length 2139.333`, `env/mmff_ms 2183.919`, `env/init_embed_ms 22.921`.
- Notes: throughput and stability recovered versus v33/v34, but perf remains below sustained 1.0 and still oscillatory across episodes.

## 6a4eceed — conformer v37 (intermediate checkpoint)
- Run window: partial live run (stopped at ~12 minutes to avoid low-value full window)
- Changes: `MMFF_MAX_ITERS 600 -> 700`, `learning_rate 1e-4 -> 9e-5`.
- Stability: remained stable with no OOM/crash loops; `loss/kl` near `0.011–0.013`, `loss/clipfrac` near `0.133–0.149`.
- Checkpoint snapshot: `Steps ~13.7M`, `env/perf 0.101`, `env/score 39.814`, `proposed 48.791`, `accepted 39.814`, `episode_return -0.003`, `episode_length 2880`, `env/mmff_ms 1353.069`, `env/init_embed_ms 23.733`.
- Notes: no clear improvement over v35 trajectory; reward quality still plateauing well below sustained target.

## 25478040 — conformer v39
- Run window: near-full 30-minute live window (captured through ~29m40s)
- Changes: `TFD_THRESHOLD 0.10 -> 0.12`, `MAX_PROPOSALS 240 -> 220`.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.011–0.019`; `loss/clipfrac` mostly `0.131–0.149`.
- Peak snapshot (not sustained): `env/perf 2.760`, `env/score 77.500`, `proposed 220.000`, `accepted 77.500`, `episode_return 2.681`.
- Late-window snapshot: `Uptime ~29m37s`, `Steps ~20.3M`, `env/perf 0.189`, `env/score 79.118`, `proposed 189.059`, `accepted 79.118`, `episode_return 0.118`, `episode_length 2528.412`, `env/mmff_ms 1976.801`, `env/init_embed_ms 21.352`.
- Notes: first run to exceed `perf >= 1.0`, but only as a transient spike; not sustained.

## f248edce — conformer v41
- Run window: full 30-minute live window
- Changes: `MAX_PROPOSALS 220 -> 240`, `learning_rate 9e-5 -> 8e-5`, kept `TFD_THRESHOLD=0.12`.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.011–0.018`; `loss/clipfrac` mostly `0.132–0.149`.
- Peak snapshot (not sustained): `env/perf 0.430`, `env/score 80.417`, `proposed 183.833`, `accepted 80.417`, `episode_return 0.349`.
- End-of-window snapshot: `Uptime ~30m38s`, `Steps ~23.5M`, `env/perf 0.430`, `env/score 80.417`, `episode_length 2786.667`, `env/mmff_ms 1904.027`, `env/init_embed_ms 18.243`.
- Notes: steadier than v39 tails, but no sustained `perf >= 1.0`; this setting reduced extreme spikes and also reduced peak perf.

## ddc93ab5 — conformer v43
- Run window: full 30-minute live window (captured through ~31m uptime)
- Changes: `learning_rate 8e-5 -> 9e-5` (with `TFD_THRESHOLD=0.12`, `MAX_PROPOSALS=240`).
- Stability: no OOM/crash loops; `loss/kl` mostly `0.011–0.020`; `loss/clipfrac` mostly `0.127–0.149`.
- Notable peak snapshot (still not sustained): `env/perf 0.424`, `env/score 84.600`, `proposed 210.200`, `accepted 84.600`, `episode_return 0.341`.
- Late-window snapshot: `Uptime ~31m25s`, `Steps ~21.6M`, `env/perf 0.221`, `env/score 58.778`, `proposed 223.444`, `accepted 58.778`, `episode_return 0.149`, `episode_length 1846.444`, `env/mmff_ms 1821.874`, `env/init_embed_ms 23.300`.
- Notes: slight recovery vs v41 in peaks, but still well below sustained target and remains spike/collapse-prone.

## 4ae8a671 — conformer v45
- Run window: full 30-minute live window
- Changes: `MAX_PROPOSALS 240 -> 220`, `learning_rate 9e-5 -> 8e-5` (with `TFD_THRESHOLD=0.12`).
- Stability: no OOM/crash loops; `loss/kl` mostly `0.012–0.020`; `loss/clipfrac` mostly `0.128–0.147`.
- Notable transient highs: `env/perf` reached about `0.224` (no sustained high plateau).
- Late-window snapshot: `Uptime ~30m13s`, `Steps ~22.1M`, `env/perf 0.035`, `env/score 36.667`, `proposed 220.000`, `accepted 36.667`, `episode_return -0.028`, `episode_length 1100`, `env/mmff_ms 1418.051`, `env/init_embed_ms 27.092`.
- Notes: stability remained good, but reward still collapses after transient improvements; no sustained `perf >= 1.0`.

## d64a1686 — conformer v46
- Run window: full 30-minute live window
- Changes: tightened trainer KL target (`target_kl 0.005 -> 0.004`) with same env-side setup as v45.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.012–0.017`; `loss/clipfrac` mostly `0.131–0.147`.
- Notable transient high: `env/perf` reached about `0.329` (still brief).
- Late-window snapshot: `Uptime ~27m14s`, `Steps ~21.5M`, `env/perf 0.165`, `env/score 76.000`, `proposed 185.923`, `accepted 76.000`, `episode_return 0.094`, `episode_length 2482.231`, `env/mmff_ms 1859.500`, `env/init_embed_ms 22.466`.
- Notes: tighter KL reduced some drift but did not produce sustained `perf >= 1.0`; behavior remains spike/collapse.

## 8de23f43 — conformer v48
- Run window: full 30-minute live window (captured through ~31m uptime)
- Changes: fixed batch divisibility for long-horizon setup (`horizon=96`, `minibatch_size 8192 -> 9216`) with low entropy.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.012–0.017`; `loss/clipfrac` mostly `0.133–0.149`.
- Notable transient high: `env/perf` reached about `0.329` (not sustained).
- Late-window snapshot: `Uptime ~31m23s`, `Steps ~25.5M`, `env/perf 0.133`, `env/score 59.667`, `proposed 158.917`, `accepted 59.667`, `episode_return 0.052`, `episode_length 2376.000`, `env/mmff_ms 1432.039`, `env/init_embed_ms 21.561`.
- Notes: higher throughput from longer horizon, but no sustained `perf >= 1.0`; still transient spike/collapse behavior.

## 2b9d641b — conformer v49
- Run window: full 30-minute live window (`horizon` reverted to 64 baseline)
- Changes: reverted `horizon 96 -> 64` and `minibatch_size 9216 -> 8192`.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.011–0.017`; `loss/clipfrac` mostly `0.132–0.147`.
- Transient highs: `env/perf` reached about `0.154` (brief), with no sustained high plateau.
- Late-window snapshot: `Uptime ~27m01s`, `Steps ~21.4M`, `env/perf 0.154`, `env/score 66.286`, `proposed 185.857`, `accepted 66.286`, `episode_return 0.072`, `episode_length 2442.000`, `env/mmff_ms 1867.703`, `env/init_embed_ms 21.656`.
- Notes: reverting horizon removed extra throughput but did not improve sustained performance; still below sustained `perf >= 1.0`.

## 25c2b3d7 — conformer v50
- Run window: full 30-minute live window
- Changes: reduced intermediate minimization pressure (`MMFF_INTERMEDIATE_ITERS 8 -> 4`) on top of v49 settings.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.012–0.019`; `loss/clipfrac` mostly `0.126–0.136`.
- Peak snapshot (not sustained): `Uptime ~30m33s`, `Steps ~21.5M`, `env/perf 0.298`, `env/score 76.000`, `proposed 191.300`, `accepted 76.000`, `episode_return 0.224`, `episode_length 2489.800`, `env/mmff_ms 1977.977`, `env/init_embed_ms 29.042`.
- End-of-window snapshot: `Uptime ~30m17s`, `Steps ~21.5M`, `env/perf 0.084`, `env/score 72.250`, `proposed 178.750`, `accepted 72.250`, `episode_return 0.007`, `episode_length 2510.000`, `env/mmff_ms 1763.847`, `env/init_embed_ms 25.613`.
- Notes: reduced per-step MMFF cost and improved transient peaks vs v49, but still no sustained `perf >= 1.0`; spike/collapse persists.

## 7577d1a0 — conformer v51
- Run window: full 30-minute live window
- Changes: added dense per-proposal MMFF-improvement shaping and softened duplicate penalty by TFD proximity.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.015–0.020`; `loss/clipfrac` mostly `0.13–0.15`.
- Representative mid-window snapshot: `env/perf 0.133`, `env/score 58.683`, `proposed 101.937`, `accepted 58.683`, `episode_return 1.062`, `episode_length 2639.906`, `env/mmff_ms 2215.169`, `env/init_embed_ms 26.551`.
- Late-window snapshot: `env/perf 0.128`, `env/score 63.267`, `proposed 210.333`, `accepted 63.267`, `episode_return 2.028`, `episode_length 1917.667`, `env/mmff_ms 1566.117`, `env/init_embed_ms 20.120`.
- Notes: shaping boosted `episode_return` substantially, but `perf` remained low and unstable; reward signal became partially misaligned with target metric.

## 6de55e81 — conformer v52
- Run window: full 30-minute live window
- Changes: downweighted MMFF-improvement shaping (`0.002 -> 0.0002`), only reward positive improvement, and removed improvement reward from duplicate/max-proposal paths.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.019`; `loss/clipfrac` mostly `0.129–0.142`.
- Mid/late representative snapshots: `env/perf` in the `0.118–0.171` range, `env/score` in the `~48–86` range, `proposed` often near cap (`~200+`), `episode_return` around `0.076–0.156`, `env/mmff_ms` around `~1826–2554`, `env/init_embed_ms` around `~24.6–51.8`.
- End-window snapshot (~29m48s): `Steps ~18.9M`, `env/perf 0.171`, `env/score 79.529`, `proposed 208.412`, `accepted 79.529`, `episode_return 0.153`, `episode_length 2593.647`, `env/mmff_ms 1826.196`, `env/init_embed_ms 24.569`.
- Notes: realigned reward behavior versus v51 (no reward blow-up), but still no sustained `perf >= 1.0`; collapse/plateau persists.

## 2a212935 — conformer v53
- Run window: full 30-minute live window
- Changes: shortened episode horizon (`MAX_STEPS 12*MAX_PROPOSALS -> 8*MAX_PROPOSALS`) to cut late-episode collapse pressure.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.019`; `loss/clipfrac` mostly `0.13–0.144`.
- Notable transient high: `env/perf` reached about `0.615` with `episode_length ~1721` and stable optimizer metrics.
- Late-window snapshot (~30m20s): `Steps ~18.5M`, `env/perf 0.094`, `env/score 40.600`, `proposed 191.800`, `accepted 40.600`, `episode_return 0.051`, `episode_length 1322.000`, `env/mmff_ms 1347.819`, `env/init_embed_ms 26.885`.
- Notes: shorter horizon produced much stronger transient upside than v52 and lower MMFF time, but still failed to sustain high perf through the window.

## b7491ee6 — conformer v54
- Run window: full 30-minute live window
- Changes: tightened novelty gate (`TFD_THRESHOLD 0.12 -> 0.14`) while keeping shortened horizon.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.014–0.019`; `loss/clipfrac` mostly `0.13–0.139`.
- Notable transient high: `env/perf` reached about `0.387` (below v53's transient).
- Late-window snapshot (~29m23s): `Steps ~18.9M`, `env/perf 0.173`, `env/score 51.300`, `proposed 170.000`, `accepted 51.300`, `episode_return 0.145`, `episode_length 1742.400`, `env/mmff_ms 1372.030`, `env/init_embed_ms 21.053`.
- Notes: tighter threshold reduced proposal acceptance and did not improve stability or peak perf versus v53; likely over-constraining novelty acceptance.

## 0da39b0a — conformer v56
- Run window: full 30-minute live window
- Changes: lowered trainer learning rate (`8e-5 -> 7e-5`) while keeping `TFD_THRESHOLD=0.12` and shortened horizon regime.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.014–0.019`; `loss/clipfrac` mostly `0.133–0.142`.
- Representative progression: early/mid perf remained low (`~0.03 -> ~0.10`) and occasional proposal-cap collapse still occurred.
- Late-window snapshot (~29m23s): `Steps ~19.8M`, `env/perf 0.104`, `env/score 62.333`, `proposed 196.000`, `accepted 62.333`, `episode_return 0.096`, `episode_length 1696.333`, `env/mmff_ms 1791.666`, `env/init_embed_ms 30.446`.
- Notes: lower LR improved smoothness but did not recover the stronger transient region seen in v53; under-exploitation likely increased.

## a902e182 — conformer v57
- Run window: full 30-minute live window
- Changes: restored `learning_rate` to `8e-5` and lowered proposal budget (`MAX_PROPOSALS 220 -> 200`) on shortened-horizon setup.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.019`; `loss/clipfrac` mostly `0.13–0.141`.
- Notable transient high: `env/perf` reached about `0.474` with `proposed=200` and `episode_length ~1503`.
- Late-window snapshot (~30m17s): `Steps ~18.8M`, `env/perf 0.129`, `env/score 51.562`, `proposed 148.938`, `accepted 51.562`, `episode_return 0.118`, `episode_length 1574.000`, `env/mmff_ms 1214.616`, `env/init_embed_ms 18.198`.
- Notes: clear improvement over v56 and better transient behavior, with lower MMFF burden; still below sustained `perf >= 1.0`.

## 26ef71e0 — conformer v58
- Run window: full 30-minute live window
- Changes: relaxed novelty threshold (`TFD_THRESHOLD 0.12 -> 0.11`) on the v57 regime.
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.019`; `loss/clipfrac` mostly `0.13–0.142`.
- Representative progression: perf rose gradually (`~0.03 -> ~0.11`) but without strong transient spikes.
- Late-window snapshot (~30m18s): `Steps ~18.6M`, `env/perf 0.071`, `env/score 53.545`, `proposed 163.091`, `accepted 53.545`, `episode_return 0.066`, `episode_length 1429.818`, `env/mmff_ms 1381.579`, `env/init_embed_ms 21.237`.
- Notes: looser novelty gate underperformed v57 and appears to increase low-quality acceptance pressure; no sustained uplift.

## f9f237ae — conformer v59
- Run window: full 30-minute live window
- Changes: restored `TFD_THRESHOLD` to `0.12` and tightened PPO target KL (`0.004 -> 0.0035`).
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.019`; `loss/clipfrac` mostly `0.132–0.140`.
- Notable transient high: `env/perf` reached about `0.507` (`proposed=200`, `episode_length ~1212`).
- Late-window snapshot (~29m30s): `Steps ~18.6M`, `env/perf 0.068`, `env/score 48.000`, `proposed 162.889`, `accepted 48.000`, `episode_return 0.052`, `episode_length 1402.000`, `env/mmff_ms 1266.174`, `env/init_embed_ms 28.863`.
- Notes: tighter KL improved peak transient versus v57 but worsened late-window retention; likely over-constraining adaptation after good phases.

## d3696e49 — conformer v60
- Run window: full 30-minute live window
- Changes: restored `target_kl` to `0.004` and increased entropy coefficient (`0.0001 -> 0.00015`).
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.018`; `loss/clipfrac` mostly `0.131–0.142`.
- Representative progression: perf rose slowly (`~0.03 -> ~0.10`) with no strong transient peaks.
- Late-window snapshot (~30m27s): `Steps ~18.4M`, `env/perf 0.096`, `env/score 38.000`, `proposed 200.000`, `accepted 38.000`, `episode_return 0.054`, `episode_length 1018.000`, `env/mmff_ms 1192.849`, `env/init_embed_ms 21.821`.
- Notes: higher entropy reduced exploitation and did not improve stability toward sustained high perf; weaker than v57/v59 on peak quality.

## 88982982 — conformer v61
- Run window: full 30-minute live window
- Changes: restored entropy coefficient back to `0.0001` (kept `MAX_PROPOSALS=200`, `TFD_THRESHOLD=0.12`, `target_kl=0.004`).
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.018`; `loss/clipfrac` mostly `0.130–0.141`.
- Notable transient high: `env/perf` reached about `0.474` (`proposed=200`, `accepted=55.667`, `episode_length ~1503`).
- Late-window snapshot (~30m22s): `Steps ~18.7M`, `env/perf 0.083`, `env/score 47.267`, `proposed 139.200`, `accepted 47.267`, `episode_return 0.069`, `episode_length 1502.867`, `env/mmff_ms 1010.210`, `env/init_embed_ms 18.373`.
- Notes: transient quality recovered versus v60, but sustain remains weak; we need to reduce terminal-minimization dominance in reward dynamics.

## 1b80be11 — conformer v62
- Run window: full 30-minute live window
- Changes: reduced terminal minimization effort (`MMFF_MAX_ITERS 700 -> 500`).
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.020`; `loss/clipfrac` mostly `0.132–0.140`.
- Notable transient high: `env/perf` reached about `0.474` again (similar to v61).
- Late-window snapshot (~30m21s): `Steps ~18.7M`, `env/perf 0.082`, `env/score 47.333`, `proposed 129.333`, `accepted 47.333`, `episode_return 0.070`, `episode_length 1530.444`, `env/mmff_ms 993.548`, `env/init_embed_ms 15.470`.
- Notes: MMFF runtime dropped modestly, but sustained performance did not improve; primary issue remains retention after transient peaks.

## aa0b5c99 — conformer v63
- Run window: full 30-minute live window
- Changes: shortened PPO rollout horizon (`64 -> 48`) and matched minibatch (`8192 -> 6144`).
- Stability: no OOM/crash loops; `loss/kl` mostly `0.013–0.022`; `loss/clipfrac` mostly `0.132–0.143`.
- Notable transient high: `env/perf` reached about `0.231` (well below v61/v62 peaks).
- Late-window snapshot (~24m36s representative late state): `env/perf 0.084`, `env/score 51.250`, `proposed 148.062`, `accepted 51.250`, `episode_return 0.072`, `episode_length 1568.375`, `env/mmff_ms 1167.376`, `env/init_embed_ms 19.508`.
- Notes: shorter horizon hurt throughput and did not improve retention; we should revert to `horizon=64` baseline cadence.
