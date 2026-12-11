/**************************************************************************/
/*  texture_atlas_dock.cpp                                                */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             PHOSDOT ENGINE                             */
/*                https://github.com/dirkSteadfast/phosdot                */
/**************************************************************************/
/* Copyright (c) 2026-present Phosdot Engine contributors.                */
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "texture_atlas_dock.h"

#include "../texture_atlas_table.h"

#include "core/core_string_names.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/editor_undo_redo_manager.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/option_button.h"
#include "scene/gui/tree.h"
#include "scene/scene_string_names.h"

static const char *ENTRIES_DRAG_TYPE = "texture_atlas_entries";

// The edits, on a table.

Dictionary TextureAtlasDock::snapshot(const Ref<TextureAtlasTable> &p_table) {
	Dictionary state;
	ERR_FAIL_COND_V(p_table.is_null(), state);
	const TypedArray<TextureAtlasEntry> entries = p_table->get_entries();
	Array places;
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		Array place;
		place.push_back(entry.is_valid() ? entry->get_atlas() : StringName());
		place.push_back(entry.is_valid() ? entry->get_order() : 0);
		places.push_back(place);
	}
	state["atlases"] = p_table->get_atlases().duplicate();
	state["entries"] = entries.duplicate();
	state["places"] = places;
	return state;
}

void TextureAtlasDock::restore(const Ref<TextureAtlasTable> &p_table, const Dictionary &p_snapshot) {
	ERR_FAIL_COND(p_table.is_null());
	// Copies: the table's later edits mustn't change the snapshot an undo keeps.
	const TypedArray<TextureAtlasEntry> entries = Array(p_snapshot["entries"]).duplicate();
	const Array places = p_snapshot["places"];
	ERR_FAIL_COND(entries.size() != places.size());
	p_table->set_atlases(TypedArray<TextureAtlasDefinition>(Array(p_snapshot["atlases"]).duplicate()));
	p_table->set_entries(entries);
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		const Array place = places[i];
		if (entry.is_null()) {
			continue;
		}
		if (entry->get_atlas() != StringName(place[0])) {
			entry->set_atlas(place[0]);
		}
		if (entry->get_order() != int(place[1])) {
			entry->set_order(place[1]);
		}
	}
}

bool TextureAtlasDock::add_textures_to(const Ref<TextureAtlasTable> &p_table, const PackedStringArray &p_paths, const StringName &p_atlas, int p_order) {
	ERR_FAIL_COND_V(p_table.is_null(), false);
	if (p_atlas == StringName() || p_paths.is_empty()) {
		return false;
	}
	const Dictionary before = snapshot(p_table);
	int at = p_order;
	for (const String &path : p_paths) {
		const int existing = p_table->find_entry(path);
		Ref<TextureAtlasEntry> entry = existing >= 0 ? Ref<TextureAtlasEntry>(p_table->get_entries()[existing]) : Ref<TextureAtlasEntry>();
		if (entry.is_valid() && entry->get_atlas() == p_atlas) {
			// Already in this atlas: a drop at a place moves it there.
			if (at >= 0) {
				const int from = entry->get_order();
				p_table->move_entry(path, from < at ? at - 1 : at);
				at = (from < at ? at : at + 1);
			}
			continue;
		}
		p_table->add_texture(path, p_atlas);
		if (at >= 0) {
			p_table->move_entry(path, at);
			at++;
		}
	}
	return snapshot(p_table) != before;
}

bool TextureAtlasDock::move_texture_to(const Ref<TextureAtlasTable> &p_table, const String &p_path, const StringName &p_atlas, int p_order) {
	ERR_FAIL_COND_V(p_table.is_null(), false);
	const int index = p_table->find_entry(p_path);
	if (index < 0 || p_atlas == StringName()) {
		return false;
	}
	PackedStringArray paths;
	paths.push_back(p_path);
	if (p_order < 0) {
		// To the end of the atlas, wherever it was.
		Ref<TextureAtlasEntry> entry = p_table->get_entries()[index];
		const Dictionary before = snapshot(p_table);
		if (entry->get_atlas() != p_atlas) {
			p_table->add_texture(p_path, p_atlas);
		} else {
			p_table->move_entry(p_path, INT32_MAX);
		}
		return snapshot(p_table) != before;
	}
	return add_textures_to(p_table, paths, p_atlas, p_order);
}

