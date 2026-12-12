#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Fuzz the Genode-independent logic with libFuzzer under the address and
# undefined-behaviour sanitisers.
#
#   tool/fuzz.sh            replay the committed corpus only (regression)
#   tool/fuzz.sh <seconds>  replay the corpus, then fuzz for that long
#
# The committed corpus in repos/endpoint/test/fuzz/corpus is never modified.
# New inputs go to work/fuzz/corpus, crashing inputs to work/fuzz/crashes.
# To keep a crash as a regression test, fix the defect and copy the input
# into the committed corpus under a descriptive name.
# Needs clang++ with the compiler runtime (Ubuntu: clang, libclang-rt-18-dev).
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
out="${WORK_DIR:-$root/work}/fuzz"
seeds="$root/repos/endpoint/test/fuzz/corpus"
seconds="${1:-0}"
case "$seconds" in
'' | *[!0-9]*)
	echo "Usage: $0 [seconds]" >&2
	exit 2
	;;
esac
mkdir -p "$out/corpus" "$out/crashes"

clang++ -std=c++20 -O1 -g -Wall -Wextra -Wconversion -Werror \
	-fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all \
	-I"$root/repos/endpoint/include" \
	"$root/repos/endpoint/test/fuzz/logfwd_fuzz.cc" -o "$out/logfwd_fuzz"

# every committed input must pass
"$out/logfwd_fuzz" -runs=0 -artifact_prefix="$out/crashes/" "$seeds"
echo "Fuzz corpus replay passed: $(find "$seeds" -type f | wc -l) inputs"

if [ "$seconds" -gt 0 ]; then
	"$out/logfwd_fuzz" -max_total_time="$seconds" -max_len=1024 \
		-artifact_prefix="$out/crashes/" -print_final_stats=1 \
		"$out/corpus" "$seeds"
	echo "Fuzzing passed: $seconds seconds without a finding"
fi
