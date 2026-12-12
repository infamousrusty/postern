#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Run Genode's built-in Clang static analyser (Genode Foundations, section
# 5.6) over own components. Needs clang's scan-build on PATH.
# Exit status is non-zero if the analyser reports any bug.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
. "$root/pins.env"
work="${WORK_DIR:-$root/work}"

# every own target, found by its target.mk, so that a new component cannot
# be left out of the analysis by oversight
targets_list="$("$root/tool/own-targets.sh")"
mapfile -t targets <<<"$targets_list"

# force recompilation so that every own source file is analysed
for target in "${targets[@]}"; do rm -rf "$work/build/$target"; done

log="$work/analyze.log"
STATIC_ANALYZE=1 make -C "$work/build" KERNEL="$KERNEL" BOARD="$BOARD" \
	"${targets[@]}" 2>&1 | tee "$log"

if grep -q "scan-build: No bugs found" "$log" && ! grep -Eq "scan-build: [0-9]+ bugs? found" "$log"; then
	echo "Static analysis: no bugs found"
else
	echo "Static analysis: findings reported, see $log" >&2
	exit 1
fi