bool TextureAtlasDock::remove_atlas_from(const Ref<TextureAtlasTable> &p_table, const StringName &p_name) {
	ERR_FAIL_COND_V(p_table.is_null(), false);
	if (p_table->get_atlas(p_name).is_null() || !p_table->get_atlas_entries(p_name).is_empty()) {
		return false;
	}
	TypedArray<TextureAtlasDefinition> atlases = p_table->get_atlases();
	TypedArray<TextureAtlasDefinition> kept;
	for (int i = 0; i < atlases.size(); i++) {
		Ref<TextureAtlasDefinition> atlas = atlases[i];
		if (atlas.is_valid() && atlas->get_atlas_name() != p_name) {
			kept.push_back(atlas);
		}
	}
	p_table->set_atlases(kept);
	return true;
}

// The table: loaded from the project's path, watched, saved after each change.

void TextureAtlasDock::_load_table() {
	const String path = TextureAtlasTable::get_project_table_path();
	Ref<TextureAtlasTable> loaded;
	if (!path.is_empty() && FileAccess::exists(path)) {
		// The cached instance: the editor plugin and an open Inspector edit the same table.
		loaded = ResourceLoader::load(path, "TextureAtlasTable", ResourceFormatLoader::CACHE_MODE_REUSE);
	}
	set_table(loaded);
}

void TextureAtlasDock::set_table(const Ref<TextureAtlasTable> &p_table) {
	_unwatch();
	table = p_table;
	_watch();
	_refresh();
}

void TextureAtlasDock::_watch() {
	if (table.is_null()) {
		return;
	}
	const Callable changed = callable_mp(this, &TextureAtlasDock::_resource_changed);
	watched.push_back(table);
	const TypedArray<TextureAtlasDefinition> atlases = table->get_atlases();
	for (int i = 0; i < atlases.size(); i++) {
		watched.push_back(Ref<Resource>(atlases[i]));
	}
	const TypedArray<TextureAtlasEntry> entries = table->get_entries();
	for (int i = 0; i < entries.size(); i++) {
		watched.push_back(Ref<Resource>(entries[i]));
	}
	for (const Ref<Resource> &resource : watched) {
		if (resource.is_valid() && !resource->is_connected(CoreStringName(changed), changed)) {
			resource->connect(CoreStringName(changed), changed);
		}
	}
}

void TextureAtlasDock::_unwatch() {
	const Callable changed = callable_mp(this, &TextureAtlasDock::_resource_changed);
	for (const Ref<Resource> &resource : watched) {
		if (resource.is_valid() && resource->is_connected(CoreStringName(changed), changed)) {
			resource->disconnect(CoreStringName(changed), changed);
		}
	}
	watched.clear();
}

void TextureAtlasDock::_resource_changed() {
	// Many setters fire for one edit: saved and shown once, after them.
	if (!save_queued) {
		save_queued = true;
		callable_mp(this, &TextureAtlasDock::_save_and_refresh).call_deferred();
	}
}

void TextureAtlasDock::_save_and_refresh() {
	save_queued = false;
	if (table.is_null()) {
		return;
	}
	const String path = TextureAtlasTable::get_project_table_path();
	if (!path.is_empty() && table->get_path() == path) {
		const Error err = ResourceSaver::save(table, path);
		ERR_FAIL_COND_MSG(err != OK, vformat("Couldn't save the atlas table \"%s\".", path));
	}
	// Atlases or entries may have come or gone.
	_unwatch();
	_watch();
	_refresh();
}

// What the dock shows.

