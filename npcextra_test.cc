/*
 *  npcextra_test.cc - Unit tests for the extra NPC record helpers.
 *
 *  Copyright (C) 2025  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.

 */

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "npcextra_core.h"

#include <cstdlib>
#include <iostream>
#include <vector>

using namespace Npc_extra_core;

static int failures = 0;

#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

using Bytes = std::vector<uint8_t>;

// A record's fixed part: 117 bytes with the inventory flags set.
static Bytes fixed_record(unsigned iflag1, unsigned marker) {
	Bytes r(117, 0);
	r[4]   = iflag1 & 0xff;
	r[5]   = iflag1 >> 8;
	r[116] = marker;    // Last name byte, to tell records apart.
	return r;
}

static void append(Bytes& a, const Bytes& b) {
	a.insert(a.end(), b.begin(), b.end());
}

static Bytes header(int type1, int type2) {
	return {static_cast<uint8_t>(type1 & 0xff), static_cast<uint8_t>(type1 >> 8), static_cast<uint8_t>(type2 & 0xff),
			static_cast<uint8_t>(type2 >> 8)};
}

static void test_counts() {
	Counts      c;
	const Bytes h = header(256, 106);
	CHECK(read_counts(h.data(), h.size(), c));
	CHECK(c.type1 == 256 && c.type2 == 106 && c.total() == 362);
	CHECK(!read_counts(h.data(), 3, c));
	CHECK(!read_counts(nullptr, 4, c));
}

static void test_plain_records() {
	Bytes f = header(1, 2);
	for (unsigned i = 0; i < 3; ++i) {
		append(f, fixed_record(0, i + 1));
	}
	CHECK(record_size(f.data(), f.size(), 4) == 117);
	CHECK(record_pos(f.data(), f.size(), 0) == 4);
	CHECK(record_pos(f.data(), f.size(), 2) == 4 + 234);
	CHECK(record_pos(f.data(), f.size(), 3) == 4 + 351);    // Just past the last record.
	CHECK(record_pos(f.data(), f.size(), 4) == npos);
	CHECK(record_pos(f.data(), f.size(), -1) == npos);
	// A cut-off last record.
	CHECK(record_size(f.data(), f.size() - 1, 4 + 234) == 0);
	CHECK(record_pos(f.data(), f.size() - 1, 3) == npos);
}

static void test_usecode_name() {
	Bytes f = header(0, 2);
	Bytes r = fixed_record(8, 1);
	r[78]   = 5;    // Name length.
	r.insert(r.begin() + 79, 5, 'a');
	append(f, r);
	append(f, fixed_record(0, 2));
	CHECK(record_size(f.data(), f.size(), 4) == 117 + 1 + 5);
	CHECK(record_pos(f.data(), f.size(), 1) == 4 + 123);
}

static void test_inventory() {
	Bytes f = header(0, 3);
	// Record 0: a 6-byte item, a 12-byte container holding one item and
	// closed by 0, then an index id, a 10-byte item and the closing 0.
	Bytes r = fixed_record(1, 1);
	append(r, {6, 1, 2, 3, 4, 5, 6});
	append(r, {12, 1, 2, 3, 4, 1, 0, 7, 8, 9, 10, 11, 12});    // Type field (bytes 4-5) is 1.
	append(r, {6, 9, 9, 9, 9, 9, 9});                          // Inside the container.
	append(r, {0});                                            // End of the container.
	append(r, {2, 3, 0});                                      // Index id.
	append(r, {10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10});
	append(r, {1});    // End of the inventory.
	append(f, r);
	// An empty container, then an entry of a length the reader skips.
	Bytes r1 = fixed_record(1, 2);
	append(r1, {12, 1, 2, 3, 4, 0, 0, 7, 8, 9, 10, 11, 12});    // Type 0: no items follow.
	append(r1, {4, 1, 2, 3, 4});                                // Unknown length 4: skipped.
	append(r1, {0});
	append(f, r1);
	// Extended shape entry (254), scheduled usecode, then an NPC without anything.
	Bytes r2 = fixed_record(3, 3);
	append(r2, {254, 7, 1, 2, 3, 4, 5, 6, 7});    // 7 bytes: a 6-byte item with a 2-byte shape.
	append(r2, {255, 9, 2, 0, 0xaa, 0xbb});       // Special entry: type 9, 2 data bytes.
	append(r2, {0});
	append(r2, {255, 9, 1, 0, 0xcc});    // Scheduled usecode run...
	append(r2, {255, 2});                // ...and its end mark.
	append(f, r2);
	append(f, fixed_record(0, 4));
	CHECK(record_size(f.data(), f.size(), 4) == r.size());
	CHECK(record_pos(f.data(), f.size(), 1) == 4 + r.size());
	CHECK(record_size(f.data(), f.size(), 4 + r.size()) == r1.size());
	CHECK(record_size(f.data(), f.size(), 4 + r.size() + r1.size()) == r2.size());
	CHECK(record_pos(f.data(), f.size(), 3) == 4 + r.size() + r1.size() + r2.size());
	CHECK(f[record_pos(f.data(), f.size(), 3) + 116] == 4);
	// An inventory cut off before its closing byte is rejected.
	CHECK(record_size(f.data(), 4 + r.size() - 1, 4) == 0);
}

static void test_no_items_shapes() {
	// A 12-byte entry of shape 330 with a non-zero type field (a virtue
	// stone keeps its target there) is followed by no items.
	Bytes f = header(0, 2);
	Bytes r = fixed_record(1, 1);
	append(r, {12, 0, 0, 0x4a, 0x01, 0x68, 0x5b, 0, 0, 0, 0, 0, 0});    // Shape 0x14a = 330.
	append(r, {6, 1, 2, 3, 4, 5, 6});
	append(r, {1});
	append(f, r);
	append(f, fixed_record(0, 2));
	const No_items_fn stone = [](unsigned shape) {
		return shape == 330;
	};
	CHECK(record_size(f.data(), f.size(), 4, stone) == r.size());
	CHECK(record_pos(f.data(), f.size(), 1, stone) == 4 + r.size());
	// Without the filter the type field reads as items, and the data runs out.
	CHECK(record_size(f.data(), f.size(), 4) != r.size());
}

static void test_missing_count() {
	CHECK(missing_count(356, 362) == 6);
	CHECK(missing_count(362, 362) == 0);
	CHECK(missing_count(400, 362) == 0);
	CHECK(missing_count(0, 362) == 0);
	CHECK(missing_count(-1, 5) == 0);
}

int main() {
	test_counts();
	test_plain_records();
	test_usecode_name();
	test_inventory();
	test_no_items_shapes();
	test_missing_count();
	if (failures != 0) {
		std::cerr << failures << " check(s) failed\n";
		return EXIT_FAILURE;
	}
	std::cout << "npcextra_test: all checks passed\n";
	return EXIT_SUCCESS;
}
