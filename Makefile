# SPDX-License-Identifier: AGPL-3.0-only
.PHONY: setup m1 m3 m4 ssh-login test coverage fuzz analyze tidy lint format clean

setup:
	tool/setup.sh

# M1: isolation between own components
m1: setup
	tool/run.sh m1

# M3: network driver, default-deny NIC router, one lwIP client
m3: setup
	tool/run.sh m3

# M4: log forwarder (syslog over TLS 1.3) and SNTP time; starts a test
# rsyslog and, through sudo, a test NTP server on this machine
m4: setup
	tool/run.sh m4

# SSH login against the libssh port: logins and refusals from the OpenSSH
# client on this machine; makes throwaway keys under work/
ssh-login: setup
	tool/run.sh ssh_login

# Host-side unit tests of the Genode-independent logic, with sanitisers
test:
	tool/host-test.sh

# Coverage of the Genode-independent logic by the unit tests, with floors
coverage:
	tool/coverage.sh

# Replay the fuzz corpus, then fuzz for FUZZ_SECONDS (default 60)
fuzz:
	tool/fuzz.sh $(or $(FUZZ_SECONDS),60)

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
