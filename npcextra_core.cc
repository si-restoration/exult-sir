/*
 *  npcextra_core.cc - Pure helpers for reading extra NPC records (no game state, no files).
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

namespace Npc_extra_core {
	// Layout of an Exult npc.dat record (see Actor::read in actorio.cc).
	constexpr size_t   header_len     = 4;      // Two 16-bit counts.
	constexpr size_t   fixed_len      = 117;    // Bytes up to and including the name.
	constexpr size_t   iflag1_offset  = 4;      // 16-bit inventory flags.
	constexpr size_t   usename_offset = 78;     // Length byte of a usecode function name.
	constexpr unsigned has_contents   = 1;      // iflag1 bits.
	constexpr unsigned has_sched_uc   = 2;
	constexpr unsigned has_usename    = 8;
	// Inventory entries (see Game_map::read_ireg_objects in gamemap.cc).
	constexpr unsigned ireg_index_id  = 2;      // Followed by a 16-bit id.
	constexpr unsigned ireg_special   = 255;    // Followed by type, 16-bit length, data.
	constexpr unsigned ireg_extended  = 254;
	constexpr unsigned ireg_extended2 = 253;
	constexpr int      max_depth      = 16;    // Containers inside containers.

	namespace {
		unsigned get2(const uint8_t* p) {
			return p[0] | (static_cast<unsigned>(p[1]) << 8);
		}

		bool known_entry_len(unsigned n) {
			return n == 6 || n == 10 || n == 12 || n == 13 || n == 14 || n == 18;
		}

		// Skips a list of inventory entries that ends with a 0 or 1 byte.
		bool skip_entries(const uint8_t* data, size_t len, size_t& pos, int depth, const No_items_fn& no_items) {
			if (depth > max_depth) {
				return false;
			}
			while (true) {
				if (pos >= len) {
					return false;
				}
				unsigned entlen = data[pos++];
				if (entlen <= 1) {
					return true;
				}
				if (entlen == ireg_index_id) {
					pos += 2;
					continue;
				}
				if (entlen == ireg_special) {
					if (pos + 3 > len) {
						return false;
					}
					pos += 3 + get2(data + pos + 1);
					continue;
				}
				unsigned extended = 0;
				if (entlen == ireg_extended || entlen == ireg_extended2) {
					extended = entlen == ireg_extended ? 1 : 0;
					if (pos >= len) {
						return false;
					}
					entlen = data[pos++];
				}
				if (pos + entlen > len) {
					return false;
				}
				const size_t   entry   = pos;
				const unsigned testlen = entlen - extended;
				pos += entlen;
				if (!known_entry_len(testlen)) {
					continue;    // The reader skips these entries too.
				}
				// Containers and bodies (12 and 13 bytes) hold items when
				// their 16-bit type field is not 0.
				if (testlen == 12 || testlen == 13) {
					if (get2(data + entry + extended + 4) == 0) {
						continue;
					}
					const unsigned shape = data[entry + 2] + 256U * (extended ? data[entry + 3] : (data[entry + 3] & 3U));
					if (no_items && no_items(shape)) {
						continue;
					}
					if (!skip_entries(data, len, pos, depth + 1, no_items)) {
						return false;
					}
				}
			}
		}
	}    // namespace

	bool read_counts(const uint8_t* data, size_t len, Counts& counts) {
		if (data == nullptr || len < header_len) {
			return false;
		}
		counts.type1 = static_cast<int>(get2(data));
		counts.type2 = static_cast<int>(get2(data + 2));
		return true;
	}

	size_t record_size(const uint8_t* data, size_t len, size_t pos, const No_items_fn& no_items) {
		if (data == nullptr || pos > len || len - pos < fixed_len) {
			return 0;
		}
		const unsigned iflag1 = get2(data + pos + iflag1_offset);
		size_t         p      = pos + fixed_len;
		if (iflag1 & has_usename) {
			p += 1 + data[pos + usename_offset];
			if (p > len) {
				return 0;
			}
		}
		if ((iflag1 & has_contents) && !skip_entries(data, len, p, 0, no_items)) {
			return 0;
		}
		if (iflag1 & has_sched_uc) {
			// A run of special entries ending with 255, 2.
			while (true) {
				if (p >= len || data[p] != ireg_special) {
					break;
				}
				++p;
				if (p >= len) {
					return 0;
				}
				if (data[p] == 2) {
					++p;
					break;
				}
				if (p + 3 > len) {
					return 0;
				}
				p += 3 + get2(data + p + 1);
			}
		}
		if (p > len) {
			return 0;
		}
		return p - pos;
	}

	size_t record_pos(const uint8_t* data, size_t len, int index, const No_items_fn& no_items) {
		if (index < 0) {
			return npos;
		}
		size_t pos = header_len;
		for (int i = 0; i < index; ++i) {
			const size_t sz = record_size(data, len, pos, no_items);
			if (sz == 0) {
				return npos;
			}
			pos += sz;
		}
		return pos <= len ? pos : npos;
	}

	int missing_count(int save_total, int init_total) {
		if (save_total <= 0 || init_total <= save_total) {
			return 0;
		}
		return init_total - save_total;
	}
}    // namespace Npc_extra_core
