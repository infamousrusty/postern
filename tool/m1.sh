#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Build and run milestone M1 in QEMU. Exit status 0 means M1 passed.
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

make -C "$work/build" -j"$(nproc)" run/m1 KERNEL="$KERNEL" BOARD="$BOARD"
payload="$(cd "$work/build/var/run/m1" && find . -type f | LC_ALL=C sort \
           | xargs sha256sum | sha256sum | cut -d' ' -f1)"
echo "M1 payload hash: $payload"
