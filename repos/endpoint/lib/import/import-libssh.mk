# SPDX-License-Identifier: AGPL-3.0-only
INC_DIR += $(call select_from_ports,libssh)/src/lib/libssh/include

# the library is linked statically: no import/export decoration of symbols
CC_OPT += -DLIBSSH_STATIC
