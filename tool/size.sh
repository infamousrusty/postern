#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Size report: section sizes of every own component and the size of each
# boot image, as a Markdown table on standard output. Run after a build.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="${WORK_DIR:-$root/work}/build"
size=/usr/local/genode/tool/25.05/bin/genode-x86-size

echo "## Size report"
echo
echo "| Component | text | data | bss | total (bytes) |"
echo "| --- | ---: | ---: | ---: | ---: |"
while IFS= read -r mk; do
	dir="$(dirname "${mk#"$root"/repos/endpoint/src/}")"
	name="$(sed -nE 's/^TARGET[[:space:]]*=[[:space:]]*//p' "$mk")"
	binary="$build/$dir/$name"
	if [ ! -f "$binary" ]; then
		echo "Error: $binary not built" >&2
		exit 1
	fi
	"$size" "$binary" | awk -v name="$name" 'NR == 2 { printf "| %s | %s | %s | %s | %s |\n", name, $1, $2, $3, $4 }'
done < <(find "$root/repos/endpoint/src" -name target.mk | LC_ALL=C sort)

echo
echo "| Boot image | bytes |"
echo "| --- | ---: |"
for image in "$build"/var/run/*.iso; do
	[ -f "$image" ] || continue
	echo "| $(basename "$image") | $(stat -c %s "$image") |"
done
