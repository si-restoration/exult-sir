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

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "Mui_options.h"

#include "Configuration.h"
#include "Gump_manager.h"
#include "Mui_router.h"
#include "Mui_settings_manifest.h"
#include "effects.h"
#include "gamewin.h"
#include "items.h"
#include "shadedlight.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <map>

namespace {
	class Strings : public GumpStrings {
	public:
		static auto Options() {
			return get_text_msg(0xC13 - msg_file_start);
		}

		static auto Tab(int i) {
			return get_text_msg(unsigned(0xC20 + i) - unsigned(msg_file_start));
		}

		static auto SearchPlaceholder() {
			return get_text_msg(0xC27 - msg_file_start);
		}

		static auto AppliesNow() {
			return get_text_msg(0xC28 - msg_file_start);
		}

		static auto NeedsRestart() {
			return get_text_msg(0xC29 - msg_file_start);
		}

		static auto Changed() {
			return get_text_msg(0xC2A - msg_file_start);
		}

		static auto ResetPage() {
			return get_text_msg(0xC2B - msg_file_start);
		}

		static auto Apply() {
			return get_text_msg(0xC2C - msg_file_start);
		}

		static auto NoMatches() {
			return get_text_msg(0xC2E - msg_file_start);
		}

		static auto SettingsFound() {
			return get_text_msg(0xC2F - msg_file_start);
		}

		static auto SettingFound() {
			return get_text_msg(0xD21 - msg_file_start);
		}

		static auto Open() {
			return get_text_msg(0xC30 - msg_file_start);
		}

		static auto DefaultHelp() {
			return get_text_msg(0xC33 - msg_file_start);
		}

		static auto ResetHelp() {
			return get_text_msg(0xC34 - msg_file_start);
		}

		static auto CancelHelp() {
			return get_text_msg(0xC35 - msg_file_start);
		}

		static auto ApplyHelp() {
			return get_text_msg(0xC36 - msg_file_start);
		}

		static auto SearchHelp() {
			return get_text_msg(0xC37 - msg_file_start);
		}

		static auto ClearHelp() {
			return get_text_msg(0xC38 - msg_file_start);
		}

		static auto JumpHelp() {
			return get_text_msg(0xC3A - msg_file_start);
		}

		static auto Cancel() {
			return get_text_msg(0xC0A - msg_file_start);
		}

		static auto Clear() {
			return get_text_msg(0xA57 - msg_file_start);
		}
	};

	constexpr int num_model_tabs = int(Mui_options_model::Tab::count);
	constexpr int advanced_tab   = num_model_tabs;    // The exult.cfg editor.

	// Remembered for the session: open groups and the selected one.
	std::string session_tree;
	bool        session_loaded = false;

	const char* const tree_config_key = "config/gameplay/options_tree";
	const char* const advanced_prefix = "advanced/";
	const char* const keys_prefix     = "keys/";    // Purposes of the key bindings, under Controls > Key bindings.

	bool is_keys_node(const std::string& id) {
		return id.rfind(keys_prefix, 0) == 0;
	}

	const char* tab_key(int tab) {
		return tab == advanced_tab ? "advanced" : Mui_options_model::tab_key(Mui_options_model::Tab(tab));
	}

	// Where an old tab lives in the tree.
	std::string group_of_tab(const std::string& tab) {
		static const std::map<std::string, std::string> places = {
				{   "video", "display/window"},
                {   "audio",   "sound/output"},
                {  "engine",      "game/pace"},
                { "display",       "look/hud"},
				{   "input", "controls/mouse"},
                {      "ui",     "look/style"},
                {"advanced",       "advanced"},
		};
		const auto it = places.find(tab);
		if (it != places.end()) {
			return it->second;
		}
		return Mui_options_model::find_group(tab) || tab.rfind(advanced_prefix, 0) == 0 ? tab : std::string();
	}

	// Ids from the root to a node of a tree, false if it is not there.
	bool path_to(const std::vector<Mui_tree_node>& nodes, const std::string& id, std::vector<std::string>& path) {
		for (const auto& n : nodes) {
			path.push_back(n.id);
			if (n.id == id || path_to(n.children, id, path)) {
				return true;
			}
			path.pop_back();
		}
		return false;
	}

