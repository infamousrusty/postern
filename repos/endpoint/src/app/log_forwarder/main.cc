/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Log forwarder: the single component that receives the log output of all
 * other components (LOG service) and sends it as RFC 5424 syslog over
 * TLS 1.3 (RFC 5425) to one receiver.
 *
 * - A LOG client never waits for the network. Its line is sanitised, put
 *   into a fixed-size ring buffer and the call returns.
 * - While the receiver is unreachable the ring keeps the most recent
 *   lines. Overwritten lines are counted and the count is sent as a
 *   message of its own once the receiver is back.
 * - Time comes from the 'set_rtc' report of the SNTP client. Until the
 *   first report arrives, messages carry no timestamp and are marked as
 *   unsynchronised.
 */

#include <base/attached_rom_dataspace.h>
#include <base/heap.h>
#include <base/log.h>
#include <libc/component.h>
#include <log_session/log_session.h>
#include <root/component.h>
#include <timer_session/connection.h>
#include <util/reconstructible.h>

#include <logfwd/syslog.h>
#include <tls_link.h>

namespace Log_forwarder {

	using namespace Genode;

	/* the pure-logic headers bring in the C types of the same name */
	using Genode::size_t;
	using Genode::uint64_t;

	using Text = Genode::String<64>;

	class Buffer;
	class Session_component;
	class Root;
	struct Main;

	static constexpr unsigned RING_CAPACITY = 1024;
}


/*
 * Ring buffer plus the clock needed to stamp records
 */
class Log_forwarder::Buffer
{
private:
	Timer::Connection &_timer;
	bool const _echo;

	Logfwd::Ring<RING_CAPACITY> _ring {};

	uint64_t _sequence = 0;
	bool _synced = false;
	uint64_t _sync_epoch_ms = 0;
	uint64_t _sync_uptime_ms = 0;

public:
	Buffer(Timer::Connection &timer, bool echo, unsigned lines)
	: _timer(timer),
	  _echo(echo)
	{
		_ring.limit(lines);
	}

	uint64_t uptime_ms() { return _timer.curr_time().trunc_to_plain_ms().value; }

	void sync(uint64_t const epoch_s)
	{
		_sync_epoch_ms = epoch_s * 1000;
		_sync_uptime_ms = uptime_ms();
		_synced = true;
	}

	bool synced() const { return _synced; }

	/* a record stamped with the current time; 'app' must be sanitised */
	Logfwd::Record stamped(Logfwd::App const &app)
	{
		Logfwd::Record r {};
		r.sequence = _sequence++;
		r.uptime_ms = uptime_ms();
		r.synced = _synced;
		r.epoch_ms = _synced ? _sync_epoch_ms + (r.uptime_ms - _sync_uptime_ms) : 0;
		copy_cstring(r.app, app, sizeof(r.app));
		return r;
	}

	/* split untrusted text into lines and store each as one record */
	void add_text(Logfwd::App const &app, Logfwd::View const &text)
	{
		size_t pos = 0;

		/* each round consumes at least one byte */
		for (size_t i = 0; i < text.size() && pos < text.size() && text.at(pos) != 0; i++) {
			Logfwd::Record r = stamped(app);
			pos = Logfwd::sanitise_line(text, pos, r.msg);
			if (r.msg[0] == 0)
				continue;

			r.severity = Logfwd::severity_of(r.msg);
			_ring.push(r);

			if (_echo)
				log("[", Cstring(app), "] ", Cstring(r.msg));
		}
	}

	Logfwd::Ring<RING_CAPACITY> &ring() { return _ring; }
};


class Log_forwarder::Session_component : public Rpc_object<Log_session>
{
private:
	Buffer &_buffer;
	Logfwd::App _app {};

public:
	Session_component(Session_label const &label, Buffer &buffer)
	: _buffer(buffer)
	{
		Logfwd::sanitise_app(Logfwd::View(label.string(), label.length()), _app);
	}

	void write(String const &text) override
	{
		if (!text.valid_string())
			return;

		_buffer.add_text(_app, Logfwd::View(text.string(), text.size()));
	}
};


