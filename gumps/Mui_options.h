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

#ifndef MUI_OPTIONS_H
#define MUI_OPTIONS_H

#include "Mui_config_editor.h"
#include "Mui_keys_editor.h"
#include "Mui_options_model.h"
#include "Mui_window.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

/*
 *  The themed Options window: a tree in a left sidebar (8 sections plus
 *  Advanced, see Mui_options_model::tree()) and the rows of the selected
 *  group in the body. Every row is driven by its classic gump through
 *  Mui_options_model, so the settings behave and are saved exactly as in
 *  the classic screens. A search field in the title bar finds settings by
 *  name, help text or config key. Changes are held until Apply or OK. The
 *  Advanced node (Mui_config_editor) edits any exult.cfg key directly, one
 *  tree node per config section. Controls ends with the Key bindings
 *  group (Mui_keys_editor); its actions and keys are found by the search
 *  too. The open groups and the selected one are remembered for the
 *  session and written to config/gameplay/options_tree when the window
 *  closes.
 *
 *  Widget ids: options.tree (parts options.tree.<group id>[.box]), per row
 *  opt.<tab key>.<row id>, options.search, the standard mui.btn.* footer.
 */
class Mui_options_window : public Mui_window {
public:
	// tab: a group id, or the key of an old tab (video, audio, engine,
	// display, input, ui, advanced) to open its place in the tree.
	explicit Mui_options_window(const char* tab = nullptr);
	~Mui_options_window() override;

protected:
	void                        build(Mui_box& body) override;
	std::unique_ptr<Mui_widget> build_sidebar() override;

	float sidebar_width() const override {
		return 260;
	}

	void build_footer(Mui_box& footer) override;
	void build_title(Mui_box& bar) override;
	void on_cancel() override;
	void on_apply() override;
	void on_reset_page() override;
	void on_revert() override;
	bool can_revert() const override;
	bool has_changes() const override;

	bool apply_failed() const override {
		return failed;
	}

	std::string default_help() const override;

private:
	// A preset suggested for a machine Exult has not seen before (shown as the help line until something is hovered).
	std::string suggestion;
	using Model = Mui_options_model;
	using Row   = Mui_options_model::Row;

	std::vector<std::unique_ptr<Model>> models;        // One per classic tab.
	std::unique_ptr<Mui_config_editor>  editor;        // The Advanced node.
	std::unique_ptr<Mui_keys_editor>    keys;          // Key bindings, in Controls.
	Mui_tree_state                      tree_state;    // Open groups and the selected one.
	std::string                         search;
	std::string                         highlight;         // Control id of a found row.
	bool                                failed = false;    // The last apply did not write everything.
	// The value of every row when the window opened, per page (for Revert changes).
	std::vector<std::map<std::string, int>> open_values;

	void                       create_models();
	std::vector<Mui_tree_node> tree_nodes() const;
	int                        group_count(const std::string& group_id) const;
	void                       remember_tree(const Mui_tree_state& s);
	void                       reveal_node(const std::string& id);
	void                       select_node(const std::string& id);
	void                       build_group(Mui_box& body, const std::string& id);
	void                       build_rows(Mui_box& body, const Mui_options_model::Group& g, bool header);
	void                       build_row(Mui_box& body, int tab, const Row& r);
	void                       build_results(Mui_box& body);
	std::string                group_path(const std::string& group_id) const;
	void                       build_advanced(Mui_box& body);
	bool                       matches(const Model& m, const Row& r, const std::string& needle) const;
	void                       change(int tab, const std::string& id, int index, bool defer_rebuild);
	// keep_seconds: the display page's keep countdown (0: none, for a revert).
	void apply_all(int keep_seconds = 15);
	bool group_changed(const std::string& id) const;
	void jump_to(int tab, const std::string& id);
	void jump_to_key(const std::string& path);
	void jump_to_key_row(const std::string& id);
	void jump_to_key_section();
};

#endif
