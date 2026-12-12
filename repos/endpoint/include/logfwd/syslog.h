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
 */

#ifndef _LOGFWD__SYSLOG_H_
#define _LOGFWD__SYSLOG_H_

#include <logfwd/civil_time.h>
#include <logfwd/ring.h>

namespace Logfwd {

	enum { HOST_MAX = 63, FRAME_MAX = 512 };

	enum Severity : uint8_t { SEV_ERROR = 3, SEV_WARNING = 4, SEV_INFO = 6 };

	/* bounded text sink that records overflow instead of writing past the end */
	class Out
	{
	private:
		char *_buf;
		size_t _capacity;
		size_t _len = 0;
		bool _overflow = false;

	public:
		Out(char *buf, size_t capacity)
		: _buf(buf),
		  _capacity(capacity)
		{}

		Out(Out const &) = delete;
		Out &operator=(Out const &) = delete;

		void ch(char const c)
		{
			if (_len >= _capacity) {
				_overflow = true;
				return;
			}
			_buf[_len++] = c;
		}

		/* append a null-terminated string of at most 'max' characters */
		void str(char const *s, size_t const max)
		{
			for (size_t i = 0; i < max && s[i] != 0; i++)
				ch(s[i]);
		}

		/* append a decimal number, left-padded with zeros to 'width' */
		void num(uint64_t value, unsigned const width = 1)
		{
			char digits[20];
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
	 * Copy one line of untrusted text into 'dst' (capacity MSG_MAX + 1),
	 * dropping ANSI escape sequences and replacing every other byte outside
	 * printable ASCII by '?'. Stops at a line break or the end of 'src'.
	 * Returns the number of source bytes consumed, including the line break.
	 */
	static inline size_t sanitise_line(char const *src, size_t const src_len, char *dst)
	{
		Escape_filter escape;
		size_t out = 0, i = 0;

		for (; i < src_len && src[i] != 0; i++) {
			char const c = src[i];

			if (c == '\n') {
				i++;
				break;
			}
			if (escape.consumes(c))
				continue;

			if (out < MSG_MAX)
				dst[out++] = printable(c) ? c : '?';
		}
		dst[out] = 0;
		return i;
	}

	/*
	 * Copy a session label into an RFC 5424 APP-NAME (capacity APP_MAX + 1):
	 * printable ASCII without spaces, anything else becomes '_'.
	 */
	static inline void sanitise_app(char const *src, char *dst)
	{
		size_t out = 0;

		for (size_t i = 0; out < APP_MAX && src[i] != 0; i++) {
			char const c = src[i];
			dst[out++] = (printable(c) && c != ' ') ? c : '_';
		}
		if (out == 0)
			dst[out++] = '-';
		dst[out] = 0;
	}

	static inline bool starts_with(char const *s, char const *prefix)
	{
		for (size_t i = 0; i < MSG_MAX && prefix[i] != 0; i++)
			if (s[i] != prefix[i])
				return false;
		return true;
	}

	/* Genode marks its error and warning lines with a fixed prefix */
	static inline Severity severity_of(char const *msg)
	{
		if (starts_with(msg, "Error: "))
			return SEV_ERROR;
		if (starts_with(msg, "Warning: "))
			return SEV_WARNING;
		return SEV_INFO;
	}

	static inline void timestamp(Out &out, Record const &r)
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
	static inline void message(Out &out, Record const &r, unsigned facility, char const *hostname)
	{
		out.ch('<');
		out.num((facility & 31u) * 8u + (r.severity & 7u));
		out.str(">1 ", 3);
		timestamp(out, r);
		out.ch(' ');
		out.str(hostname, HOST_MAX);
		out.ch(' ');
		out.str(r.app, APP_MAX);
		out.str(" - - [timeQuality tzKnown=\"1\" isSynced=\"", 64);
		out.ch(r.synced ? '1' : '0');
		out.str("\"][meta sequenceId=\"", 32);
		out.num(r.sequence % 2147483647u + 1); /* 1..2^31-1, RFC 5424 7.3.1 */
		out.str("\" sysUpTime=\"", 16);
		out.num((r.uptime_ms / 10) & 0xffffffffu); /* 1/100 s, RFC 5424 7.3.2 */
		out.str("\"] ", 3);
		out.str(r.msg, MSG_MAX);
	}

	/*
	 * Write one framed message into 'frame' (capacity FRAME_MAX).
	 * Returns the frame length, or 0 if it did not fit.
	 */
	static inline size_t frame(char *frame_buf, Record const &r, unsigned facility,
	                           char const *hostname)
	{
		char body[FRAME_MAX];
		Out body_out(body, sizeof(body));
		message(body_out, r, facility, hostname);

		Out out(frame_buf, FRAME_MAX);
		out.num(body_out.len());
		out.ch(' ');
		for (size_t i = 0; i < body_out.len(); i++)
			out.ch(body[i]);

		return (body_out.overflow() || out.overflow()) ? 0 : out.len();
	}
}

#endif /* _LOGFWD__SYSLOG_H_ */
