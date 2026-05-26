#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
REPO_ROOT="$(cd -- "$ROOT/.." && pwd)"
cd "$ROOT"

RDKIT_PREFIX="${RDKIT_PREFIX:-$REPO_ROOT/.micromamba/envs/rdkit-cpp}"
RDKIT_LIB="$RDKIT_PREFIX/lib"
NVMOLKIT_ROOT="${NVMOLKIT_ROOT:-$REPO_ROOT/nvMolKit}"
CMAKE="${CMAKE:-$RDKIT_PREFIX/bin/cmake}"
CUDA_COMPILER="${CUDA_COMPILER:-/usr/local/cuda/bin/nvcc}"
NVMOLKIT_BUILD="$ROOT/build/nvmolkit"

if [ ! -f "$ROOT/config/conformer_gen.ini" ]; then
  echo "Missing config: $ROOT/config/conformer_gen.ini"
  exit 1
fi

ENV_NAME="${PUFFER_ENV_NAME:-conformer_gen}"
UV_REQS=(--with pybind11 --with numpy)

# 1) build puffer core backend for this env
unset DEBUG
uv run "${UV_REQS[@]}" ./build.sh conformer_gen

# 2) build RDKit/nvMolKit shim exporting chem_mol_* symbols
mkdir -p build
"$CMAKE" -S "$NVMOLKIT_ROOT" -B "$NVMOLKIT_BUILD" \
  -DCMAKE_CUDA_COMPILER="$CUDA_COMPILER" \
  -DCMAKE_PREFIX_PATH="$RDKIT_PREFIX" \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=OFF \
  -DNVMOLKIT_BUILD_PYTHON_BINDINGS=OFF \
  -DNVMOLKIT_BUILD_TESTS=OFF \
  -DNVMOLKIT_BUILD_BENCHMARKS=OFF \
  -DNVMOLKIT_CUDA_TARGET_MODE=native \
  -DCONFORMER_GEN_WRAPPER_SOURCE="$ROOT/ocean/conformer_gen/rdkit/cffiwrapper.cpp" \
  -DCONFORMER_GEN_WRAPPER_INCLUDE_DIR="$ROOT/ocean/conformer_gen/rdkit" \
  -DCONFORMER_GEN_WRAPPER_OUTPUT_DIR="$ROOT/build"
"$CMAKE" --build "$NVMOLKIT_BUILD" --target conformer_rdkit -j "${BUILD_JOBS:-$(nproc)}"

# 3) preload shim + RDKit libs for import/train runtime
export LD_LIBRARY_PATH="$RDKIT_LIB:${LD_LIBRARY_PATH:-}"
export LD_PRELOAD="$ROOT/build/libconformer_rdkit.so${LD_PRELOAD:+:$LD_PRELOAD}"

uv run "${UV_REQS[@]}" python - <<'PY'
import pufferlib._C as C
print("Loaded _C for env:", getattr(C, "env_name", "<unknown>"))
PY

# 4) start train
exec uv run "${UV_REQS[@]}" puffer train "$ENV_NAME" "$@"
