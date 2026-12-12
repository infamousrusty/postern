# SPDX-License-Identifier: AGPL-3.0-only
.PHONY: setup m1 m3 analyze clean

setup:
	tool/setup.sh

# M1: isolation between own components
m1: setup
	tool/run.sh m1

# M3: network driver, default-deny NIC router, one lwIP client
m3: setup
	tool/run.sh m3

# Clang static analyser over own components (Genode Foundations, 5.6)
analyze: setup
	tool/analyze.sh

clean:
	rm -rf work/build