	std::pair<std::string, std::string> split_ref(const std::string& ref) {
		const size_t slash = ref.find('/');
		return {ref.substr(0, slash), ref.substr(slash + 1)};
	}

	std::string lower(std::string s) {
		for (auto& c : s) {
			c = char(std::tolower(static_cast<unsigned char>(c)));
		}
		return s;
	}

	// Horizontal indent for sub-settings.
	class Indent : public Mui_widget {
	public:
		void measure(Mui_painter& p, int avail_w, int& w, int& h) override {
			ignore_unused(avail_w);
			w = p.px(p.get_theme().metrics.indent);
			h = 0;
		}
	};

	// Controls share a minimum width so the right column lines up.
	constexpr float control_ref_w = 280;

	class Option_dropdown : public Mui_dropdown {
	public:
		using Mui_dropdown::Mui_dropdown;

		void measure(Mui_painter& p, int avail_w, int& w, int& h) override {
			Mui_dropdown::measure(p, avail_w, w, h);
			w = std::min(std::max(w, p.px(control_ref_w)), avail_w);
		}
	};

	class Option_segmented : public Mui_segmented {
	public:
		using Mui_segmented::Mui_segmented;

		void measure(Mui_painter& p, int avail_w, int& w, int& h) override {
			Mui_segmented::measure(p, avail_w, w, h);
			w = std::min(std::max(w, p.px(control_ref_w)), avail_w);
		}
	};

	// Slider over choice indices; reports the end of a drag.
	class Option_slider : public Mui_slider {
	public:
		using Mui_slider::Mui_slider;
		std::function<void()> on_release;

		void measure(Mui_painter& p, int avail_w, int& w, int& h) override {
			Mui_slider::measure(p, avail_w, w, h);
			w = std::min(p.px(control_ref_w), avail_w);
		}

		bool on_mouse_up(int x, int y, int button, bool inside) override {
			const bool r = Mui_slider::on_mouse_up(x, y, button, inside);
			if (on_release) {
				auto cb = on_release;
				cb();
			}
			return r;
		}
	};

	bool same(const std::string& a, const char* b) {
		return b && a == b;
	}

	// Two to four choices that fit side by side in the control column.
	bool short_choices(const std::vector<std::string>& ch) {
		if (ch.size() == 2) {
			return true;
		}
		if (ch.size() < 2 || ch.size() > 4) {
			return false;
		}
		size_t total = 0;
		for (const auto& c : ch) {
			if (c.size() > 10) {
				return false;
			}
			total += c.size();
		}
		return total <= 24;
	}

	bool is_off(const std::string& s) {
		return same(s, GumpStrings::No()) || same(s, GumpStrings::Disabled()) || s == "Off";
	}

	bool is_on(const std::string& s) {
		return same(s, GumpStrings::Yes()) || same(s, GumpStrings::Enabled()) || s == "On";
	}

	// Choices that are ordered numbers (e.g. "x2", "20 fps", "44100", "50%"),
	// optionally starting with an off value.
	bool numeric_choices(const std::vector<std::string>& choices) {
		if (choices.size() < 3) {
			return false;
		}
		long last = -1;
		for (size_t i = 0; i < choices.size(); i++) {
			const std::string& c = choices[i];
			if (i == 0 && is_off(c)) {
				last = 0;
				continue;
			}
			size_t b = 0;
			if (!c.empty() && (c[0] == 'x' || c[0] == 'X')) {
				b = 1;
			}
			if (b >= c.size() || !std::isdigit(static_cast<unsigned char>(c[b]))) {
				return false;
			}
			char*      end = nullptr;
			const long v   = std::strtol(c.c_str() + b, &end, 10);
			// Only a unit may follow the number, not "x200" of a resolution.
			if (end && *end && *end != ' ' && *end != '%') {
				return false;
			}
			if (v <= last) {
				return false;
			}
			last = v;
		}
		return true;
	}
}    // namespace

