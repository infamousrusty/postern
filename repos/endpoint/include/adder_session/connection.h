/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

#ifndef _INCLUDE__ADDER_SESSION__CONNECTION_H_
#define _INCLUDE__ADDER_SESSION__CONNECTION_H_

#include <adder_session/adder_session.h>
#include <base/rpc_client.h>
#include <base/connection.h>

namespace Adder {
	struct Session_client;
	struct Connection;
}


struct Adder::Session_client : Genode::Rpc_client<Session>
{
	Session_client(Genode::Capability<Session> cap)
	: Genode::Rpc_client<Session>(cap)
	{}

	Reply checked_add(unsigned a, unsigned b) override { return call<Rpc_checked_add>(a, b); }
};


struct Adder::Connection : Genode::Connection<Session>, Session_client
{
	Connection(Genode::Env &env)
	: Genode::Connection<Session>(env, Label(), Ram_quota { 8UL * 1024UL }, Args()),
	  Session_client(cap())
	{}
};

#endif /* _INCLUDE__ADDER_SESSION__CONNECTION_H_ */