void TextureAtlasDock::_refresh() {
	if (!tree) {
		return;
	}
	const bool has_table = table.is_valid();
	no_table_label->set_visible(!has_table);
	create_table_button->set_visible(!has_table);
	tree->set_visible(has_table);

	// Keep what was picked.
	Array picked;
	if (TreeItem *selected = tree->get_selected()) {
		picked = selected->get_metadata(0);
	}

	tree->clear();
	if (!has_table) {
		_update_buttons();
		return;
	}
	TreeItem *root = tree->create_item();
	TreeItem *to_select = nullptr;
	const TypedArray<TextureAtlasDefinition> atlases = table->get_atlases();
	for (int i = 0; i < atlases.size(); i++) {
		Ref<TextureAtlasDefinition> atlas = atlases[i];
		if (atlas.is_null()) {
			continue;
		}
		const StringName name = atlas->get_atlas_name();
		TreeItem *atlas_item = tree->create_item(root);
		const String layout = atlas->get_layout() == TextureAtlasDefinition::LAYOUT_PAGED ? TTR("paged") : TTR("plain");
		const TypedArray<TextureAtlasEntry> entries = table->get_atlas_entries(name);
		atlas_item->set_text(0, vformat("%s (%s, %d)", name, layout, entries.size()));
		atlas_item->set_icon(0, get_editor_theme_icon(SNAME("AtlasTexture")));
		Array atlas_meta;
		atlas_meta.push_back("atlas");
		atlas_meta.push_back(name);
		atlas_item->set_metadata(0, atlas_meta);
		if (picked == atlas_meta) {
			to_select = atlas_item;
		}
		for (int j = 0; j < entries.size(); j++) {
			Ref<TextureAtlasEntry> entry = entries[j];
			TreeItem *item = tree->create_item(atlas_item);
			const String path = entry->get_texture_path();
			item->set_text(0, entry->is_missing() ? vformat(TTR("%s (missing)"), path.get_file()) : path.get_file());
			item->set_tooltip_text(0, path);
			item->set_icon(0, get_editor_theme_icon(entry->is_missing() ? SNAME("NodeWarning") : SNAME("ImageTexture")));
			if (entry->is_missing()) {
				item->set_custom_color(0, get_theme_color(SNAME("warning_color"), EditorStringName(Editor)));
			}
			Array entry_meta;
			entry_meta.push_back("entry");
			entry_meta.push_back(path);
			item->set_metadata(0, entry_meta);
			if (picked == entry_meta) {
				to_select = item;
			}
		}
	}
	if (to_select) {
		to_select->select(0);
	}
	_update_buttons();
}

void TextureAtlasDock::_update_buttons() {
	if (!add_atlas_button) {
		return;
	}
	const bool has_table = table.is_valid();
	atlas_name_edit->set_editable(has_table);
	atlas_layout_option->set_disabled(!has_table);
	const String name = atlas_name_edit->get_text().strip_edges();
	add_atlas_button->set_disabled(!has_table || name.is_empty() || table->get_atlas(name).is_valid());

	bool can_remove = false;
	String why;
	if (TreeItem *selected = has_table ? tree->get_selected() : nullptr) {
		const Array meta = selected->get_metadata(0);
		if (String(meta[0]) == "entry") {
			can_remove = true;
		} else if (table->get_atlas_entries(meta[1]).is_empty()) {
			can_remove = true;
		} else {
			why = TTR("An atlas with textures can't be removed: remove or move its textures first.");
		}
	}
	remove_button->set_disabled(!can_remove);
	remove_button->set_tooltip_text(why.is_empty() ? TTR("Remove the selected atlas or texture from the table.") : why);
}

// Undo and redo.

void TextureAtlasDock::_restore(const Dictionary &p_snapshot) {
	restore(table, p_snapshot);
	_resource_changed();
}

void TextureAtlasDock::_commit(const String &p_action, const Dictionary &p_before) {
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	_resource_changed();
	if (!undo_redo) {
		return;
	}
	// Done already; the action only remembers both states.
	undo_redo->create_action(p_action, UndoRedo::MERGE_DISABLE, table.ptr());
	undo_redo->add_do_method(this, "_restore", snapshot(table));
	undo_redo->add_undo_method(this, "_restore", p_before);
	undo_redo->commit_action(false);
}

// The buttons.

void TextureAtlasDock::_create_table() {
	const String path = TextureAtlasTable::get_project_table_path();
	ERR_FAIL_COND_MSG(path.is_empty(), "Set rendering/textures/atlas/table_path to where the atlas table goes.");
	if (!FileAccess::exists(path)) {
		Ref<TextureAtlasTable> fresh;
		fresh.instantiate();
		const Error err = ResourceSaver::save(fresh, path);
		ERR_FAIL_COND_MSG(err != OK, vformat("Couldn't make the atlas table \"%s\".", path));
	}
	_load_table();
}

void TextureAtlasDock::_add_atlas() {
	const String name = atlas_name_edit->get_text().strip_edges();
	if (table.is_null() || name.is_empty() || table->get_atlas(name).is_valid()) {
		return;
	}
	const Dictionary before = snapshot(table);
	table->add_atlas(name, TextureAtlasDefinition::Layout(atlas_layout_option->get_selected_id()));
	atlas_name_edit->clear();
	_commit(TTR("Add Texture Atlas"), before);
}

