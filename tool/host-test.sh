#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Build and run the host-side unit tests of the Genode-independent logic
# (repos/endpoint/include), one program per repos/endpoint/test/*_test.cc,
# with strict warnings and the address and undefined-behaviour sanitisers.
# Needs g++.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="${WORK_DIR:-$root/work}"
mkdir -p "$work/host-test"

for source in "$root"/repos/endpoint/test/*_test.cc; do
	name="$(basename "$source" .cc)"
	g++ -std=c++20 -O1 -g -Wall -Wextra -Wconversion -Werror \
		-fsanitize=address,undefined -fno-sanitize-recover=all \
		-I"$root/repos/endpoint/include" \
		"$source" -o "$work/host-test/$name"
	"$work/host-test/$name"
done
