#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Print every own build target, one per line, found by its target.mk. Used
# by the analysers so that a new component cannot be left out by oversight.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root/repos/endpoint/src"
targets="$(find . -name target.mk -printf '%h\n' | sed 's|^\./||' | LC_ALL=C sort)"
if [ -z "$targets" ]; then
	echo "Error: no own targets found" >&2
	exit 1
fi
echo "$targets"
