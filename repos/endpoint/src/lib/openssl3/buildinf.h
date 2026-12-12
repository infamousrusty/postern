/* SPDX-License-Identifier: AGPL-3.0-only */

/*
 * Build information for OpenSSL's crypto/cversion.c and crypto/info.c.
 * OpenSSL's makefile generates this file with the build date and the
 * compiler command line; fixed content keeps the build reproducible.
 * The PLATFORM and DATE strings those files also expect are set in
 * lib/mk/openssl3.inc.
 */
#ifndef _OPENSSL3_BUILDINF_H_
#define _OPENSSL3_BUILDINF_H_

static const char compiler_flags[] = "compiler: see lib/mk/openssl3.inc";

#endif /* _OPENSSL3_BUILDINF_H_ */
