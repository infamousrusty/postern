#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Build and run the host-side unit tests of the Genode-independent logic
# (repos/endpoint/include/logfwd) with strict warnings and the address and
# undefined-behaviour sanitisers. Needs g++.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="${WORK_DIR:-$root/work}"
mkdir -p "$work/host-test"

g++ -std=c++20 -O1 -g -Wall -Wextra -Wconversion -Werror \
	-fsanitize=address,undefined -fno-sanitize-recover=all \
	-I"$root/repos/endpoint/include" \
	"$root/repos/endpoint/test/logfwd_test.cc" -o "$work/host-test/logfwd_test"
"$work/host-test/logfwd_test"
