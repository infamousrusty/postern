# SPDX-License-Identifier: AGPL-3.0-only
.PHONY: setup m1 m3 analyze tidy lint format clean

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

# clang-tidy over own components with the flags of the real build
tidy: setup
	tool/tidy.sh

# Formatting, lint, workflow audit, complexity and secret checks (as in CI)
lint:
	tool/lint.sh

# Rewrite sources to satisfy the formatters
format:
	tool/lint.sh fix

clean:
	rm -rf work/build

# Documentation: regenerate the indexes, run the checks that CI runs, start a
# decision record (make adr TITLE="Use X for Y"). See docs/documentation.md.
.PHONY: docs docs-check adr
docs:
	tool/docs.sh index

docs-check:
	tool/docs.sh check

adr:
	tool/docs.sh adr "$(TITLE)"
