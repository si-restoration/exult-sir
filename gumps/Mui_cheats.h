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
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/

#ifndef MUI_CHEATS_H
#define MUI_CHEATS_H

#include "Mui_window.h"
#include "cheat_screen.h"
#include "gamedoctor.h"

#include <functional>
#include <string>
#include <vector>

class Actor;

/*
 *  The themed cheat window, shown instead of the text-mode cheat screen
 *  when a themed menu style is selected. A tree in a sidebar groups the
 *  sections by purpose: Party & travel (Player, NPCs, Teleport), World
 *  (World & time, Map editor), Scripts & flags (Global flags, Usecode) and
 *  Troubleshooting (the game doctor sections). Only the warning banner is
 *  in the cheat red. The
 *  controls call the same engine functions as the cheat screen. The deep
 *  text-mode tools (NPC tool, usecode menu, more teleport options, global
 *  flag editor and the whole cheat screen) open from here through
 *  CheatScreen::run_menu_screen() and return to this window.
 *  The game doctor sections follow (Named flags, NPC browser, Item finder,
 *  Check-up, Safety & report; gumps/Mui_cheats_doctor.cc); they also open
 *  through Mui::open_doctor() in the classic menu style.
 */
class Mui_cheat_window : public Mui_window {
public:
	Mui_cheat_window();
	~Mui_cheat_window() override;

	// Show the section with this key (e.g. "doctor_checkup") first.
	void select_section(const std::string& key);
	// The NPC's name as the NPC lists show it: its own stored name, then " (unused)" for a free NPC slot
	// (the game's own "unused" flag). Nameless NPCs show their shape name.
	static std::string npc_list_name(const Actor* a);

protected:
	void                        build(Mui_box& body) override;
	std::unique_ptr<Mui_widget> build_sidebar() override;
	void                        build_footer(Mui_box& footer) override;
	std::string                 default_help() const override;

private:
	CheatScreen* cscreen;
	// Open groups and the selected section of the sidebar tree.
	Mui_tree_state             tree_state;
	std::vector<Mui_tree_node> tree_nodes() const;
	void                       reveal_section(const std::string& key);

	// World & time and Teleport fields (kept across rebuilds).
	int day      = 0;
	int hour     = 0;
	int minute   = 0;
	int tele_x   = 0;
	int tele_y   = 0;
	int tele_z   = 0;
	int tele_map = 0;
	// Weather & time: the duration choice (5 minutes, 15 minutes, until changed) and the set hour.
	int weather_duration = 0;
	int tod_hour         = 12;
	// NPC and flag lists (filtered numbers) and their selection.
	std::string           npc_filter;
	std::vector<int>      npc_rows;
	int                   npc_selected = -1;    // NPC number.
	std::string           flag_filter;
	std::vector<unsigned> flag_rows;
	int                   flag_selected = -1;    // Flag number.
	std::string           message;               // Last action result.
	bool                  building = false;      // Inside build().
	// Widgets of the current build (null otherwise).
	Mui_list*   npc_list        = nullptr;
	Mui_label*  npc_details     = nullptr;
	Mui_label*  npc_location    = nullptr;
	Mui_button* npc_teleport    = nullptr;
	Mui_button* npc_tools       = nullptr;
	Mui_button* npc_revive      = nullptr;    // Resurrect: body to the Avatar.
	Mui_button* npc_revive_home = nullptr;    // Resurrect at home: body to the NPC's schedule spot.
	Mui_list*   flag_list       = nullptr;
	Mui_label*  flag_name       = nullptr;
	Mui_toggle* flag_toggle     = nullptr;
	Mui_label*  flag_count      = nullptr;

	// Game doctor state (kept across rebuilds).
	std::string                         doctor_flag_filter;
	std::vector<Game_doctor::Flag_info> doctor_flag_rows;
	int                                 doctor_flag_selected = -1;    // Flag number.
	std::string                         doctor_npc_filter;
	std::vector<int>                    doctor_npc_rows;
	int                                 doctor_npc_selected = -1;    // NPC number.
	int                                 item_shape          = -1;    // -1 means any.
	int                                 item_frame          = -1;
	int                                 item_quality        = -1;
	std::string                         item_name;
	bool                                items_searched = false;
	std::vector<Game_doctor::Item_hit>  item_hits;
	int                                 item_selected = -1;    // Index in item_hits.
	bool                                checkup_ran   = false;
	std::vector<Game_doctor::Finding>   findings;
	int                                 finding_selected = -1;    // Index in findings.
	std::string                         report_path;
	// Game doctor widgets of the current build (null otherwise).
	Mui_list*   doctor_flag_list      = nullptr;
	Mui_label*  doctor_flag_name      = nullptr;
	Mui_label*  doctor_flag_desc     = nullptr;
	Mui_toggle* doctor_flag_toggle    = nullptr;
	Mui_list*   doctor_npc_list       = nullptr;
	Mui_label*  doctor_npc_details    = nullptr;
	Mui_label*  doctor_npc_location   = nullptr;
	Mui_label*  doctor_npc_inventory = nullptr;
	Mui_button* doctor_npc_bring     = nullptr;
	Mui_button* doctor_npc_goto      = nullptr;
	Mui_button* doctor_npc_revive    = nullptr;
	Mui_button* doctor_npc_schedule  = nullptr;
	Mui_button* doctor_npc_heal      = nullptr;
	Mui_list*   doctor_item_list     = nullptr;
	Mui_label*  doctor_item_count    = nullptr;
	Mui_button* doctor_item_goto     = nullptr;
	Mui_button* doctor_item_fetch    = nullptr;
	Mui_list*   doctor_checkup_list  = nullptr;
	Mui_button* doctor_checkup_goto  = nullptr;

	void build_warning(Mui_box& body);
	void build_player(Mui_box& body);
	void build_world(Mui_box& body);
	void build_weather(Mui_box& body);
	void build_npcs(Mui_box& body);
	void build_teleport(Mui_box& body);
	void build_flags(Mui_box& body);
	void build_usecode(Mui_box& body);
	void build_map_editor(Mui_box& body);
	void build_message(Mui_box& body);
	void build_doctor_flags(Mui_box& body);
	void build_doctor_npcs(Mui_box& body);
	void build_doctor_items(Mui_box& body);
	void build_doctor_checkup(Mui_box& body);
	void build_doctor_safety(Mui_box& body);

	void read_world();
	void filter_npcs();
	void show_npc();
	void filter_flags();
	void show_flag();
	void toggle_flag(unsigned num);
	// Run a text-mode menu of the cheat screen, then refresh this window.
	void run_classic(CheatScreen::Which which, Actor* actor = nullptr, unsigned flag = 0);
	// Lay out again after list or label contents changed.
	void        invalidate_all();
	std::string flag_label(unsigned num) const;

	// Game doctor helpers (Mui_cheats_doctor.cc).
	void clear_doctor_widgets();
	void filter_doctor_flags();
	void show_doctor_flag();
	void filter_doctor_npcs();
	void show_doctor_npc();
	void search_doctor_items();
	void show_doctor_items();
	void show_doctor_findings();
	// Ask first, then run the change, show its result and rebuild with
	// focus_id focused.
	void doctor_change(const std::string& question, const std::string& focus_id, std::function<Game_doctor::Action_result()> fn);
	// Forget rows that point into the world (after a snapshot undo).
	void forget_world_rows();
};

#endif
