#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Build and run one milestone scenario in QEMU: tool/run.sh m1
# Exit status 0 means the scenario's run script reported a pass.
#
# Prints a payload hash for the reproducibility check: the SHA-256 over the
# hashes of every file that goes into the boot image (kernel, components,
# configuration, boot loader). Two clean builds at the same directory path
# give the same payload hash. The .iso wrapper itself is not compared,
# because its file-system timestamps differ between builds, and the build
# path is embedded in the binaries (see docs/limitations.md).
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
. "$root/pins.env"
work="${WORK_DIR:-$root/work}"

scenario="${1:-}"
if [ ! -f "$root/repos/endpoint/run/$scenario.run" ]; then
	echo "Usage: $0 <scenario>, one of:" >&2
	for run in "$root"/repos/endpoint/run/*.run; do
		basename "$run" .run >&2
	done
	exit 2
fi

# Scenarios with host-side test servers (tool/<scenario>-services.sh) keep
# their state in SVC_DIR; the servers are stopped however the run ends.
export SVC_DIR="$work/services/$scenario"
services="$root/tool/$scenario-services.sh"
if [ -x "$services" ]; then
	trap '"$services" stop "$SVC_DIR" || true' EXIT
fi

make -C "$work/build" -j"$(nproc)" "run/$scenario" KERNEL="$KERNEL" BOARD="$BOARD"
payload="$(cd "$work/build/var/run/$scenario" && find . -type f | LC_ALL=C sort \
	| xargs sha256sum | sha256sum | cut -d' ' -f1)"
echo "$scenario payload hash: $payload"