class Log_forwarder::Root : public Root_component<Session_component>
{
private:
	Buffer &_buffer;

protected:
	Create_result _create_session(const char *args) override
	{
		return *new (md_alloc()) Session_component(label_from_args(args), _buffer);
	}

public:
	Root(Entrypoint &ep, Allocator &md_alloc, Buffer &buffer)
	: Root_component<Session_component>(ep, md_alloc),
	  _buffer(buffer)
	{}
};


struct Log_forwarder::Main
{
	static constexpr unsigned POLL_PERIOD_US = 100u * 1000u;
	static constexpr unsigned BURST = 16; /* frames per poll */

	Libc::Env &_env;

	Attached_rom_dataspace _config_rom { _env, "config" };
	Attached_rom_dataspace _ca_rom { _env, "ca.pem" };
	Attached_rom_dataspace _cert_rom { _env, "client_cert.pem" };
	Attached_rom_dataspace _key_rom { _env, "client_key.pem" };
	Attached_rom_dataspace _rtc_rom { _env, "set_rtc" };

	Node const _config { _config_rom.node() };

	Text const _hostname_attr { _config.attribute_value("hostname", Text("-")) };
	Text const _dst_ip { _config.attribute_value("dst_ip", Text()) };
	Text const _server_name { _config.attribute_value("server_name", Text()) };
	unsigned const _dst_port { _config.attribute_value("dst_port", 6514u) };
	unsigned const _facility { _config.attribute_value("facility", 16u) };
	uint64_t const _retry_ms { _config.attribute_value("retry_ms", 2000ull) };

	Timer::Connection _timer { _env };

	Buffer _buffer { _timer, _config.attribute_value("echo", false),
		             _config.attribute_value("ring_lines", (unsigned)RING_CAPACITY) };

	Sliced_heap _session_alloc { _env.ram(), _env.rm() };
	Root _root { _env.ep(), _session_alloc, _buffer };

	Constructible<Tls_link> _link {};

	/* frame being sent; kept until the link reports DONE */
	Logfwd::Host _hostname {};
	Logfwd::App const _own_app { "log_forwarder" };

	Logfwd::Frame _frame {};
	size_t _frame_len = 0;
	bool _frame_is_report = false; /* drop report, not a ring record */
	uint64_t _frame_ref = 0; /* record sequence or drop count */

	uint64_t _next_attempt_ms = 0;
	Tls_link::State _seen_state = Tls_link::State::DOWN;
	Tls_link::Fault _seen_fault = Tls_link::Fault::NONE;

	Signal_handler<Main> _rtc_handler { _env.ep(), *this, &Main::_handle_rtc };

	Timer::Periodic_timeout<Main> _poll_timeout { _timer, *this, &Main::_handle_poll,
		                                          Microseconds { POLL_PERIOD_US } };

	static Tls_link::Pem _pem(Attached_rom_dataspace const &rom)
	{
		char const *start = rom.local_addr<char const>();
		Logfwd::View const text(start, rom.size());
		size_t len = 0;

		/* length of the text, bounded by the size of the ROM module */
		for (; len < text.size() && text.at(len) != 0; len++)
			;

		return { start, len };
	}

	/* a message of the forwarder itself, kept in the ring like any other */
	void _note(Logfwd::Severity const severity, auto const &...args)
	{
		Genode::String<Logfwd::MSG_MAX> const msg(args...);

		Logfwd::Record r = _buffer.stamped(_own_app);
		r.severity = severity;
		copy_cstring(r.msg, msg.string(), sizeof(r.msg));
		_buffer.ring().push(r);

		log(msg);
	}

	void _handle_rtc()
	{
		_rtc_rom.update();
		Node const node = _rtc_rom.node();

		Logfwd::Civil const time { .year = node.attribute_value("year", 0u),
			                       .month = node.attribute_value("month", 0u),
			                       .day = node.attribute_value("day", 0u),
			                       .hour = node.attribute_value("hour", 99u),
			                       .minute = node.attribute_value("minute", 99u),
			                       .second = node.attribute_value("second", 99u) };

		if (!node.has_type("set_rtc") || !time.valid())
			return; /* no report yet, or an implausible one */

		bool const first = !_buffer.synced();
		_buffer.sync(Logfwd::epoch_from_civil(time));
		if (first)
			_note(Logfwd::SEV_INFO, "clock synchronised");
	}

