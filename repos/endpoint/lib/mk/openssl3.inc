# SPDX-License-Identifier: AGPL-3.0-only
#
# Common part of the OpenSSL 3.5 libraries. Both are static: the log
# forwarder is their only user, and a static library needs no symbol file.
OPENSSL_SRC_DIR := $(call select_from_ports,openssl)/src/lib/openssl

LIBS += libc

# buildinf.h (fixed content, for a reproducible build) comes first
INC_DIR += $(REP_DIR)/src/lib/openssl3
INC_DIR += $(OPENSSL_SRC_DIR)
INC_DIR += $(OPENSSL_SRC_DIR)/include
INC_DIR += $(OPENSSL_SRC_DIR)/crypto
INC_DIR += $(OPENSSL_SRC_DIR)/crypto/modes
INC_DIR += $(OPENSSL_SRC_DIR)/providers/common/include
INC_DIR += $(OPENSSL_SRC_DIR)/providers/implementations/include
INC_DIR += $(OPENSSL_SRC_DIR)/providers/fips/include

# As OpenSSL's own makefile for this configuration, plus:
# OPENSSL_AES_CONST_TIME selects the constant-time C implementation of AES
# in place of the table-based one, which leaks key bits through the cache.
CC_OPT += -DOPENSSL_BUILDING_OPENSSL -DNDEBUG -DL_ENDIAN
CC_OPT += -DOPENSSL_AES_CONST_TIME
CC_OPT += -DOPENSSLDIR=\"/nonexistent\" -DENGINESDIR=\"/nonexistent\"
CC_OPT += -DMODULESDIR=\"/nonexistent\"

# fixed build information in place of the build date, see
# src/lib/openssl3/buildinf.h
CC_OPT += -DPLATFORM=\"platform:genode-x86_64\"
CC_OPT += -DDATE=\"built-on:unspecified\"

vpath %.c $(OPENSSL_SRC_DIR)

# third-party C code: not held to the project's warning level
CC_CXX_WARN_STRICT =
