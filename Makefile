# SPDX-License-Identifier: AGPL-3.0-only
.PHONY: setup m1 analyze clean

setup:
	tool/setup.sh

m1: setup
	tool/m1.sh

# Clang static analyser over own components (Genode Foundations, 5.6)
analyze: setup
	tool/analyze.sh

clean:
	rm -rf work/build
