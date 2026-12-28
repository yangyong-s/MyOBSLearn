#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
log=$(mktemp -t ObsLearningLab)
echo "运行日志 $log"
if [[ $# == 0 ]]; then
  ./build/ObsLearningLab.app/Contents/MacOS/ObsLearningLab --demo 2>&1 | tee "$log"
else
  log=$1
fi
if grep -E 'ERROR|\[error\]' "$log"; then
  exit 1
fi
grep -q 'TEST completed 24 PGM true' "$log"
grep -q '18 media_ended' "$log"
grep -q '22 Failed' "$log"
test "$(grep -c '19 回放开始' "$log")" -eq 2
test "$(grep '^CLICK ' "$log" | sort -u | wc -l)" -eq 70
folder=$(sed -n 's/^DEMO_DIR //p' "$log")
test -n "$folder"
echo "已覆盖 23 节的 70 个实验按钮。演示素材保存在 $folder"
swiftc tests/verify.swift -o build/verify
build/verify "$folder"