void TextureAtlasDock::_remove_selected() {
	TreeItem *selected = tree->get_selected();
	if (table.is_null() || !selected) {
		return;
	}
	const Array meta = selected->get_metadata(0);
	const Dictionary before = snapshot(table);
	if (String(meta[0]) == "entry") {
		if (table->remove_texture(meta[1])) {
			_commit(TTR("Remove Texture from Atlas"), before);
		}
	} else if (remove_atlas_from(table, meta[1])) {
		_commit(TTR("Remove Texture Atlas"), before);
	}
}

void TextureAtlasDock::_item_selected() {
	_update_buttons();
	TreeItem *selected = tree->get_selected();
	EditorNode *editor = EditorNode::get_singleton();
	if (table.is_null() || !selected || !editor) {
		return;
	}
	// The Inspector edits the picked atlas or texture; its changes come back
	// through their "changed" signals and are saved with the table.
	const Array meta = selected->get_metadata(0);
	if (String(meta[0]) == "atlas") {
		Ref<TextureAtlasDefinition> atlas = table->get_atlas(meta[1]);
		if (atlas.is_valid()) {
			editor->push_item(atlas.ptr(), "", true);
		}
	} else {
		const int index = table->find_entry(meta[1]);
		if (index >= 0) {
			Ref<TextureAtlasEntry> entry = table->get_entries()[index];
			editor->push_item(entry.ptr(), "", true);
		}
	}
}

void TextureAtlasDock::_name_text_changed(const String &p_text) {
	_update_buttons();
}

// Drag and drop.

Variant TextureAtlasDock::get_drag_data_fw(const Point2 &p_point, Control *p_from) {
	TreeItem *item = tree->get_item_at_position(p_point);
	if (!item) {
		return Variant();
	}
	const Array meta = item->get_metadata(0);
	if (String(meta[0]) != "entry") {
		return Variant();
	}
	PackedStringArray paths;
	paths.push_back(meta[1]);
	Dictionary drag;
	drag["type"] = ENTRIES_DRAG_TYPE;
	drag["paths"] = paths;

	Label *preview = memnew(Label);
	preview->set_text(String(meta[1]).get_file());
	set_drag_preview(preview);
	return drag;
}

bool TextureAtlasDock::_drop_target(const Point2 &p_point, StringName &r_atlas, int &r_order) const {
	if (table.is_null()) {
		return false;
	}
	TreeItem *item = tree->get_item_at_position(p_point);
	if (!item) {
		// Below the list: the end of the last atlas.
		const TypedArray<TextureAtlasDefinition> atlases = table->get_atlases();
		if (atlases.is_empty()) {
			return false;
		}
		Ref<TextureAtlasDefinition> last = atlases[atlases.size() - 1];
		r_atlas = last->get_atlas_name();
		r_order = -1;
		return true;
	}
	const Array meta = item->get_metadata(0);
	const int section = tree->get_drop_section_at_position(p_point);
	if (String(meta[0]) == "atlas") {
		r_atlas = meta[1];
		// On the atlas: its end; just below its name: its start.
		r_order = section > 0 ? 0 : -1;
		return true;
	}
	const int index = table->find_entry(meta[1]);
	if (index < 0) {
		return false;
	}
	Ref<TextureAtlasEntry> entry = table->get_entries()[index];
	r_atlas = entry->get_atlas();
	r_order = entry->get_order() + (section > 0 ? 1 : 0);
	return true;
}

bool TextureAtlasDock::can_drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from) const {
	const Dictionary dropped = p_data;
	const String type = dropped.get("type", "");
	if (type != "files" && type != "files_and_dirs" && type != ENTRIES_DRAG_TYPE) {
		return false;
	}
	tree->set_drop_mode_flags(Tree::DROP_MODE_INBETWEEN | Tree::DROP_MODE_ON_ITEM);
	StringName atlas;
	int order = -1;
	if (!_drop_target(p_point, atlas, order)) {
		return false;
	}
	if (type == ENTRIES_DRAG_TYPE) {
		return true;
	}
	// From the FileSystem dock: at least one texture.
	const PackedStringArray files = dropped.get("files", PackedStringArray());
	for (const String &file : files) {
		if (ClassDB::is_parent_class(ResourceLoader::get_resource_type(file), "Texture2D")) {
			return true;
		}
	}
	return false;
}