	/* fill '_frame' with the next thing to send; false if nothing is due */
	bool _next_frame()
	{
		Logfwd::Ring<RING_CAPACITY> &ring = _buffer.ring();

		if (ring.dropped() > 0) {
			Logfwd::Record r = _buffer.stamped(_own_app);
			r.severity = Logfwd::SEV_WARNING;
			Genode::String<Logfwd::MSG_MAX> const msg("dropped ", ring.dropped(),
			                                          " log lines (ring buffer full)");
			copy_cstring(r.msg, msg.string(), sizeof(r.msg));

			_frame_is_report = true;
			_frame_ref = ring.dropped();
			_frame_len = Logfwd::frame(_frame, r, _facility, _hostname);
			return _frame_len > 0;
		}
		if (ring.empty())
			return false;

		_frame_is_report = false;
		_frame_ref = ring.oldest().sequence;
		_frame_len = Logfwd::frame(_frame, ring.oldest(), _facility, _hostname);
		if (_frame_len == 0)
			ring.pop_if(_frame_ref); /* cannot be framed, discard */
		return _frame_len > 0;
	}

	void _frame_sent()
	{
		if (_frame_is_report)
			_buffer.ring().clear_dropped(_frame_ref);
		else
			_buffer.ring().pop_if(_frame_ref);
		_frame_len = 0;
	}

	void _send_pending()
	{
		for (unsigned i = 0; i < BURST; i++) {
			if (_frame_len == 0 && !_next_frame())
				return;

			Tls_link::Send const result = _link->send(_frame, _frame_len);
			if (result == Tls_link::Send::DONE) {
				_frame_sent();
				continue;
			}
			if (result == Tls_link::Send::FAILED)
				_frame_len = 0; /* record stays in the ring */
			return;
		}
	}

	/* log connection state changes once, not on every retry */
	void _track_link()
	{
		Tls_link::State const state = _link->state();
		Tls_link::Fault const fault = _link->fault();

		if (state == Tls_link::State::READY && _seen_state != state) {
			_note(Logfwd::SEV_INFO, "connected to receiver");
			_seen_fault = Tls_link::Fault::NONE;
		}
		if (state == Tls_link::State::DOWN && fault != _seen_fault) {
			_seen_fault = fault;
			if (fault == Tls_link::Fault::UNTRUSTED)
				_note(Logfwd::SEV_ERROR, "receiver down: ", Tls_link::fault_name(fault), " (",
				      _link->verify_error(), ")");
			else
				_note(Logfwd::SEV_WARNING, "receiver down: ", Tls_link::fault_name(fault));
		}
		_seen_state = state;
	}

	void _handle_poll(Duration)
	{
		if (!_link.constructed() || !_link->usable())
			return;

		Libc::with_libc([&] {
			uint64_t const now = _buffer.uptime_ms();

			_link->poll(now);
			_track_link();

			if (_link->state() == Tls_link::State::DOWN && now >= _next_attempt_ms) {
				_frame_len = 0;
				_next_attempt_ms = now + _retry_ms;
				_link->connect(now);
			}
			if (_link->state() == Tls_link::State::READY)
				_send_pending();
		});
	}

	Main(Libc::Env &env)
	: _env(env)
	{
		copy_cstring(_hostname, _hostname_attr.string(), sizeof(_hostname));
		_rtc_rom.sigh(_rtc_handler);
		_handle_rtc();

		Libc::with_libc([&] {
			_link.construct(Tls_link::Config { .ip = _dst_ip.string(),
			                                   .port = _dst_port,
			                                   .server_name = _server_name.string(),
			                                   .ca = _pem(_ca_rom),
			                                   .cert = _pem(_cert_rom),
			                                   .key = _pem(_key_rom) });
		});

		if (!_link->usable() || _dst_port == 0 || _dst_port > 65535)
			_note(Logfwd::SEV_ERROR,
			      "forwarding disabled: ", Tls_link::fault_name(Tls_link::Fault::SETUP));

		/* accept log clients regardless of the state of the network */
		_env.parent().announce(_env.ep().manage(_root));
	}
};


void Libc::Component::construct(Libc::Env &env)
{
	/* not const: the object's signal handlers modify it after construction */
	static Log_forwarder::Main main(env); // NOLINT(misc-const-correctness)
}
