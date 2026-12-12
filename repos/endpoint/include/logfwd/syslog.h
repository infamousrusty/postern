/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * RFC 5424 message formatting with RFC 5425 octet-counting framing, and
 * the sanitising of untrusted log text. Pure logic without Genode or libc
 * dependencies, so that it can be built, tested and fuzzed on a host.
 *
 * Frame layout:
 *
 *   MSG-LEN SP <PRI>1 TIMESTAMP HOSTNAME APP-NAME - -
 *   [timeQuality ...][meta sequenceId=".." sysUpTime=".."] MSG
 *
 * Untrusted input (component label and log text) is reduced to printable
 * ASCII before it enters a record, so it cannot inject control characters,
 * line breaks or terminal escape sequences into the receiver's logs.
 *
 * Buffers are passed as references to arrays of fixed size, so every index
 * is checked against a size the compiler knows. The one place that reads
 * through a pointer is 'View::at', which checks the index itself.
 */

#ifndef _LOGFWD__SYSLOG_H_
#define _LOGFWD__SYSLOG_H_

#include <logfwd/civil_time.h>
#include <logfwd/ring.h>

namespace Logfwd {

	enum { HOST_MAX = 63, FRAME_MAX = 512 };

	enum Severity : uint8_t { SEV_ERROR = 3, SEV_WARNING = 4, SEV_INFO = 6 };

	using Msg = char[MSG_MAX + 1];
	using App = char[APP_MAX + 1];
	using Host = char[HOST_MAX + 1];
	using Frame = char[FRAME_MAX];

	/* read-only view of 'size' bytes of foreign memory, bounds-checked */
	class View
	{
	private:
		char const *_start;
		size_t _size;

	public:
		View(char const *start, size_t size)
		: _start(start),
		  _size(start ? size : 0)
		{}

		size_t size() const { return _size; }

		/* byte at 'index', or 0 beyond the end */
		char at(size_t const index) const
		{
			if (index >= _size)
				return 0;

			/* the only pointer-indexed read; the index was checked above */
			return _start[index]; // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
		}
	};

	/* bounded text sink that records overflow instead of writing past the end */
	template<size_t CAPACITY> class Out
	{
	private:
		char (&_buf)[CAPACITY];
		size_t _len = 0;
		bool _overflow = false;

	public:
		explicit Out(char (&buf)[CAPACITY])
		: _buf(buf)
		{}

		Out(Out const &) = delete;
		Out &operator=(Out const &) = delete;

		void ch(char const c)
		{
			if (_len >= CAPACITY) {
				_overflow = true;
				return;
			}
			_buf[_len++] = c;
		}

		/* append a null-terminated string held in an array */
		template<size_t N> void str(char const (&s)[N])
		{
			for (size_t i = 0; i < N && s[i] != 0; i++)
				ch(s[i]);
		}

		/* append a decimal number, left-padded with zeros to 'width' */
		void num(uint64_t value, unsigned const width = 1)
		{
			char digits[20] {};
			unsigned count = 0;

			for (; count < sizeof(digits) && (value > 0 || count == 0); count++) {
				digits[count] = (char)('0' + value % 10);
				value /= 10;
			}
			for (unsigned i = count; i < width && i < sizeof(digits); i++)
				ch('0');
			for (unsigned i = count; i > 0; i--)
				ch(digits[i - 1]);
		}

		size_t len() const { return _len; }
		bool overflow() const { return _overflow; }
	};

	static inline bool printable(char const c)
	{
		return c >= 32 && c <= 126;
	}

	/* recogniser for ANSI escape sequences (ESC, optionally "[" ... final) */
	class Escape_filter
	{
	private:
		enum State { TEXT, ESC, CSI } _state = TEXT;

	public:
		/* true if 'c' belongs to an escape sequence and must be dropped */
		bool consumes(char const c)
		{
			if (_state == ESC) {
				_state = (c == '[') ? CSI : TEXT;
				return true;
			}
			if (_state == CSI) {
				if (c >= 0x40 && c <= 0x7e)
					_state = TEXT;
				return true;
			}
			if (c == 27) {
				_state = ESC;
				return true;
			}
			return false;
		}
	};

