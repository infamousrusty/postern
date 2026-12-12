/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * M3 client: the one component with a network session. It runs the probes
 * listed in its configuration, each a TCP connection or a UDP datagram to
 * one address and port, and compares what happened with what the
 * configuration says must happen: "reply" (the payload was echoed), "connect"
 * (a TCP connection without an echo) or "none". The probe that expects an
 * answer runs first, so the forbidden probes run only once the network is
 * known to work. Behind every forbidden TCP destination an echo service
 * listens, so a probe without an answer shows that the NIC router dropped
 * the traffic, not that nobody answered.
 */

#include <base/attached_rom_dataspace.h>
#include <base/log.h>
#include <libc/component.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

namespace M3_client {

	using Name = Genode::String<32>;

	/*
	 * REPLY:     the echoed payload came back
	 * CONNECTED: a TCP connection was established, but nothing was echoed
	 * NONE:      no connection and no reply within the time bound
	 * SENT:      internal, the payload left and the echo is awaited
	 */
	enum class Outcome { REPLY, CONNECTED, NONE, SENT, ERROR };

	struct Probe;
	struct Main;

	static constexpr unsigned MAX_PROBES = 8;
	static constexpr unsigned MAX_ATTEMPTS = 20;
	static constexpr unsigned WAIT_SECONDS = 4;
	static constexpr char PAYLOAD[] = "m3-probe\n";
	static constexpr size_t PAYLOAD_LEN = sizeof(PAYLOAD) - 1;

	static char const *outcome_name(Outcome const outcome)
	{
		switch (outcome) {
		case Outcome::REPLY:
			return "reply";
		case Outcome::CONNECTED:
			return "connect";
		case Outcome::NONE:
			return "none";
		case Outcome::SENT:
		case Outcome::ERROR:
			break;
		}
		return "error";
	}
}


struct M3_client::Probe
{
	Name const name;
	bool const tcp;
	Name const ip;
	unsigned const port;
	unsigned const attempts;
	Outcome const expected;

	static Outcome _expected_from(Genode::Node const &node)
	{
		Name const value = node.attribute_value("expect", Name());
		if (value == "reply")
			return Outcome::REPLY;
		if (value == "connect")
			return Outcome::CONNECTED;
		if (value == "none")
			return Outcome::NONE;
		return Outcome::ERROR;
	}

	Probe(Genode::Node const &node)
	: name(node.attribute_value("name", Name())),
	  tcp(node.attribute_value("proto", Name()) == "tcp"),
	  ip(node.attribute_value("ip", Name())),
	  port(node.attribute_value("port", 0u)),
	  attempts(node.attribute_value("attempts", 1u)),
	  expected(_expected_from(node))
	{}

	/* reject a probe whose configuration is incomplete or out of range */
	bool valid(Genode::Node const &node) const
	{
		Name const proto = node.attribute_value("proto", Name());
		in_addr addr {};

		return name.length() > 1 && (proto == "tcp" || proto == "udp") &&
		       inet_pton(AF_INET, ip.string(), &addr) == 1 && port > 0 && port <= 65535 &&
		       attempts > 0 && attempts <= MAX_ATTEMPTS && expected != Outcome::ERROR;
	}

	/* wait until 'fd' is readable or writeable, bounded by WAIT_SECONDS */
	static bool _ready(int const fd, bool const for_write)
	{
		fd_set fds;
		FD_ZERO(&fds);
		FD_SET(fd, &fds);

		timeval timeout { .tv_sec = WAIT_SECONDS, .tv_usec = 0 };

		int const ret = for_write ? select(fd + 1, nullptr, &fds, nullptr, &timeout)
		                          : select(fd + 1, &fds, nullptr, nullptr, &timeout);
		return ret == 1;
	}

	/* true if the echoed payload comes back within the time bound */
	static bool _echoed(int const fd)
	{
		char buf[PAYLOAD_LEN] {};
		size_t got = 0;

		/* at most one read per payload byte */
		for (unsigned i = 0; i < PAYLOAD_LEN && got < PAYLOAD_LEN; i++) {
			if (!_ready(fd, false))
				return false;

			ssize_t const n = recv(fd, &buf[got], PAYLOAD_LEN - got, 0);
			if (n <= 0)
				return false;

			got += (size_t)n;
		}
		return got == PAYLOAD_LEN && memcmp(buf, PAYLOAD, PAYLOAD_LEN) == 0;
	}

