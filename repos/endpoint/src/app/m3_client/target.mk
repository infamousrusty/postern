# SPDX-License-Identifier: AGPL-3.0-only
TARGET = m3_client
SRC_CC = main.cc
LIBS   = base libc

# The FreeBSD libc headers do not pass -Wconversion. All other strict
# warnings stay enabled and are errors (docs/coding-rules.md, rule 10).
CC_CXX_WARN_STRICT_CONVERSION =
