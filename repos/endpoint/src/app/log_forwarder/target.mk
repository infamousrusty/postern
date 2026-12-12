# SPDX-License-Identifier: AGPL-3.0-only
TARGET = log_forwarder
SRC_CC = main.cc tls_link.cc
LIBS   = base libc libssl-minimal libcrypto-minimal

INC_DIR += $(PRG_DIR)

# The FreeBSD libc and OpenSSL headers do not pass -Wconversion. All other
# strict warnings stay enabled and are errors (docs/coding-rules.md, rule 10).
CC_CXX_WARN_STRICT_CONVERSION =
