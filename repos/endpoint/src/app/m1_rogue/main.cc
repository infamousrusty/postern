/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * M1 rogue: a deliberately misbehaving component used as a negative test.
 *
 *  1. It requests an Adder session although init's configuration gives it
 *     no route to that service. The request must be denied.
 *  2. It allocates RAM until its quota is exhausted. Genode's environment
 *     allocator then asks the parent for more quota and blocks until the
 *     parent grants it. Init never does, so the rogue stays blocked inside
 *     its own budget while everyone else keeps running. Should the
 *     allocator return an error instead, that is equally contained.
 */

#include <base/component.h>
#include <base/log.h>
#include <base/id_space.h>
#include <parent/parent.h>
#include <adder_session/adder_session.h>

namespace M1_rogue {

	using namespace Genode;

	static constexpr size_t CHUNK_BYTES = 256UL * 1024UL;
	static constexpr unsigned MAX_CHUNKS = 4096; /* 1 GiB upper bound */

	static bool adder_session_denied(Env &);
	static unsigned chunks_until_exhausted(Env &);
}


/*
 * Ask the parent for an Adder session without the convenience wrapper, so
 * that a denial is returned as a value instead of stopping the component.
 */
static bool M1_rogue::adder_session_denied(Env &env)
{
	Parent::Client client {};
	Id_space<Parent::Client>::Element const element { client, env.id_space() };

	Parent::Session_args const args { "ram_quota=8192, cap_quota=4" };

	return env.try_session(Adder::Session::service_name(), element.id(), args, Affinity())
	    .convert<bool>([&](Session_capability) { return false; },
	                   [&](Session_error e) { return e == Session_error::DENIED; });
}


/*
 * Allocate fixed-size chunks until the allocator refuses or blocks. Returns
 * the number of chunks obtained. The loop is bounded by MAX_CHUNKS.
 */
static unsigned M1_rogue::chunks_until_exhausted(Env &env)
{
	unsigned count = 0;

	for (unsigned i = 0; i < MAX_CHUNKS; i++) {

		bool const ok = env.ram()
		                    .try_alloc(CHUNK_BYTES)
		                    .convert<bool>(
								[&](Ram::Allocation &a) {
									a.deallocate = false;
									return true;
								},
								[&](Ram::Error) { return false; });

		if (!ok)
			break;

		count++;
	}
	return count;
}


void Component::construct(Genode::Env &env)
{
	using namespace Genode;

	if (M1_rogue::adder_session_denied(env))
		log("rogue: Adder session denied");
	else
		error("rogue: Adder session was NOT denied");

	log("rogue: allocating RAM beyond quota");

	/* expected to block in here once the quota is used up */
	unsigned const chunks = M1_rogue::chunks_until_exhausted(env);

	if (chunks < M1_rogue::MAX_CHUNKS)
		log("rogue: allocation refused after ", chunks * (M1_rogue::CHUNK_BYTES / 1024), " KiB");
	else
		error("rogue: RAM quota was NOT enforced");
}