void TextureAtlasDock::drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from) {
	const Dictionary dropped = p_data;
	StringName atlas;
	int order = -1;
	if (!_drop_target(p_point, atlas, order)) {
		return;
	}
	const Dictionary before = snapshot(table);
	if (String(dropped.get("type", "")) == ENTRIES_DRAG_TYPE) {
		const PackedStringArray paths = dropped.get("paths", PackedStringArray());
		bool changed = false;
		for (const String &path : paths) {
			changed = move_texture_to(table, path, atlas, order) || changed;
		}
		if (changed) {
			_commit(TTR("Move Texture in Atlas"), before);
		}
		return;
	}
	PackedStringArray textures;
	const PackedStringArray files = dropped.get("files", PackedStringArray());
	for (const String &file : files) {
		if (ClassDB::is_parent_class(ResourceLoader::get_resource_type(file), "Texture2D")) {
			textures.push_back(file);
		}
	}
	if (add_textures_to(table, textures, atlas, order)) {
		_commit(TTR("Add Textures to Atlas"), before);
	}
}

void TextureAtlasDock::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			_load_table();
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			add_atlas_button->set_button_icon(get_editor_theme_icon(SNAME("Add")));
			remove_button->set_button_icon(get_editor_theme_icon(SNAME("Remove")));
			_refresh();
		} break;
	}
}

void TextureAtlasDock::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_restore", "snapshot"), &TextureAtlasDock::_restore);
}

TextureAtlasDock::TextureAtlasDock() {
	set_name(TTRC("Texture Atlases"));
	set_icon_name("AtlasTexture");
	set_default_slot(EditorDock::DOCK_SLOT_LEFT_BR);

	VBoxContainer *main_vb = memnew(VBoxContainer);
	add_child(main_vb);

	no_table_label = memnew(Label);
	no_table_label->set_text(TTR("The project has no atlas table yet."));
	no_table_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	main_vb->add_child(no_table_label);
	create_table_button = memnew(Button);
	create_table_button->set_text(TTR("Create the Atlas Table"));
	create_table_button->connect(SceneStringName(pressed), callable_mp(this, &TextureAtlasDock::_create_table));
	main_vb->add_child(create_table_button);

	HBoxContainer *add_hb = memnew(HBoxContainer);
	main_vb->add_child(add_hb);
	atlas_name_edit = memnew(LineEdit);
	atlas_name_edit->set_placeholder(TTR("New atlas name"));
	atlas_name_edit->set_h_size_flags(SIZE_EXPAND_FILL);
	atlas_name_edit->connect(SceneStringName(text_changed), callable_mp(this, &TextureAtlasDock::_name_text_changed));
	atlas_name_edit->connect(SceneStringName(text_submitted), callable_mp(this, &TextureAtlasDock::_add_atlas).unbind(1));
	add_hb->add_child(atlas_name_edit);
	atlas_layout_option = memnew(OptionButton);
	atlas_layout_option->add_item(TTR("Plain"), TextureAtlasDefinition::LAYOUT_PLAIN);
	atlas_layout_option->add_item(TTR("Paged"), TextureAtlasDefinition::LAYOUT_PAGED);
	atlas_layout_option->set_tooltip_text(TTR("Plain: one picture, any size. Paged: fixed-size pages and indexed colours."));
	add_hb->add_child(atlas_layout_option);
	add_atlas_button = memnew(Button);
	add_atlas_button->set_flat(true);
	add_atlas_button->set_tooltip_text(TTR("Add an atlas with this name."));
	add_atlas_button->connect(SceneStringName(pressed), callable_mp(this, &TextureAtlasDock::_add_atlas));
	add_hb->add_child(add_atlas_button);
	remove_button = memnew(Button);
	remove_button->set_flat(true);
	remove_button->connect(SceneStringName(pressed), callable_mp(this, &TextureAtlasDock::_remove_selected));
	add_hb->add_child(remove_button);

	tree = memnew(Tree);
	tree->set_hide_root(true);
	tree->set_v_size_flags(SIZE_EXPAND_FILL);
	tree->set_custom_minimum_size(Size2(0, 150) * EDSCALE);
	tree->set_tooltip_text(TTR("Drop textures from the FileSystem dock onto an atlas; drag them to reorder."));
	tree->connect(SceneStringName(item_selected), callable_mp(this, &TextureAtlasDock::_item_selected));
	tree->connect("nothing_selected", callable_mp(this, &TextureAtlasDock::_update_buttons));
	SET_DRAG_FORWARDING_GCD(tree, TextureAtlasDock);
	main_vb->add_child(tree);
}

TextureAtlasDock::~TextureAtlasDock() {
	_unwatch();
}
