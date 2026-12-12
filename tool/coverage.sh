#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Coverage of the Genode-independent logic by the host-side unit tests,
# measured with Clang's source-based coverage. Prints a Markdown report and
# fails if line or branch coverage of repos/endpoint/include falls below the
# floors in tool/ci/coverage.floor. The floors sit just under the measured
# values: they catch untested new code, they are not a quality target.
# Needs clang++, llvm-profdata and llvm-cov (Ubuntu: clang, llvm).
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
out="${WORK_DIR:-$root/work}/coverage"
headers="$root/repos/endpoint/include"
mkdir -p "$out"

# floors: "<line percent> <branch percent>" on the first non-comment line
read -r line_floor branch_floor < <(grep -v '^#' "$root/tool/ci/coverage.floor")

clang++ -std=c++20 -O0 -g -Wall -Wextra -Wconversion -Werror \
	-fprofile-instr-generate -fcoverage-mapping \
	-I"$headers" "$root/repos/endpoint/test/logfwd_test.cc" -o "$out/logfwd_test"
LLVM_PROFILE_FILE="$out/test.profraw" "$out/logfwd_test" >/dev/null
llvm-profdata merge -sparse "$out/test.profraw" -o "$out/test.profdata"

llvm-cov export "$out/logfwd_test" -instr-profile="$out/test.profdata" \
	-summary-only "$headers" >"$out/summary.json"
llvm-cov show "$out/logfwd_test" -instr-profile="$out/test.profdata" \
	-show-branches=count "$headers" >"$out/annotated.txt"

echo "## Coverage of host-testable logic"
echo
echo "| File | Lines | Branches | Functions |"
echo "| --- | ---: | ---: | ---: |"
jq -r --arg root "$root/" '
	def pct: (. * 10 | round) / 10 | tostring + " %";
	(.data[0].files[] | "| `\(.filename | ltrimstr($root))` | \(.summary.lines.percent | pct) | \(.summary.branches.percent | pct) | \(.summary.functions.percent | pct) |"),
	(.data[0].totals | "| **Total** | \(.lines.percent | pct) | \(.branches.percent | pct) | \(.functions.percent | pct) |")
' "$out/summary.json"
echo
echo "Floors: lines $line_floor %, branches $branch_floor %. Annotated source: work/coverage/annotated.txt"

jq -e --argjson line "$line_floor" --argjson branch "$branch_floor" \
	'.data[0].totals | .lines.percent >= $line and .branches.percent >= $branch' \
	"$out/summary.json" >/dev/null || {
		echo "Error: coverage below the floor (tool/ci/coverage.floor)" >&2
		exit 1
	}