Mui_options_window::Mui_options_window(const char* tab) : Mui_window(Strings::Options(), "options") {
	create_models();
	// A machine Exult has not run on before (graphics, cores or window size): suggest a preset. Only a line of
	// help; no setting changes. Not repeated for the same machine, and not while "Suggest a preset" is off.
	{
		bool suggest = true;
		config->value("config/video/perf_suggest", suggest, true);
		const Mui_manifest::Machine machine = Mui_manifest::this_machine();
		const std::string           sig     = Mui_manifest::signature(machine);
		std::string                 known;
		config->value("config/video/perf_preset_machine", known, "");
		if (suggest && known != sig) {
			const int  want       = Mui_manifest::suggest_preset(machine);
			const Row* preset_row = models[size_t(Model::Tab::display)]->find("perf_preset");
			const int  shown      = preset_row ? preset_row->value : -1;
			if (shown != want) {
				const std::string name
						= preset_row && want < int(preset_row->choices.size()) ? preset_row->choices[size_t(want)] : std::string();
				suggestion      = get_text_msg(0x1288 - msg_file_start);
				const size_t at = suggestion.find("%s");
				if (at != std::string::npos) {
					suggestion.replace(at, 2, name);
				}
			}
			config->set("config/video/perf_preset_machine", sig, true);
		}
	}
	for (const auto& m : models) {
		std::map<std::string, int> vals;
		for (const Row& row : m->rows()) {
			vals[row.id] = row.value;
		}
		open_values.push_back(std::move(vals));
	}
	editor = std::make_unique<Mui_config_editor>(*this, [this](const std::string& focus_id) {
		rebuild(focus_id);
	});
	keys   = std::make_unique<Mui_keys_editor>(*this, [this](const std::string& focus_id) {
        rebuild(focus_id);
    });
	if (!session_loaded) {
		session_loaded = true;
		config->value(tree_config_key, session_tree, "");
	}
	tree_state.parse(session_tree);
	if (tree_state.get_selected().empty() || !Mui_options_model::find_group(tree_state.get_selected())) {
		if (tree_state.get_selected().rfind(advanced_prefix, 0) != 0 && tree_state.get_selected() != "advanced"
			&& !is_keys_node(tree_state.get_selected())) {
			// First visit: Display, Window.
			tree_state.set_open("display", true);
			tree_state.set_selected("display/window");
		}
	}
	if (tree_state.get_selected().rfind(advanced_prefix, 0) == 0) {
		editor->select_node(tree_state.get_selected().substr(std::string(advanced_prefix).size()));
	}
	if (tab && *tab) {
		const std::string place = group_of_tab(tab);
		if (!place.empty()) {
			select_node(place);
		}
	}
}

Mui_options_window::~Mui_options_window() {
	// Remember the tree: for the session, and in exult.cfg if it changed.
	const std::string text = tree_state.serialise();
	session_tree           = text;
	std::string stored;
	config->value(tree_config_key, stored, "");
	if (stored != text) {
		config->set(tree_config_key, text, true);
	}
	// Destroy the models in reverse order (the video page restores the
	// palette it forced last).
	while (!models.empty()) {
		models.pop_back();
	}
}

void Mui_options_window::create_models() {
	models.clear();
	for (int i = 0; i < num_model_tabs; i++) {
		models.push_back(std::make_unique<Model>(Model::Tab(i)));
	}
}

std::string Mui_options_window::default_help() const {
	return suggestion.empty() ? Strings::DefaultHelp() : suggestion;
}

/*
 *  The tree in the sidebar.
 */

int Mui_options_window::group_count(const std::string& group_id) const {
	int n = 0;
	for (const auto& ref : Model::rows_under(group_id)) {
		const auto [tab, id] = split_ref(ref);
		for (int t = 0; t < num_model_tabs; t++) {
			if (tab == tab_key(t)) {
				const Row* r = models[size_t(t)]->find(id);
				n += r && r->visible ? 1 : 0;
			}
		}
	}
	return n;
}

std::vector<Mui_tree_node> Mui_options_window::tree_nodes() const {
	std::vector<Mui_tree_node> out;
	for (const auto& g : Model::tree()) {
		Mui_tree_node n;
		n.id    = g.id;
		n.label = Model::group_label(g);
		if (g.id == "advanced") {
			n.children = editor->tree_nodes(advanced_prefix);
		} else if (g.id == "controls/keys") {
			n.count    = -1;
			n.children = keys->tree_nodes(keys_prefix);
		} else {
			n.count = group_count(g.id);
			// Greyed, not hidden, while the page shows none of its rows
			// (for example Music while audio is off).
			n.enabled = n.count > 0;
		}
		if (g.parent.empty()) {
			out.push_back(std::move(n));
		} else {
			// The parent may itself be a child (sound/effects/volumes under sound/effects).
			std::function<Mui_tree_node*(std::vector<Mui_tree_node>&)> find = [&](std::vector<Mui_tree_node>& v) -> Mui_tree_node* {
				for (auto& x : v) {
					if (x.id == g.parent) {
						return &x;
					}
					if (auto* f = find(x.children)) {
						return f;
					}
				}
				return nullptr;
			};
			if (Mui_tree_node* parent = find(out)) {
				parent->children.push_back(std::move(n));
			}
		}
	}
	return out;
}

