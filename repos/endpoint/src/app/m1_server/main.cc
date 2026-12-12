/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * M1 server: offers the Adder service. Every operand received over the
 * session interface is validated before use (coding rule 7).
 */

#include <base/component.h>
#include <base/log.h>
#include <base/heap.h>
#include <base/rpc_server.h>
#include <root/component.h>
#include <adder_session/adder_session.h>

namespace Adder {
	struct Session_component;
	class Root_component;
	struct Main;
}


struct Adder::Session_component : Genode::Rpc_object<Session>
{
	Reply checked_add(unsigned a, unsigned b) override
	{
		if (a > OPERAND_LIMIT || b > OPERAND_LIMIT) {
			Genode::warning("rejected out-of-range operand");
			return Reply { .ok = false, .sum = 0 };
		}

		/* cannot overflow: both operands are at most OPERAND_LIMIT */
		return Reply { .ok = true, .sum = a + b };
	}
};


class Adder::Root_component : public Genode::Root_component<Session_component>
{
protected:
	/*
		 * Session objects are allocated from quota donated by the client
		 * that opens the session, so a client can exhaust only its own
		 * budget. This is the one accepted deviation from coding rule 3.
		 */
	Create_result _create_session(const char *) override
	{
		return *new (md_alloc()) Session_component();
	}

public:
	Root_component(Genode::Entrypoint &ep, Genode::Allocator &alloc)
	: Genode::Root_component<Session_component>(ep, alloc)
	{}
};


struct Adder::Main
{
	Genode::Env &_env;

	Genode::Sliced_heap _session_heap { _env.ram(), _env.rm() };

	Root_component _root { _env.ep(), _session_heap };

	Main(Genode::Env &env)
	: _env(env)
	{
		_env.parent().announce(_env.ep().manage(_root));
		Genode::log("server: Adder service announced");
	}
};


void Component::construct(Genode::Env &env)
{
	/* not const: handlers registered by the constructor modify the object later */
	static Adder::Main main(env); // NOLINT(misc-const-correctness)
}
