#ifndef CFFIWRAPPER_H
#define CFFIWRAPPER_H

#ifndef __cplusplus
#include <stdbool.h>
#endif

/*
 * Modeling approximations / shortcuts in this wrapper:
 * - Torsion actions use a rigid-rotor-style approximation: choose torsion
 *   buckets first, then let MMFF relaxation handle local geometry changes.
 * - Ring rotatable bonds are not part of the action space. Ring torsions are
 *   coupled, so changing one angle can force changes across other ring torsions.
 * - Torsion actions are discretized into six 60-degree buckets.
 * - TFD is matched to RDKit/TorsionNet's unweighted default behavior
 *   (useWeights=False, maxDev="equal" for non-ring torsions).
 * - Energies are MMFF94s force-field energies, not quantum energies.
*/

// need this guard for proper linking, c++ name mangles the signature of functions, c does not expect that.
#ifdef __cplusplus
extern "C" {
#endif

typedef struct ChemMol ChemMol;

bool enable_logging(void);

bool chem_mol_from_smiles(const char* smiles, ChemMol** out_mol);
bool chem_mol_from_molfile(const char* path, ChemMol** out_mol);
bool chem_mol_free(ChemMol* mol);

bool chem_mol_num_heavy_atoms(const ChemMol* mol, int* out_num_heavy_atoms);
bool chem_mol_num_nonring_rotatable_torsions(const ChemMol* mol, int* out_num_torsions);
bool chem_mol_get_atomic_numbers(const ChemMol* mol, int* out_atomic_numbers, int max_atoms, int* out_written);

// Returns false only when RDKit cannot embed the molecule for this seed; callers may retry with another seed.
bool chem_mol_init_conformer(ChemMol* mol, unsigned int seed, int* out_conf_id);
bool chem_mol_copy_conformer(ChemMol* mol, int* out_conf_id);
bool chem_mol_set_torsion_bucket(ChemMol* mol, int torsion_idx, int bucket);
bool chem_mol_get_torsion_bucket(const ChemMol* mol, int torsion_idx, int* out_bucket);
bool chem_mol_minimize_mmff_conf(ChemMol* mol, int conf_id, int max_iters);
bool chem_mol_minimize_mmff_all_conformers(
        ChemMol* mol,
        int max_iters,
        int num_threads,
        const int* conf_ids,
        int num_conf_ids,
        double* out_energies);
bool chem_mol_energy_mmff(ChemMol* mol, int conf_id, double* out_energy);

bool chem_mol_get_torsion_atoms(const ChemMol* mol, int torsion_idx, int* out_atoms4);
bool chem_mol_tfd_between_conformers(const ChemMol* mol, int conf_id_a, int conf_id_b, double* out_tfd);

bool chem_mol_get_coords(const ChemMol* mol, float* out_xyz, int max_atoms, int* out_written);

#ifdef __cplusplus
}
#endif

#endif
