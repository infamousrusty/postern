/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * M4 chatter: a test component that logs a numbered line at a fixed rate.
 * The numbering lets the test show that logging clients keep running while
 * the log receiver is away, and which lines were lost. Some lines are
 * warnings or errors, and one tries to smuggle a terminal escape sequence
 * and a forged syslog message through the log forwarder.
 */

#include <base/component.h>
#include <base/log.h>
#include <timer_session/connection.h>

namespace M4_chatter {
	struct Main;
}


struct M4_chatter::Main
{
	static constexpr unsigned PERIOD_US = 100u * 1000u;

	Genode::Env &_env;

	Timer::Connection _timer { _env };

	unsigned _line = 0;

	Timer::Periodic_timeout<Main> _timeout { _timer, *this, &Main::_handle_timeout,
		                                     Genode::Microseconds { PERIOD_US } };

	void _handle_timeout(Genode::Duration)
	{
		_line++;

		if (_line % 50 == 0)
			Genode::error("chatter: line ", _line, " (error)");
		else if (_line % 10 == 0)
			Genode::warning("chatter: line ", _line, " (warning)");
		else
			Genode::log("chatter: line ", _line);

		if (_line == 20)
			Genode::log("chatter: inject \033[31mred\033[0m\n"
			            "<0>1 2000-01-01T00:00:00Z evil kernel - - - forged");
	}

	Main(Genode::Env &env)
	: _env(env)
	{}
};


void Component::construct(Genode::Env &env)
{
	/* not const: the timeout handler modifies the object after construction */
	static M4_chatter::Main main(env); // NOLINT(misc-const-correctness)
}
