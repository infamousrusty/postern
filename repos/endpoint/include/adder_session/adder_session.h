/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Interface of the M1 demonstration service: a bounded addition with
 * explicit input validation on the server side.
 */

#ifndef _INCLUDE__ADDER_SESSION__ADDER_SESSION_H_
#define _INCLUDE__ADDER_SESSION__ADDER_SESSION_H_

#include <session/session.h>
#include <base/rpc.h>

namespace Adder {
	struct Session;
	struct Reply;

	/* largest operand the server accepts */
	static constexpr unsigned OPERAND_LIMIT = 1000u * 1000u;
}


/*
 * Value returned by the server. 'ok' is false if an operand was rejected,
 * in which case 'sum' is zero and must not be used.
 */
struct Adder::Reply
{
	bool     ok;
	unsigned sum;
};


struct Adder::Session : Genode::Session
{
	static const char *service_name() { return "Adder"; }

	enum { CAP_QUOTA = 4 };

	virtual Reply checked_add(unsigned a, unsigned b) = 0;

	GENODE_RPC(Rpc_checked_add, Reply, checked_add, unsigned, unsigned);
	GENODE_RPC_INTERFACE(Rpc_checked_add);
};

#endif /* _INCLUDE__ADDER_SESSION__ADDER_SESSION_H_ */
