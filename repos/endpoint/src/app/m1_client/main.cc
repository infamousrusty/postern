/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * M1 client: the only component routed to the Adder service. It issues one
 * valid and one invalid request per round, for a fixed number of rounds
 * spread over time, so that the run script can show the client and server
 * keep working while the rogue component misbehaves.
 */

#include <base/component.h>
#include <base/log.h>
#include <timer_session/connection.h>
#include <adder_session/connection.h>

namespace M1_client {
	struct Main;
}


struct M1_client::Main
{
	static constexpr unsigned ROUNDS = 6;
	static constexpr unsigned ROUND_PERIOD_US = 500u * 1000u;

	Genode::Env &_env;

	Adder::Connection _adder { _env };
	Timer::Connection _timer { _env };

	unsigned _round = 0;
	bool _failed = false;

	Timer::Periodic_timeout<Main> _timeout { _timer, *this, &Main::_handle_timeout,
		                                     Genode::Microseconds { ROUND_PERIOD_US } };

	/* one valid request must succeed with the right sum */
	bool _valid_request_ok()
	{
		Adder::Reply const reply = _adder.checked_add(_round, 40);
		return reply.ok && reply.sum == _round + 40;
	}

	/* one out-of-range request must be rejected by the server */
	bool _invalid_request_rejected()
	{
		Adder::Reply const reply = _adder.checked_add(Adder::OPERAND_LIMIT + 1, 1);
		return !reply.ok;
	}

	void _handle_timeout(Genode::Duration)
	{
		if (_round >= ROUNDS || _failed)
			return;

		if (!_valid_request_ok() || !_invalid_request_rejected()) {
			_failed = true;
			Genode::error("client: round ", _round, " FAILED");
			return;
		}

		Genode::log("client: round ", _round, " ok");
		_round++;

		if (_round == ROUNDS)
			Genode::log("client: all rounds ok");
	}

	Main(Genode::Env &env)
	: _env(env)
	{}
};


void Component::construct(Genode::Env &env)
{
	/* not const: handlers registered by the constructor modify the object later */
	static M1_client::Main main(env); // NOLINT(misc-const-correctness)
}
