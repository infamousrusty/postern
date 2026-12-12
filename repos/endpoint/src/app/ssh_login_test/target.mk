# SPDX-License-Identifier: AGPL-3.0-only
TARGET = ssh_login_test
SRC_CC = main.cc
LIBS   = base libc libssh libcrypto3

# The FreeBSD libc headers do not pass -Wconversion. All other strict
# warnings stay enabled and are errors (docs/coding-rules.md, rule 10).
CC_CXX_WARN_STRICT_CONVERSION =
