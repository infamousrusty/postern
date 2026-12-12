/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Conversion between UTC calendar time and seconds since 1970-01-01.
 * Pure logic without Genode or libc dependencies, so that it can be built
 * and tested on a development host.
 *
 * The day-count arithmetic follows H. Hinnant, "chrono-Compatible Low-Level
 * Date Algorithms" (days_from_civil, civil_from_days), restricted here to
 * the years 1970 to 9999.
 */

#ifndef _LOGFWD__CIVIL_TIME_H_
#define _LOGFWD__CIVIL_TIME_H_

#include <stdint.h>

namespace Logfwd {

	struct Civil
	{
		unsigned year, month, day, hour, minute, second;

		bool valid() const
		{
			return year >= 1970 && year <= 9999 && month >= 1 && month <= 12 && day >= 1 &&
			       day <= 31 && hour <= 23 && minute <= 59 && second <= 60;
		}
	};

	/* seconds since the epoch for a valid UTC calendar time */
	static inline uint64_t epoch_from_civil(Civil const &c)
	{
		uint64_t const y = c.month <= 2 ? c.year - 1u : c.year;
		uint64_t const era = y / 400;
		uint64_t const yoe = y - era * 400;
		uint64_t const mp = (c.month + 9u) % 12u; /* March = 0 */
		uint64_t const doy = (153 * mp + 2) / 5 + c.day - 1;
		uint64_t const doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

		/* 719468 days lie between 0000-03-01 and 1970-01-01 */
		uint64_t const days = era * 146097 + doe - 719468;

		return days * 86400 + (uint64_t)c.hour * 3600 + (uint64_t)c.minute * 60 + c.second;
	}

	/* UTC calendar time for seconds since the epoch */
	static inline Civil civil_from_epoch(uint64_t const seconds)
	{
		uint64_t const days = seconds / 86400;
		uint64_t const rem = seconds % 86400;

		uint64_t const z = days + 719468;
		uint64_t const era = z / 146097;
		uint64_t const doe = z - era * 146097;
		uint64_t const yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
		uint64_t const doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
		uint64_t const mp = (5 * doy + 2) / 153;
		uint64_t const m = mp < 10 ? mp + 3 : mp - 9;
		uint64_t const y = yoe + era * 400 + (m <= 2 ? 1 : 0);

		return Civil { .year = (unsigned)y,
			           .month = (unsigned)m,
			           .day = (unsigned)(doy - (153 * mp + 2) / 5 + 1),
			           .hour = (unsigned)(rem / 3600),
			           .minute = (unsigned)((rem % 3600) / 60),
			           .second = (unsigned)(rem % 60) };
	}
}

#endif /* _LOGFWD__CIVIL_TIME_H_ */