std::unique_ptr<Mui_widget> Mui_options_window::build_sidebar() {
	auto      nodes = tree_nodes();
	auto      tree  = std::make_unique<Mui_tree>("options.tree", std::move(nodes));
	Mui_tree* t     = tree.get();
	tree->state     = tree_state;
	if (!tree->has_node(tree->state.get_selected())) {
		tree->state.set_selected(tree->has_node("picture/window") ? "picture/window" : "");
	}
	tree_state      = tree->state;
	tree->on_toggle = [this, t] {
		remember_tree(t->state);
		// The tree changed height: measure the sidebar again so it scrolls.
		relayout();
	};
	tree->on_select = [this, t](const std::string& node) {
		remember_tree(t->state);
		post([this, node] {
			if (node.rfind(advanced_prefix, 0) == 0) {
				editor->select_node(node.substr(std::string(advanced_prefix).size()));
			}
			search.clear();
			highlight.clear();
			rebuild();
		});
	};
	return tree;
}

void Mui_options_window::remember_tree(const Mui_tree_state& s) {
	tree_state   = s;
	session_tree = s.serialise();
}

// Open every group above a node and select it (other groups stay as they are).
void Mui_options_window::reveal_node(const std::string& id) {
	std::vector<std::string> path;
	if (!path_to(tree_nodes(), id, path)) {
		return;
	}
	for (size_t i = 0; i + 1 < path.size(); i++) {
		tree_state.set_open(path[i], true);
	}
	tree_state.set_selected(id);
	session_tree = tree_state.serialise();
}

void Mui_options_window::select_node(const std::string& id) {
	reveal_node(id);
	if (id.rfind(advanced_prefix, 0) == 0) {
		editor->select_node(id.substr(std::string(advanced_prefix).size()));
	}
}

/*
 *  Title bar: search.
 */

void Mui_options_window::build_title(Mui_box& bar) {
	auto* field        = bar.add<Mui_text_field>("options.search", search, Strings::SearchPlaceholder());
	field->search_icon = true;
	field->stretch     = true;
	field->help        = Strings::SearchHelp();
	field->on_change   = [this](const std::string& s) {
        post([this, s] {
            search = s;
            highlight.clear();
            rebuild("options.search");
        });
	};
	field->on_submit = [this](const std::string&) {
		post([this] {
			// Enter jumps to the first result.
			const std::string needle = lower(search);
			for (int t = 0; t < num_model_tabs && !needle.empty(); t++) {
				for (const auto& r : models[size_t(t)]->rows()) {
					if (matches(*models[size_t(t)], r, needle)) {
						jump_to(t, r.id);
						return;
					}
				}
			}
			bool       key_section = false;
			const auto key_rows    = keys->search(needle, key_section);
			if (key_section) {
				jump_to_key_section();
				return;
			}
			if (!key_rows.empty()) {
				jump_to_key_row(key_rows.front());
				return;
			}
			const auto adv = editor->search(needle);
			if (!adv.empty()) {
				jump_to_key(adv.front()->path);
			}
		});
	};
	if (!search.empty()) {
		// A text button: the window's X is the only close icon.
		auto* clear = bar.add<Mui_button>("options.search.clear", Strings::Clear(), Mui_button::Style::flat, [this] {
			post([this] {
				search.clear();
				rebuild("options.search");
			});
		});
		clear->help = Strings::ClearHelp();
	}
}

/*
 *  Footer: Reset page, Revert changes (settings apply as they change, D1).
 */

void Mui_options_window::build_footer(Mui_box& footer) {
	add_standard_buttons(footer, Footer_kind::live);
	const std::string sel = tree_state.get_selected();
	if (auto* reset = dynamic_cast<Mui_button*>(footer.get_children().empty() ? nullptr : footer.get_children().front().get())) {
		reset->help    = Strings::ResetHelp();
		reset->enabled = search.empty() && group_changed(sel);
	}
}

