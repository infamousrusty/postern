/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * libFuzzer harness for the log forwarder's Genode-independent logic. Every
 * input is treated as untrusted log text and record metadata, and the
 * properties the forwarder relies on are checked for each one:
 *
 * - sanitising always makes progress, stays within its bounds and emits
 *   printable ASCII only, so no input can inject control characters
 * - a frame either does not fit (length 0) or is exactly as long as its
 *   RFC 5425 octet count says and consists of printable ASCII
 * - calendar conversion round-trips over the supported range
 *
 * A violated property aborts, which libFuzzer records as a crash. Built and
 * run by tool/fuzz.sh with the address and undefined-behaviour sanitisers.
 */

#include <logfwd/syslog.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

using namespace Logfwd;

static void require(bool const ok)
{
	if (!ok)
		std::abort();
}

static uint64_t take_u64(uint8_t const *data, size_t const size, size_t const offset)
{
	uint64_t value = 0;
	if (offset + sizeof(value) <= size)
		std::memcpy(&value, &data[offset], sizeof(value));
	return value;
}

template<size_t N> static void require_printable_string(char const (&s)[N], size_t const max)
{
	size_t const len = strnlen(s, N);
	require(len < N && len <= max);
	for (size_t i = 0; i < len; i++)
		require(printable(s[i]));
}

static void check_sanitise_line(View const &text)
{
	size_t pos = 0;

	/* at most one line per input byte */
	for (size_t lines = 0; pos < text.size() && lines <= text.size(); lines++) {
		Msg msg {};
		size_t const next = sanitise_line(text, pos, msg);

		require(next <= text.size());
		require_printable_string(msg, MSG_MAX);

		if (next == pos) {
			/* no progress is legitimate only at a zero byte */
			require(text.at(pos) == 0);
			break;
		}
		pos = next;
	}
}

/* a record built from the input: metadata from the first bytes, text from all */
static Record record_from(uint8_t const *data, size_t const size, View const &text)
{
	Record r {};
	r.sequence = take_u64(data, size, 0);
	r.uptime_ms = take_u64(data, size, 8);
	r.epoch_ms = take_u64(data, size, 16);
	r.synced = size > 24 && (data[24] & 1u);
	r.severity = size > 25 ? data[25] : 6;

	sanitise_app(text, r.app);
	require_printable_string(r.app, APP_MAX);
	require(r.app[0] != 0 && std::strchr(r.app, ' ') == nullptr);

	(void)sanitise_line(text, 0, r.msg);
	(void)severity_of(r.msg);
	return r;
}

/* RFC 5425: decimal octet count, one space, then exactly that many octets */
static void require_octet_counted(Frame const &buf, size_t const len)
{
	size_t count = 0;
	size_t i = 0;
	for (; i < len && buf[i] >= '0' && buf[i] <= '9'; i++)
		count = count * 10 + (size_t)(buf[i] - '0');

	require(i > 0 && i < len && buf[i] == ' ');
	require(count == len - i - 1);
}

static void check_frame(uint8_t const *data, size_t const size, View const &text)
{
	Record const r = record_from(data, size, text);

	Host const host = "endpoint-01";
	Frame buf {};
	size_t const len = frame(buf, r, size > 26 ? data[26] : 16, host);
	require(len <= FRAME_MAX);
	if (len == 0)
		return;

	require_octet_counted(buf, len);
	for (size_t k = 0; k < len; k++)
		require(printable(buf[k]));
}

static void check_civil_time(uint64_t const raw)
{
	/* 1970-01-01 to 9999-12-31T23:59:59 */
	uint64_t const seconds = raw % 253402300800ull;
	Civil const c = civil_from_epoch(seconds);

	require(c.valid() && c.second <= 59);
	require(epoch_from_civil(c) == seconds);
}

extern "C" int LLVMFuzzerTestOneInput(uint8_t const *data, size_t size)
{
	View const text(reinterpret_cast<char const *>(data), size);

	check_sanitise_line(text);
	check_frame(data, size, text);
	check_civil_time(take_u64(data, size, 16));
	return 0;
}