	/*
	 * Connect and send the payload over TCP. Returns SENT when the payload
	 * was sent, NONE when the peer did not accept the connection within the
	 * bound, ERROR on a local failure.
	 */
	static Outcome _send_tcp(int const fd, sockaddr const &sa, socklen_t const sa_len)
	{
		if (connect(fd, &sa, sa_len) == -1 && errno != EINPROGRESS)
			return Outcome::ERROR;

		if (!_ready(fd, true))
			return Outcome::NONE; /* no SYN-ACK within the bound */

		int status = -1;
		socklen_t len = sizeof(status);
		if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &status, &len) == -1)
			return Outcome::ERROR;
		if (status != 0)
			return Outcome::NONE;

		if (send(fd, PAYLOAD, PAYLOAD_LEN, 0) != (ssize_t)PAYLOAD_LEN)
			return Outcome::ERROR;
		return Outcome::SENT;
	}

	/* send the payload over UDP, SENT on success, ERROR otherwise */
	static Outcome _send_udp(int const fd, sockaddr const &sa, socklen_t const sa_len)
	{
		if (sendto(fd, PAYLOAD, PAYLOAD_LEN, 0, &sa, sa_len) != (ssize_t)PAYLOAD_LEN)
			return Outcome::ERROR;
		return Outcome::SENT;
	}

	Outcome _exchange(int const fd, sockaddr_in const &dst) const
	{
		if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
			return Outcome::ERROR;

		sockaddr const &sa = reinterpret_cast<sockaddr const &>(dst);

		Outcome const sent = tcp ? _send_tcp(fd, sa, sizeof(dst)) : _send_udp(fd, sa, sizeof(dst));
		if (sent != Outcome::SENT)
			return sent;

		if (_echoed(fd))
			return Outcome::REPLY;

		return tcp ? Outcome::CONNECTED : Outcome::NONE;
	}

	Outcome _run_once() const
	{
		sockaddr_in dst {};
		dst.sin_family = AF_INET;
		dst.sin_port = htons((uint16_t)port);
		if (inet_pton(AF_INET, ip.string(), &dst.sin_addr) != 1)
			return Outcome::ERROR;

		int const fd = socket(AF_INET, tcp ? SOCK_STREAM : SOCK_DGRAM, 0);
		if (fd == -1)
			return Outcome::ERROR;

		Outcome const outcome = _exchange(fd, dst);

		if (close(fd) == -1)
			return Outcome::ERROR;

		return outcome;
	}

	/*
	 * Repeat until anything answers, at most 'attempts' times. Probes that
	 * expect an answer use several attempts to wait for the network driver
	 * to bring the link up.
	 */
	Outcome run() const
	{
		Outcome outcome = Outcome::ERROR;

		for (unsigned i = 0; i < attempts && i < MAX_ATTEMPTS; i++) {
			outcome = _run_once();
			if (outcome != Outcome::NONE)
				break;
		}
		return outcome;
	}
};


struct M3_client::Main
{
	Libc::Env &_env;

	Genode::Attached_rom_dataspace _config { _env, "config" };

	unsigned _count = 0;
	unsigned _failed = 0;

	void _run_probe(Genode::Node const &node)
	{
		if (_count >= MAX_PROBES) {
			Genode::error("client: more than ", MAX_PROBES, " probes, FAILED");
			_failed++;
			return;
		}
		_count++;

		Probe const probe(node);
		if (!probe.valid(node)) {
			Genode::error("client: probe ", _count, " misconfigured, FAILED");
			_failed++;
			return;
		}

		Outcome const outcome = probe.run();

		if (outcome == probe.expected) {
			Genode::log("client: probe ", probe.name, " ok (", outcome_name(outcome), ")");
			return;
		}
		Genode::error("client: probe ", probe.name, " FAILED: expected ",
		              outcome_name(probe.expected), ", got ", outcome_name(outcome));
		_failed++;
	}

	Main(Libc::Env &env)
	: _env(env)
	{
		Libc::with_libc([&] {
			_config.node().for_each_sub_node("probe",
			                                 [&](Genode::Node const &node) { _run_probe(node); });
		});

		if (_count == 0) {
			Genode::error("client: no probes configured, FAILED");
			return;
		}
		if (_failed == 0)
			Genode::log("client: all ", _count, " probes ok");
	}
};


void Libc::Component::construct(Libc::Env &env)
{
	/* not const: handlers registered by the constructor modify the object later */
	static M3_client::Main main(env); // NOLINT(misc-const-correctness)
}