// Nothing is waiting to be applied: the rows apply as they change, the key
// bindings and the Advanced page when the window closes. No "Discard?".
bool Mui_options_window::has_changes() const {
	return false;
}

bool Mui_options_window::can_revert() const {
	for (size_t t = 0; t < models.size() && t < open_values.size(); t++) {
		for (const Row& row : models[t]->rows()) {
			const auto it = open_values[t].find(row.id);
			if (it != open_values[t].end() && it->second != row.value) {
				return true;
			}
		}
	}
	return keys->changed() || editor->changed();
}

void Mui_options_window::on_revert() {
	// Every row back to its value when the window opened, applied at once
	// (a display mode goes back without asking); the key bindings and the
	// Advanced page drop what they hold.
	for (size_t t = 0; t < models.size() && t < open_values.size(); t++) {
		for (const auto& [id, value] : open_values[t]) {
			const Row* row = models[t]->find(id);
			if (row && row->value != value && value >= 0) {
				models[t]->set_value(id, value);
			}
		}
	}
	keys->revert();
	editor->revert();
	apply_all(0);
}

// Unapplied changes in the rows of a group (or the editor a node stands for).
bool Mui_options_window::group_changed(const std::string& id) const {
	if (id == "advanced" || id.rfind(advanced_prefix, 0) == 0) {
		return editor->changed();
	}
	if (id == "controls/keys" || id == "controls" || is_keys_node(id)) {
		if (keys->changed()) {
			return true;
		}
	}
	for (const auto& ref : Model::rows_under(id)) {
		const auto [tab, rid] = split_ref(ref);
		for (int t = 0; t < num_model_tabs; t++) {
			if (tab == tab_key(t)) {
				// Changed since the window opened (the rows apply as they change).
				const Row* r  = models[size_t(t)]->find(rid);
				const auto it = size_t(t) < open_values.size() ? open_values[size_t(t)].find(rid)
															   : std::map<std::string, int>::const_iterator();
				if (r && size_t(t) < open_values.size() && it != open_values[size_t(t)].end() && it->second != r->value) {
					return true;
				}
			}
		}
	}
	return false;
}

void Mui_options_window::on_cancel() {
	// The X and Esc: the key bindings and the Advanced page apply now (the
	// rows already did); exult.cfg is written. A value the Advanced page
	// cannot take keeps the window open on it.
	if (keys->changed() || editor->changed()) {
		apply_all();
		if (failed) {
			return;
		}
	}
	config->write_back();
	finish();
}

void Mui_options_window::on_apply() {
	apply_all();
}

/*
 *  Body.
 */

void Mui_options_window::build(Mui_box& body) {
	if (!search.empty()) {
		build_results(body);
		return;
	}
	const std::string sel = tree_state.get_selected();
	if (sel == "advanced" || sel.rfind(advanced_prefix, 0) == 0) {
		build_advanced(body);
	} else if (is_keys_node(sel)) {
		// One purpose of the key bindings. They apply when the window closes (D1).
		body.gap = 6;
		body.add<Mui_label>(message_or(0x10C8, "Applies when you close this window."), Mui_font_role::small, Mui_colour::text_dim)
				->id
				= "options.applies-on-close";
		keys->build(body, sel.substr(std::string(keys_prefix).size()));
	} else {
		build_group(body, sel.empty() ? "picture/window" : sel);
	}
}

void Mui_options_window::build_advanced(Mui_box& body) {
	// The Advanced page applies when the window closes (D1).
	body.add<Mui_label>(message_or(0x10C8, "Applies when you close this window."), Mui_font_role::small, Mui_colour::text_dim)->id
			= "options.applies-on-close";
	editor->build(body);
}

// A leaf group shows its rows; a section shows each of its groups under a header.
void Mui_options_window::build_group(Mui_box& body, const std::string& id) {
	body.gap      = 6;
	const auto* g = Model::find_group(id);
	if (!g) {
		return;
	}
	// A group shows its own rows (if any), then each child group under a header, to any depth.
	const auto has_children = [](const std::string& gid) {
		return std::any_of(Model::tree().begin(), Model::tree().end(), [&](const Model::Group& x) {
			return x.parent == gid;
		});
	};
	std::function<void(const Model::Group&)> show = [&](const Model::Group& grp) {
		if (!has_children(grp.id) || !grp.rows.empty()) {
			build_rows(body, grp, grp.id != "controls/keys");
		}
		for (const auto& child : Model::tree()) {
			if (child.parent == grp.id) {
				show(child);
			}
		}
	};
	if (!has_children(id)) {
		build_rows(body, *g, id != "controls/keys");
		return;
	}
	if (!g->rows.empty()) {
		build_rows(body, *g, true);
	}
	for (const auto& child : Model::tree()) {
		if (child.parent == id) {
			show(child);
		}
	}
}

