# SPDX-License-Identifier: AGPL-3.0-only
#
# libssl of OpenSSL 3.5, see ports/openssl.port for the feature set.
include $(REP_DIR)/lib/mk/openssl3.inc
include $(REP_DIR)/lib/mk/openssl3-ssl-sources.inc

LIBS += libcrypto3
