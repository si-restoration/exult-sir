/*
Copyright (C) 2026 The Exult Team
This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/
/*
 *  Unit test for the valuables purse's data file and decision rule (make check).
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Valuables_purse.h"

#include <cstdio>

namespace {
	int passed = 0;
	int failed = 0;

	void check(bool ok, const char* what) {
		if (ok) {
			passed++;
		} else {
			failed++;
			std::printf("FAIL %s\n", what);
		}
	}

	Valuables_purse::Candidate good() {
		Valuables_purse::Candidate c;
		c.enabled   = true;
		c.member_ok = true;
		c.accepted  = true;
		c.has_purse = true;
		return c;
	}
}    // namespace

int main() {
	using namespace Valuables_purse;
	// A good file.
	{
		const Config cfg = parse("# a purse\n%%section purse\n:0x3F6/*   # the purse\n:900/2\n%%endsection\n"
								 "%%section accept\n:Valuables\n:Keys\n%%endsection\n");
		check(cfg.enabled(), "good file enabled");
		check(cfg.purses.size() == 2, "two purse rows");
		check(cfg.is_purse(0x3F6, 0) && cfg.is_purse(0x3F6, 7), "* frame matches every frame");
		check(cfg.is_purse(900, 2) && !cfg.is_purse(900, 1), "frame row matches only its frame");
		check(!cfg.is_purse(901, 0), "other shape is not a purse");
		check(cfg.accepts("valuables") && cfg.accepts("keys") && !cfg.accepts("weapons"), "accept list, lower cased");
	}
	// No accept section: valuables.
	{
		const Config cfg = parse("%%section purse\n:100\n%%endsection\n");
		check(cfg.enabled() && cfg.is_purse(100, 5), "frame omitted means every frame");
		check(cfg.accepts("valuables") && cfg.accept.size() == 1, "missing accept defaults to valuables");
	}
	// Empty and garbage text.
	check(!parse("").enabled(), "empty text is off");
	check(!parse("hello\n:5/*\n%%section purse\n:zz/*\n:-3\n:70000\n%%endsection\n").enabled(), "garbage is off");
	check(!parse("%%section accept\n:valuables\n%%endsection\n").enabled(), "accept alone is off");
	// The decision.
	check(should_store(good()), "plain valuable is stored");
	{
		Candidate c = good();
		c.enabled   = false;
		check(!should_store(c), "no file: not stored");
		c          = good();
		c.is_actor = true;
		check(!should_store(c), "an actor is not stored");
		c              = good();
		c.is_container = true;
		check(!should_store(c), "a container is not stored");
		c          = good();
		c.is_purse = true;
		check(!should_store(c), "the purse itself is not stored");
		c           = good();
		c.has_purse = false;
		check(!should_store(c), "no purse in the party: not stored");
		c          = good();
		c.accepted = false;
		check(!should_store(c), "non-valuable is not stored");
		c           = good();
		c.member_ok = false;
		check(!should_store(c), "not a party member: not stored");
	}
	std::printf("valuables_purse_test: %d passed, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
