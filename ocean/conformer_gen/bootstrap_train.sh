#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
REPO_ROOT="$(cd -- "$ROOT/.." && pwd)"
cd "$ROOT"

RDKIT_PREFIX="${RDKIT_PREFIX:-$REPO_ROOT/.micromamba/envs/rdkit-cpp}"
RDKIT_LIB="$RDKIT_PREFIX/lib"

if [ ! -f "$ROOT/config/conformer_gen.ini" ]; then
  echo "Missing config: $ROOT/config/conformer_gen.ini"
  exit 1
fi

ENV_NAME="${PUFFER_ENV_NAME:-conformer_gen}"
UV_REQS=(--with pybind11 --with numpy)

# 1) build puffer core backend for this env
unset DEBUG
uv run "${UV_REQS[@]}" ./build.sh conformer_gen

# 2) build RDKit shim exporting chem_mol_* symbols
mkdir -p build
${CXX:-g++} -std=c++20 -shared -fPIC -O2 \
  -I"$RDKIT_PREFIX/include" -I"$RDKIT_PREFIX/include/rdkit" \
  -I"$ROOT/ocean/conformer_gen" -I"$ROOT/ocean/conformer_gen/rdkit" \
  "$ROOT/ocean/conformer_gen/rdkit/cffiwrapper.cpp" \
  -L"$RDKIT_LIB" -Wl,-rpath,"$RDKIT_LIB" \
  -lRDKitFingerprints -lRDKitDataStructs -lRDKitFileParsers -lRDKitSmilesParse \
  -lRDKitGraphMol -lRDKitDistGeomHelpers -lRDKitDistGeometry -lRDKitMolTransforms \
  -lRDKitForceFieldHelpers -lRDKitForceField -lRDKitRDGeometryLib -lRDKitRDGeneral \
  -o "$ROOT/build/libconformer_rdkit.so"

# 3) preload shim + RDKit libs for import/train runtime
export LD_LIBRARY_PATH="$RDKIT_LIB:${LD_LIBRARY_PATH:-}"
export LD_PRELOAD="$ROOT/build/libconformer_rdkit.so${LD_PRELOAD:+:$LD_PRELOAD}"

uv run "${UV_REQS[@]}" python - <<'PY'
import pufferlib._C as C
print("Loaded _C for env:", getattr(C, "env_name", "<unknown>"))
PY

# 4) start train
exec uv run "${UV_REQS[@]}" puffer train "$ENV_NAME" "$@"