	/*
	 * Copy one line of untrusted text, starting at 'from', into 'dst',
	 * dropping ANSI escape sequences and replacing every other byte outside
	 * printable ASCII by '?'. Stops at a line break, a zero byte or the end
	 * of 'src'. Returns the position after the line, past its line break.
	 */
	static inline size_t sanitise_line(View const &src, size_t const from, Msg &dst)
	{
		Escape_filter escape;
		size_t out = 0;
		size_t pos = from;

		for (; pos < src.size() && src.at(pos) != 0; pos++) {
			char const c = src.at(pos);

			if (c == '\n') {
				pos++;
				break;
			}
			if (escape.consumes(c))
				continue;

			if (out < MSG_MAX)
				dst[out++] = printable(c) ? c : '?';
		}
		dst[out] = 0;
		return pos;
	}

	/*
	 * Copy a session label into an RFC 5424 APP-NAME: printable ASCII
	 * without spaces, anything else becomes '_'.
	 */
	static inline void sanitise_app(View const &src, App &dst)
	{
		size_t out = 0;

		for (size_t i = 0; out < APP_MAX && src.at(i) != 0; i++) {
			char const c = src.at(i);
			dst[out++] = (printable(c) && c != ' ') ? c : '_';
		}
		if (out == 0)
			dst[out++] = '-';
		dst[out] = 0;
	}

	template<size_t N> static inline bool starts_with(Msg const &s, char const (&prefix)[N])
	{
		static_assert(N <= MSG_MAX, "prefix longer than a message");

		for (size_t i = 0; i < N && prefix[i] != 0; i++)
			if (s[i] != prefix[i])
				return false;
		return true;
	}

	/* Genode marks its error and warning lines with a fixed prefix */
	static inline Severity severity_of(Msg const &msg)
	{
		if (starts_with(msg, "Error: "))
			return SEV_ERROR;
		if (starts_with(msg, "Warning: "))
			return SEV_WARNING;
		return SEV_INFO;
	}

	template<size_t N> static inline void timestamp(Out<N> &out, Record const &r)
	{
		if (!r.synced) {
			out.ch('-');
			return;
		}

		Civil const c = civil_from_epoch(r.epoch_ms / 1000);

		out.num(c.year, 4);
		out.ch('-');
		out.num(c.month, 2);
		out.ch('-');
		out.num(c.day, 2);
		out.ch('T');
		out.num(c.hour, 2);
		out.ch(':');
		out.num(c.minute, 2);
		out.ch(':');
		out.num(c.second, 2);
		out.ch('.');
		out.num(r.epoch_ms % 1000, 3);
		out.ch('Z');
	}

	/* the syslog message without framing */
	template<size_t N>
	static inline void message(Out<N> &out, Record const &r, unsigned facility,
	                           Host const &hostname)
	{
		out.ch('<');
		out.num(((uint64_t)facility & 31u) * 8u + (r.severity & 7u));
		out.str(">1 ");
		timestamp(out, r);
		out.ch(' ');
		out.str(hostname);
		out.ch(' ');
		out.str(r.app);
		out.str(" - - [timeQuality tzKnown=\"1\" isSynced=\"");
		out.ch(r.synced ? '1' : '0');
		out.str("\"][meta sequenceId=\"");
		out.num(r.sequence % 2147483647u + 1); /* 1..2^31-1, RFC 5424 7.3.1 */
		out.str("\" sysUpTime=\"");
		out.num((r.uptime_ms / 10) & 0xffffffffu); /* 1/100 s, RFC 5424 7.3.2 */
		out.str("\"] ");
		out.str(r.msg);
	}

	/*
	 * Write one framed message into 'frame_buf'.
	 * Returns the frame length, or 0 if it did not fit.
	 */
	static inline size_t frame(Frame &frame_buf, Record const &r, unsigned facility,
	                           Host const &hostname)
	{
		Frame body {};
		Out<FRAME_MAX> body_out(body);
		message(body_out, r, facility, hostname);

		Out<FRAME_MAX> out(frame_buf);
		out.num(body_out.len());
		out.ch(' ');
		for (size_t i = 0; i < body_out.len() && i < FRAME_MAX; i++)
			out.ch(body[i]);

		return (body_out.overflow() || out.overflow()) ? 0 : out.len();
	}
}

#endif /* _LOGFWD__SYSLOG_H_ */
