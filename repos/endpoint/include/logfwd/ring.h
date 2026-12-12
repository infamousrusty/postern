/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Fixed-capacity ring buffer of log records. When full, the oldest record
 * is overwritten and counted as dropped. No dynamic memory. Pure logic
 * without Genode or libc dependencies.
 */

#ifndef _LOGFWD__RING_H_
#define _LOGFWD__RING_H_

#include <stddef.h>
#include <stdint.h>

namespace Logfwd {

	enum { APP_MAX = 48, MSG_MAX = 232 };

	struct Record
	{
		uint64_t sequence = 0; /* position in the stream of all lines */
		uint64_t uptime_ms = 0; /* time since boot when logged */
		uint64_t epoch_ms = 0; /* UTC time, valid only if 'synced' */
		bool synced = false; /* clock was set when logged */
		uint8_t severity = 6; /* RFC 5424 severity */
		char app[APP_MAX + 1] {};
		char msg[MSG_MAX + 1] {};
	};

	template<unsigned CAPACITY> class Ring;
}


template<unsigned CAPACITY> class Logfwd::Ring
{
private:
	Record _records[CAPACITY] {};
	unsigned _first = 0; /* index of the oldest record */
	unsigned _used = 0;
	unsigned _limit = CAPACITY;
	uint64_t _dropped = 0;

public:
	/* use only the first 'limit' slots, clamped to 1..CAPACITY */
	void limit(unsigned const limit)
	{
		_limit = limit < 1 ? 1 : (limit > CAPACITY ? CAPACITY : limit);
	}

	unsigned limit() const { return _limit; }
	bool empty() const { return _used == 0; }
	unsigned used() const { return _used; }

	/* number of records overwritten since the last 'clear_dropped' */
	uint64_t dropped() const { return _dropped; }

	void clear_dropped(uint64_t const reported)
	{
		_dropped = reported > _dropped ? 0 : _dropped - reported;
	}

	/* append a record, overwriting the oldest one when full */
	void push(Record const &record)
	{
		if (_used == _limit) {
			_first = (_first + 1) % _limit;
			_used--;
			_dropped++;
		}
		_records[(_first + _used) % _limit] = record;
		_used++;
	}

	/* oldest record; only valid if not empty */
	Record const &oldest() const { return _records[_first]; }

	/* remove the oldest record if its sequence number still matches */
	void pop_if(uint64_t const sequence)
	{
		if (_used == 0 || _records[_first].sequence != sequence)
			return;

		_first = (_first + 1) % _limit;
		_used--;
	}
};

#endif /* _LOGFWD__RING_H_ */
