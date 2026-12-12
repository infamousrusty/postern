#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Run clang-tidy over own components with the exact compiler flags of the
# Genode build. The flags are taken from a verbose rebuild of the own
# targets, so the checks see the same include paths and defines as the
# compiler. Needs a completed 'make setup' and clang-tidy (Ubuntu 24.04
# package, version 18). Exit status is non-zero on any finding.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
# shellcheck source=pins.env
. "$root/pins.env"
work="${WORK_DIR:-$root/work}"
out="$work/tidy"
mkdir -p "$out"

# every own target, found by its target.mk
targets_list="$("$root/tool/own-targets.sh")"
mapfile -t targets <<<"$targets_list"

# force recompilation so that the build prints every compile command
for target in "${targets[@]}"; do rm -rf "$work/build/$target"; done
make -C "$work/build" VERBOSE= KERNEL="$KERNEL" BOARD="$BOARD" \
	"${targets[@]}" >"$out/build.log" 2>&1 || {
		tail -n 40 "$out/build.log" >&2
		exit 1
	}

# Compile commands of own sources have the form
# "<compiler> <flags> -c <source> -o <object>". Each is split into words by
# xargs, which honours the quoting of the build output without evaluating it.
status=0
units=0
while IFS= read -r line; do
	mapfile -t words < <(xargs printf '%s\n' <<<"$line")
	args=()
	source=""
	skip=0
	for ((i = 1; i < ${#words[@]}; i++)); do
		word="${words[i]}"
		if [ "$skip" -gt 0 ]; then
			skip=$((skip - 1))
			continue
		fi
		case "$word" in
		-MT | -MF | -o) skip=1 ;; # dependency and output files: not for clang-tidy
		-MMD | -MP) ;;
		-c)
			source="${words[i + 1]}"
			skip=1
			;;
		*) args+=("$word") ;;
		esac
	done
	case "$source" in
	"$root"/repos/endpoint/*) ;;
	*) continue ;;
	esac
	units=$((units + 1))
	echo "clang-tidy: ${source#"$root"/}"
	clang-tidy --quiet --header-filter="^$root/repos/endpoint/" "$source" \
		-- "${args[@]}" || status=1
done < <(grep -F -- " -c $root/repos/endpoint/" "$out/build.log")

if [ "$units" -eq 0 ]; then
	echo "Error: no compile commands for own sources found in $out/build.log" >&2
	exit 1
fi
if [ "$status" -ne 0 ]; then
	echo "clang-tidy: findings reported" >&2
	exit 1
fi
echo "clang-tidy: no findings in $units translation units"
