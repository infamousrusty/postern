/* SPDX-License-Identifier: AGPL-3.0-only */

/*
 * Build information for OpenSSL's crypto/cversion.c and crypto/info.c.
 * OpenSSL's makefile generates this file with the build date and the
 * compiler command line; fixed content keeps the build reproducible.
 */
#ifndef POSTERN_OPENSSL3_BUILDINF_H
#define POSTERN_OPENSSL3_BUILDINF_H

#define PLATFORM "platform: genode-x86_64"
#define DATE "built on: reproducible build, date unspecified"

static const char compiler_flags[] = "compiler: see lib/mk/openssl3.inc";

#endif