void Mui_options_window::build_rows(Mui_box& body, const Mui_options_model::Group& g, bool header) {
	if (header) {
		body.add<Mui_section_header>(Model::group_label(g))->id = "options.group." + g.id;
	}
	for (const auto& ref : g.rows) {
		const auto [tab, rid] = split_ref(ref);
		for (int t = 0; t < num_model_tabs; t++) {
			if (tab != tab_key(t)) {
				continue;
			}
			const Row* r = models[size_t(t)]->find(rid);
			if (!r || !r->visible) {
				continue;
			}
			build_row(body, t, *r);
		}
	}
	if (g.id == "controls/keys") {
		keys->build(body);
	}
}

void Mui_options_window::build_row(Mui_box& body, int tab, const Row& r) {
	Model&            m    = *models[size_t(tab)];
	const std::string key  = tab_key(tab);
	const std::string cid  = "opt." + key + "." + r.id;
	const std::string help = m.help(r);
	auto*             row  = body.add<Mui_box>(Mui_box::Dir::vertical, "row." + key + "." + r.id);
	row->gap               = 2;
	row->pad               = 4;
	if (highlight == cid) {
		row->panel = true;
		row->bg    = Mui_colour::panel_alt;
	}
	auto* line = row->add<Mui_box>(Mui_box::Dir::horizontal);
	if (r.indent) {
		line->add<Indent>();
	}
	auto* label    = line->add<Mui_label>(m.label(r));
	label->stretch = true;
	label->id      = cid + ".label";
	// Badges.
	const bool changed = m.row_changed(r);
	if (r.apply == Model::Apply::restart) {
		line->add<Mui_badge>(Mui_badge::Kind::restart, Strings::NeedsRestart())->id = cid + ".restart";
	}
	if (changed) {
		if (r.apply == Model::Apply::now) {
			line->add<Mui_badge>(Mui_badge::Kind::now, Strings::AppliesNow())->id = cid + ".now";
		}
		line->add<Mui_badge>(Mui_badge::Kind::changed, Strings::Changed())->id = cid + ".changed";
	}
	// Control.
	Mui_widget* control = nullptr;
	if (r.kind == Model::Kind::action) {
		const std::string id = r.id;
		control              = line->add<Mui_button>(cid, Strings::Open(), Mui_button::Style::secondary, [this, tab, id] {
            post([this, tab, id] {
                models[size_t(tab)]->activate(id);
                rebuild();
            });
        });
	} else {
		const std::string id        = r.id;
		auto              on_change = [this, tab, id](int i) {
            post([this, tab, id, i] {
                change(tab, id, i, false);
            });
		};
		const auto& ch = r.choices;
		if (r.id == "game_area") {
			// A list of sizes, like Window Size.
			control = line->add<Option_dropdown>(cid, ch, r.value, on_change);
		} else if (ch.size() == 2 && is_off(ch[0]) && is_on(ch[1])) {
			control = line->add<Mui_toggle>(cid, r.value == 1, [on_change](bool v) {
				on_change(v ? 1 : 0);
			});
		} else if (r.value >= 0 && numeric_choices(ch)) {
			auto* s   = line->add<Option_slider>(cid, 0, int(ch.size()) - 1, 1, r.value);
			s->format = [ch](int v) {
				return v >= 0 && v < int(ch.size()) ? ch[size_t(v)] : std::string();
			};
			s->on_change = [this, tab, id, s](int i) {
				// Keep dragging: rebuild once the knob is released.
				const bool dragging = get_pressed() == s;
				post([this, tab, id, i, dragging] {
					change(tab, id, i, dragging);
				});
			};
			s->on_release = [this] {
				post([this] {
					apply_all();
				});
			};
			control = s;
		} else if (short_choices(ch)) {
			// Two to four short choices: the segmented control (R6); more, or long ones: a dropdown.
			control = line->add<Option_segmented>(cid, ch, r.value, on_change);
		} else {
			control = line->add<Option_dropdown>(cid, ch, r.value, on_change);
		}
	}
	// The help shows in the help line below the window (and as the tooltip
	// of an icon), not under each row.
	control->help = help;
	label->help   = help;
}

