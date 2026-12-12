# SPDX-License-Identifier: AGPL-3.0-only
.PHONY: setup m1 analyze lint format clean

setup:
	tool/setup.sh

m1: setup
	tool/m1.sh

# Clang static analyser over own components (Genode Foundations, 5.6)
analyze: setup
	tool/analyze.sh

# Formatting, lint, workflow audit, complexity and secret checks (as in CI)
lint:
	tool/lint.sh

# Rewrite sources to satisfy the formatters
format:
	tool/lint.sh fix

clean:
	rm -rf work/build
