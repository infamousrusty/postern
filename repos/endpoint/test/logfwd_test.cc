/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Host-side unit tests for the log forwarder's Genode-independent logic:
 * calendar conversion, ring buffer, sanitising and RFC 5424/5425 framing.
 * Built and run by tool/host-test.sh with the address and undefined-
 * behaviour sanitisers.
 */

#include <logfwd/syslog.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

using namespace Logfwd;

static int failures = 0;

static void check(bool const ok, char const *what)
{
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

static std::string framed(Record const &r)
{
	char buf[FRAME_MAX];
	size_t const len = frame(buf, r, 16, "endpoint-01");
	return std::string(buf, len);
}

static Record record(char const *app, char const *raw)
{
	Record r {};
	r.sequence = 41;
	r.uptime_ms = 12345;
	sanitise_app(app, r.app);
	sanitise_line(raw, std::strlen(raw), r.msg);
	r.severity = severity_of(r.msg);
	return r;
}

/* compare against the C library over the whole supported range */
static void test_civil_time()
{
	int mismatches = 0;
	for (uint64_t t = 0; t < 253402300799ull; t += 86399ull * 37 + 12345) {
		Civil const c = civil_from_epoch(t);
		time_t const tt = (time_t)t;
		struct tm tm
		{};
		gmtime_r(&tt, &tm);
		bool const same = c.year == (unsigned)tm.tm_year + 1900 &&
		                  c.month == (unsigned)tm.tm_mon + 1 && c.day == (unsigned)tm.tm_mday &&
		                  c.hour == (unsigned)tm.tm_hour && c.minute == (unsigned)tm.tm_min &&
		                  c.second == (unsigned)tm.tm_sec;
		if (!same || !c.valid() || epoch_from_civil(c) != t)
			mismatches++;
	}
	check(mismatches == 0, "calendar conversion agrees with gmtime");
	check(!Civil { 1969, 12, 31, 0, 0, 0 }.valid(), "year before 1970 rejected");
	check(!Civil { 2026, 13, 1, 0, 0, 0 }.valid(), "month 13 rejected");
	check(!Civil { 2026, 1, 1, 24, 0, 0 }.valid(), "hour 24 rejected");
}

static void test_ring()
{
	Ring<4> ring;
	check(ring.empty() && ring.dropped() == 0, "new ring is empty");

	for (unsigned i = 0; i < 7; i++) {
		Record r {};
		r.sequence = i;
		ring.push(r);
	}
	check(ring.used() == 4 && ring.dropped() == 3, "overflow drops the oldest and counts");
	check(ring.oldest().sequence == 3, "oldest record after overflow");

	ring.pop_if(99);
	check(ring.used() == 4, "pop with a stale sequence number is ignored");
	ring.pop_if(3);
	check(ring.used() == 3 && ring.oldest().sequence == 4, "pop removes the oldest");

	ring.clear_dropped(2);
	check(ring.dropped() == 1, "reported drops are subtracted");
	ring.clear_dropped(5);
	check(ring.dropped() == 0, "drop counter does not underflow");

	Ring<8> limited;
	limited.limit(2);
	for (unsigned i = 0; i < 3; i++)
		limited.push(Record {});
	check(limited.used() == 2 && limited.dropped() == 1, "limit below capacity is honoured");
	limited.limit(0);
	check(limited.limit() == 1, "limit is clamped to at least one");
}

static void test_sanitise()
{
	char msg[MSG_MAX + 1];

	char const raw[] = "\033[31mError: disk \x01\xff on fire\033[0m\nsecond";
	size_t const used = sanitise_line(raw, sizeof(raw) - 1, msg);
	check(std::strcmp(msg, "Error: disk ?? on fire") == 0,
	      "escapes stripped, control bytes replaced");
	check(std::strcmp(raw + used, "second") == 0, "stops after the line break");
	check(severity_of(msg) == SEV_ERROR, "error prefix gives error severity");
	check(severity_of("Warning: x") == SEV_WARNING, "warning prefix gives warning severity");
	check(severity_of("Errors: none") == SEV_INFO, "other text is informational");

	std::string const big(1000, 'x');
	check(sanitise_line(big.c_str(), big.size(), msg) == big.size(), "long line consumed whole");
	check(std::strlen(msg) == MSG_MAX, "long line truncated to the maximum");

	char const unterminated[] = { 'a', 'b', 'c' };
	sanitise_line(unterminated, sizeof(unterminated), msg);
	check(std::strcmp(msg, "abc") == 0, "length bound respected without terminator");

	char app[APP_MAX + 1];
	sanitise_app("init -> foo\nbar", app);
	check(std::strcmp(app, "init_->_foo_bar") == 0, "label becomes a valid APP-NAME");
	sanitise_app("", app);
	check(std::strcmp(app, "-") == 0, "empty label becomes the nil value");
	sanitise_app(std::string(200, 'a').c_str(), app);
	check(std::strlen(app) == APP_MAX, "label truncated to 48 characters");
}

static void test_frame()
{
	Record r = record("chatter", "Warning: hello");
	check(framed(r) ==
	          "125 <132>1 - endpoint-01 chatter - - [timeQuality tzKnown=\"1\" isSynced=\"0\"]"
	          "[meta sequenceId=\"42\" sysUpTime=\"1234\"] Warning: hello",
	      "unsynchronised frame");

	r.synced = true;
	r.epoch_ms = 1797097207123ull;
	std::string const f = framed(r);
	check(f.find(" <132>1 2026-12-12T17:40:07.123Z endpoint-01 chatter ") != std::string::npos,
	      "synchronised timestamp");
	check(f.find("isSynced=\"1\"") != std::string::npos, "synchronised flag");

	/* the octet count must equal the length of what follows the space */
	size_t const space = f.find(' ');
	check(std::stoul(f.substr(0, space)) == f.size() - space - 1,
	      "octet count matches the message");

	/* a forged message stays inside MSG, behind our own header */
	Record const forged = record("chatter", "<0>1 2000-01-01T00:00:00Z evil kernel - - - x");
	check(framed(forged).find(" <134>1 - endpoint-01 chatter ") != std::string::npos,
	      "forged header cannot replace the real one");

	/* worst case: every field at its maximum still fits */
	Record big {};
	big.sequence = ~0ull;
	big.uptime_ms = ~0ull;
	big.epoch_ms = 253402300799999ull;
	big.synced = true;
	std::memset(big.app, 'a', APP_MAX);
	std::memset(big.msg, 'm', MSG_MAX);
	char host[HOST_MAX + 1] {};
	std::memset(host, 'h', HOST_MAX);
	char buf[FRAME_MAX];
	size_t const len = frame(buf, big, 23, host);
	check(len > 0 && len <= FRAME_MAX, "largest possible frame fits the buffer");
}

int main()
{
	test_civil_time();
	test_ring();
	test_sanitise();
	test_frame();

	if (failures > 0) {
		std::printf("%d host test(s) failed\n", failures);
		return 1;
	}
	std::printf("Host tests passed\n");
	return 0;
}