void Mui_options_window::change(int tab, const std::string& id, int index, bool defer_rebuild) {
	const bool structural = models[size_t(tab)]->set_value(id, index);
	if (!defer_rebuild) {
		// Live (D1): the change applies now; a slider applies when let go.
		apply_all();
	} else if (structural) {
		rebuild();
	}
}

/*
 *  Search.
 */

bool Mui_options_window::matches(const Model& m, const Row& r, const std::string& needle) const {
	if (!r.visible || needle.empty()) {
		return false;
	}
	return lower(m.label(r)).find(needle) != std::string::npos || lower(m.help(r)).find(needle) != std::string::npos
		   || lower(r.keys).find(needle) != std::string::npos;
}

// "Section > Group" of a tree group.
std::string Mui_options_window::group_path(const std::string& group_id) const {
	const auto* g = Model::find_group(group_id);
	if (!g) {
		return {};
	}
	const auto* parent = g->parent.empty() ? nullptr : Model::find_group(g->parent);
	return parent ? Model::group_label(*parent) + " > " + Model::group_label(*g) : Model::group_label(*g);
}

void Mui_options_window::build_results(Mui_box& body) {
	const std::string needle = lower(search);

	// Results in tree order: groups whose name matches, then rows.
	struct Result {
		std::string           id;
		std::string           label;
		std::string           help;
		std::function<void()> go;
	};

	std::vector<Result> results;
	for (const auto& g : Model::tree()) {
		if (lower(Model::group_label(g)).find(needle) != std::string::npos) {
			const std::string gid = g.id;
			results.push_back({"options.result.group." + g.id, group_path(g.id), {}, [this, gid] {
								   search.clear();
								   select_node(gid);
								   rebuild("options.tree");
							   }});
		}
	}
	for (const auto& g : Model::tree()) {
		for (const auto& ref : g.rows) {
			const auto [tab, rid] = split_ref(ref);
			for (int t = 0; t < num_model_tabs; t++) {
				if (tab != tab_key(t)) {
					continue;
				}
				const Model& m = *models[size_t(t)];
				const Row*   r = m.find(rid);
				if (!r || !matches(m, *r, needle)) {
					continue;
				}
				const std::string id = rid;
				results.push_back(
						{std::string("options.result.") + tab_key(t) + "." + rid, group_path(g.id) + " > " + m.label(*r),
						 m.help(*r), [this, t, id] {
							 jump_to(t, id);
						 }});
			}
		}
	}
	// The key bindings: the group itself, or the matching actions.
	bool              key_section = false;
	const auto        key_rows    = keys->search(needle, key_section);
	const std::string keys_path   = group_path("controls/keys");
	if (key_section && lower(keys_path).find(needle) == std::string::npos) {
		results.push_back({"options.result.keys", keys_path, {}, [this] {
							   jump_to_key_section();
						   }});
	}
	for (const auto& id : key_rows) {
		const std::string rid = id;
		results.push_back({"options.result.keys." + id, keys_path + " > " + keys->row_label(id), {}, [this, rid] {
							   jump_to_key_row(rid);
						   }});
	}
	// exult.cfg keys of Advanced.
	const auto*       adv_group = Model::find_group("advanced");
	const std::string adv_label = adv_group ? Model::group_label(*adv_group) : std::string();
	for (const auto* e : editor->search(needle)) {
		const std::string path  = e->path;
		std::string       shown = adv_label;
		shown += " > ";
		shown += path;
		results.push_back({"options.result.advanced." + path, shown, editor->description(*e), [this, path] {
							   jump_to_key(path);
						   }});
	}
	const int   count      = int(results.size());
	std::string found_text = std::string(Strings::NoMatches());
	if (count) {
		found_text = std::to_string(count);
		found_text += ' ';
		found_text += count == 1 ? Strings::SettingFound() : Strings::SettingsFound();
	}
	auto* found = body.add<Mui_label>(found_text, Mui_font_role::body, Mui_colour::text_dim);
	found->id   = "options.search.count";
	for (auto& res : results) {
		auto  go  = res.go;
		auto* b   = body.add<Mui_button>(res.id, res.label, Mui_button::Style::secondary, [this, go] {
            post(go);
        });
		b->fill_w = true;
		b->help   = res.help.empty() ? std::string(Strings::JumpHelp()) : res.help;
	}
}

