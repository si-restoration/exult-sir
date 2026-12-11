/*
 *  Sleep_time_test.cc - Unit test for the sleep time-lapse maths (sleep_time_core).
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "sleep_time_core.h"

#include <cstdio>
#include <initializer_list>

using namespace Sleep_time_core;

static int failures = 0;

#define CHECK(cond)                                                     \
	do {                                                                \
		if (!(cond)) {                                                  \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                 \
		}                                                               \
	} while (0)

// A copy of the stock expression in Game_clock::increment (gameclk.cc).
static int Stock_round(int num_minutes) {
	num_minutes += 7;
	num_minutes -= num_minutes % 15;
	return num_minutes;
}

// The stock clock after Game_clock::increment(minutes), as total minutes.
static long Stock_end(long start_total, int minutes) {
	return start_total + Stock_round(minutes);
}

int main() {
	for (int m = 0; m <= 2000; ++m) {
		CHECK(Round_minutes(m) == Stock_round(m));
		CHECK(Round_minutes(Round_minutes(m)) == Round_minutes(m));    // Banking rounded sums is safe.
	}

	CHECK(Clamp_seconds(0) == 3);
	CHECK(Clamp_seconds(10) == 10);
	CHECK(Clamp_seconds(1000) == 60);

	CHECK(Lapse_ms(480, 10) == 10000);
	CHECK(Lapse_ms(15, 10) == 3000);    // The floor.
	CHECK(Lapse_ms(0, 10) == 3000);
	CHECK(Lapse_ms(480, 3) == 3000);
	CHECK(Lapse_ms(480, 1) == 3000);       // Clamped to 3 seconds first.
	CHECK(Lapse_ms(480, 600) == 60000);    // Clamped to 60 seconds.
	CHECK(Lapse_ms(960, 10) == 20000);

	CHECK(Ease(0.0) == 0.0);
	CHECK(Ease(1.0) == 1.0);
	CHECK(Ease(-3.0) == 0.0);
	CHECK(Ease(3.0) == 1.0);
	CHECK(Ease(0.5) > 0.499 && Ease(0.5) < 0.501);
	double prev = 0.0;
	for (int i = 0; i <= 1000; ++i) {
		const double e = Ease(i / 1000.0);
		CHECK(e >= prev);
		prev = e;
	}
	CHECK(Ease(0.1) < 0.1);    // Slow start.
	CHECK(Ease(0.9) > 0.9);    // Slow end.

	CHECK(Hurry_ease(0.4, 0, 800) == 0.4);
	CHECK(Hurry_ease(0.4, 800, 800) == 1.0);
	CHECK(Hurry_ease(0.4, 5000, 800) == 1.0);
	CHECK(Hurry_ease(0.4, 100, 0) == 1.0);
	prev = 0.4;
	for (int ms = 0; ms <= 800; ms += 10) {
		const double e = Hurry_ease(0.4, ms, 800);
		CHECK(e >= prev);
		prev = e;
	}

	CHECK(Ticks_at(0.0, 12000) == 0);
	CHECK(Ticks_at(1.0, 12000) == 12000);
	CHECK(Ticks_at(0.5, 12000) == 6000);

	// At ease 1 the view time is the time the stock clock ends on, for every
	// start minute of two days (so the day wrap past midnight is covered).
	for (long start = 0; start < 2 * 1440; start += 7) {
		for (int request : {0, 1, 8, 14, 15, 100, 300, 480, 600, 900}) {
			const int  rounded = Round_minutes(request);
			const long stock   = Stock_end(start, request);
			int        hour    = -1;
			int        minute  = -1;
			int        ticks   = -1;
			View_time(start, rounded, 1.0, hour, minute, ticks);
			CHECK(hour == (stock / 60) % 24);
			CHECK(minute == stock % 60);
			CHECK(ticks == 0);
			View_time(start, rounded, 0.0, hour, minute, ticks);
			CHECK(hour == (start / 60) % 24);
			CHECK(minute == start % 60);
			CHECK(ticks == 0);
		}
	}

	// Past midnight: 22:00 plus 8 hours is 06:00.
	{
		int hour   = 0;
		int minute = 0;
		int ticks  = 0;
		View_time(22 * 60, 480, 1.0, hour, minute, ticks);
		CHECK(hour == 6 && minute == 0 && ticks == 0);
		View_time(22 * 60, 480, 0.5, hour, minute, ticks);
		CHECK(hour == 2 && minute == 0 && ticks == 0);
	}

	// View time never runs backwards as the ease rises.
	{
		long last = -1;
		for (int i = 0; i <= 2000; ++i) {
			int hour   = 0;
			int minute = 0;
			int ticks  = 0;
			View_time(100, 480, Ease(i / 2000.0), hour, minute, ticks);
			const long v = (hour * 60L + minute) * ticks_per_minute + ticks;
			CHECK(v >= last);
			last = v;
		}
	}

	if (failures != 0) {
		std::printf("sleep_time_test: %d failures\n", failures);
		return 1;
	}
	std::printf("sleep_time_test: 0 failures\n");
	return 0;
}
