#!/bin/bash
set -euo pipefail

project_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
build_dir="$project_dir/build"

cmake -S "$project_dir" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_OSX_ARCHITECTURES=arm64 "$@"
cmake --build "$build_dir" --config Debug --target ObsCaptureStarter --parallel 6
open "$build_dir/ObsCaptureStarter.app"