void Mui_options_window::jump_to(int tab, const std::string& id) {
	search.clear();
	const std::string group = Model::group_of(tab_key(tab), id);
	select_node(group.empty() ? std::string("picture/window") : group);
	highlight = std::string("opt.") + tab_key(tab) + "." + id;
	rebuild(highlight);
}

void Mui_options_window::jump_to_key(const std::string& path) {
	search.clear();
	highlight.clear();
	editor->reveal(path);
	select_node(advanced_prefix + editor->current_section());
	rebuild(Mui_config_editor::control_id(path));
}

void Mui_options_window::jump_to_key_row(const std::string& id) {
	search.clear();
	highlight.clear();
	const std::string category = keys->category_of_row(id);
	select_node(category.empty() ? std::string("controls/keys") : keys_prefix + category);
	keys->reveal(id);
	rebuild(Mui_keys_editor::focus_id(id));
}

void Mui_options_window::jump_to_key_section() {
	search.clear();
	highlight.clear();
	select_node("controls/keys");
	rebuild("keys.filter");
}

/*
 *  Apply and reset.
 */

void Mui_options_window::apply_all(int keep_seconds) {
	const std::string old_style       = Mui::window_style("options");
	bool              display_applied = false;
	failed                            = false;
	for (int t = 0; t < num_model_tabs; t++) {
		Model& m = *models[size_t(t)];
		if (!m.changed()) {
			continue;
		}
		m.apply(keep_seconds);
		display_applied |= m.get_tab() == Model::Tab::display;
	}
	// The key bindings write their own keys file and use it at once.
	bool keys_wrote = false;
	if (keys->changed()) {
		keys->apply(keys_wrote);
	}
	// The pages may have written keys the Advanced tab shows.
	editor->reload();
	bool editor_wrote = false;
	if (editor->changed() && !editor->apply(editor_wrote)) {
		// Show the values that need fixing; nothing of the tab was written.
		search.clear();
		select_node("advanced");
		failed = true;
	}
	if (editor_wrote) {
		// Settings with no classic screen to apply them: the shaded light
		// sliders and the container view.
		Shaded_light::get().reload_sliders();
		reload_weather_drop_settings();
		std::string view;
		config->value("config/gameplay/container_view", view, "picture");
		gumpman->set_container_view(Gump_manager::container_view_from_name(view));
	}
	if (display_applied || editor_wrote) {
		// The display page reloads the game text (language, fonts): every
		// classic gump holds strings of the old text, so build them again.
		// They also load their settings again after an Advanced edit.
		create_models();
		title = Strings::Options();
	}
	keys->reload();
	rebuild();
	gwin->set_all_dirty();
	// A new menu style (UI page) applies to every themed window; classic
	// closes them and opens the classic screens instead.
	const std::string style = Mui::window_style("options");
	if (style != old_style) {
		if (Mui::themed("options")) {
			switch_theme(style, false);
		} else {
			finish();
		}
	}
}

void Mui_options_window::on_reset_page() {
	// The rows of the selected group go back to what they were when the
	// window opened (or was last applied); other groups and the tree stay.
	const std::string sel = tree_state.get_selected();
	if (sel == "advanced" || sel.rfind(advanced_prefix, 0) == 0) {
		editor->revert();
	} else {
		for (const auto& ref : Model::rows_under(sel)) {
			const auto [tab, rid] = split_ref(ref);
			for (int t = 0; t < num_model_tabs; t++) {
				if (tab != tab_key(t)) {
					continue;
				}
				Model&     m  = *models[size_t(t)];
				const Row* r  = m.find(rid);
				const auto it = open_values[size_t(t)].find(rid);
				if (r && it != open_values[size_t(t)].end() && r->value != it->second && it->second >= 0) {
					m.set_value(rid, it->second);
				}
			}
		}
		if (sel == "controls" || sel == "controls/keys") {
			keys->revert();
		}
	}
	apply_all(0);
}
