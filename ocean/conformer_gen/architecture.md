# Conformer Gen Architecture

## Modeling Assumptions

1. Torsion actions use heavy atoms only; hydrogens remain inside RDKit for MMFF energy and minimization.
2. The action space rotates non-ring single bonds only. Double, triple, and ring bonds are not action-space torsions.
3. Torsion edits use a rigid-rotor approximation before MMFF relaxation.

## Observations

Observations are fixed-size padded arrays for one molecule at a time.

Global features:
- normalized heavy atom count
- normalized non-ring rotatable torsion count
- normalized proposal count
- normalized accepted conformer count
- total log Gibbs score, using `LOG_GIBBS_FLOOR` before any accepted conformer

Per heavy atom:
- valid atom slot mask
- RDKit atomic number
- x coordinate
- y coordinate
- z coordinate

Coordinates are centered by subtracting the heavy-atom mean position and then divided by `COORD_SCALE`. They are not rotation-normalized.

Per torsion:
- valid torsion slot mask
- four heavy-atom feature blocks for the torsion atoms
- sin/cos of the current torsion bucket

Each torsion atom feature block contains:
- RDKit atomic number
- centered/scaled x coordinate
- centered/scaled y coordinate
- centered/scaled z coordinate

## Actions

The action space contains:
- six bucket actions for every padded non-ring torsion slot
- one proposal action

Valid torsion edits update the current RDKit conformer and return zero reward. Torsion edits into padded slots receive `OUT_OF_BOUNDS_EDIT_PENALTY`.

## Rewards

Duplicate proposals receive the proposal bonus plus `DUPLICATE_PROPOSE_PENALTY`, which is currently zero net reward.

Accepted proposals receive:

```c
PROPOSE_REWARD_BONUS + gibbs_mass
```

where `gibbs_mass` is the unlogged normalized Gibbs contribution from the proposal's MMFF energy.

At episode end, accepted conformers are fully minimized and the final normalized Gibbs score is logged as `perf`. The same unlogged final score is also added to the terminal reward so the policy gets a direct episode-level signal.
