/**************************************************************************/
/*  texture_atlas_table.cpp                                               */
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

#include "texture_atlas_table.h"

#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_uid.h"
#include "core/object/class_db.h"

// TextureAtlasEntry.

void TextureAtlasEntry::set_uid(const String &p_uid) {
	uid = p_uid;
	emit_changed();
}

String TextureAtlasEntry::get_uid() const {
	return uid;
}

void TextureAtlasEntry::set_texture_path(const String &p_path) {
	texture_path = p_path;
	emit_changed();
}

String TextureAtlasEntry::get_texture_path() const {
	return texture_path;
}

void TextureAtlasEntry::set_atlas(const StringName &p_atlas) {
	atlas = p_atlas;
	emit_changed();
}

StringName TextureAtlasEntry::get_atlas() const {
	return atlas;
}

void TextureAtlasEntry::set_order(int p_order) {
	order = p_order;
	emit_changed();
}

int TextureAtlasEntry::get_order() const {
	return order;
}

void TextureAtlasEntry::set_repeat(Repeat p_repeat) {
	repeat = p_repeat;
	emit_changed();
}

TextureAtlasEntry::Repeat TextureAtlasEntry::get_repeat() const {
	return repeat;
}

void TextureAtlasEntry::set_color_depth(ColorDepth p_depth) {
	color_depth = p_depth;
	emit_changed();
}

TextureAtlasEntry::ColorDepth TextureAtlasEntry::get_color_depth() const {
	return color_depth;
}

void TextureAtlasEntry::set_palette(const String &p_palette) {
	palette = p_palette;
	emit_changed();
}

String TextureAtlasEntry::get_palette() const {
	return palette;
}

void TextureAtlasEntry::set_page(int p_page) {
	page = p_page;
	emit_changed();
}

int TextureAtlasEntry::get_page() const {
	return page;
}

void TextureAtlasEntry::set_place(const Vector2i &p_place) {
	place = p_place;
	emit_changed();
}

Vector2i TextureAtlasEntry::get_place() const {
	return place;
}

void TextureAtlasEntry::set_palette_place(const Vector2i &p_place) {
	palette_place = p_place;
	emit_changed();
}

Vector2i TextureAtlasEntry::get_palette_place() const {
	return palette_place;
}

void TextureAtlasEntry::set_missing(bool p_missing) {
	missing = p_missing;
	emit_changed();
}

bool TextureAtlasEntry::is_missing() const {
	return missing;
}

void TextureAtlasEntry::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_uid", "uid"), &TextureAtlasEntry::set_uid);
	ClassDB::bind_method(D_METHOD("get_uid"), &TextureAtlasEntry::get_uid);
	ClassDB::bind_method(D_METHOD("set_texture_path", "path"), &TextureAtlasEntry::set_texture_path);
	ClassDB::bind_method(D_METHOD("get_texture_path"), &TextureAtlasEntry::get_texture_path);
	ClassDB::bind_method(D_METHOD("set_atlas", "atlas"), &TextureAtlasEntry::set_atlas);
	ClassDB::bind_method(D_METHOD("get_atlas"), &TextureAtlasEntry::get_atlas);
	ClassDB::bind_method(D_METHOD("set_order", "order"), &TextureAtlasEntry::set_order);
	ClassDB::bind_method(D_METHOD("get_order"), &TextureAtlasEntry::get_order);
	ClassDB::bind_method(D_METHOD("set_repeat", "repeat"), &TextureAtlasEntry::set_repeat);
	ClassDB::bind_method(D_METHOD("get_repeat"), &TextureAtlasEntry::get_repeat);
	ClassDB::bind_method(D_METHOD("set_color_depth", "depth"), &TextureAtlasEntry::set_color_depth);
	ClassDB::bind_method(D_METHOD("get_color_depth"), &TextureAtlasEntry::get_color_depth);
	ClassDB::bind_method(D_METHOD("set_palette", "palette"), &TextureAtlasEntry::set_palette);
	ClassDB::bind_method(D_METHOD("get_palette"), &TextureAtlasEntry::get_palette);
	ClassDB::bind_method(D_METHOD("set_page", "page"), &TextureAtlasEntry::set_page);
	ClassDB::bind_method(D_METHOD("get_page"), &TextureAtlasEntry::get_page);
	ClassDB::bind_method(D_METHOD("set_place", "place"), &TextureAtlasEntry::set_place);
	ClassDB::bind_method(D_METHOD("get_place"), &TextureAtlasEntry::get_place);
	ClassDB::bind_method(D_METHOD("set_palette_place", "place"), &TextureAtlasEntry::set_palette_place);
	ClassDB::bind_method(D_METHOD("get_palette_place"), &TextureAtlasEntry::get_palette_place);
	ClassDB::bind_method(D_METHOD("set_missing", "missing"), &TextureAtlasEntry::set_missing);
	ClassDB::bind_method(D_METHOD("is_missing"), &TextureAtlasEntry::is_missing);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "uid"), "set_uid", "get_uid");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "texture_path", PROPERTY_HINT_FILE), "set_texture_path", "get_texture_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "atlas"), "set_atlas", "get_atlas");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "order"), "set_order", "get_order");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "repeat", PROPERTY_HINT_ENUM, "Auto,Clamp,Repeat"), "set_repeat", "get_repeat");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "color_depth", PROPERTY_HINT_ENUM, "16-bit,8-bit Indexed,4-bit Indexed"), "set_color_depth", "get_color_depth");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "palette", PROPERTY_HINT_FILE), "set_palette", "get_palette");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "page", PROPERTY_HINT_RANGE, "-1,31,1"), "set_page", "get_page");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2I, "place"), "set_place", "get_place");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2I, "palette_place"), "set_palette_place", "get_palette_place");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "missing"), "set_missing", "is_missing");

	BIND_ENUM_CONSTANT(REPEAT_AUTO);
	BIND_ENUM_CONSTANT(REPEAT_CLAMP);
	BIND_ENUM_CONSTANT(REPEAT_ENABLED);
	BIND_ENUM_CONSTANT(COLOR_DEPTH_16_BIT);
	BIND_ENUM_CONSTANT(COLOR_DEPTH_8_BIT_INDEXED);
	BIND_ENUM_CONSTANT(COLOR_DEPTH_4_BIT_INDEXED);
}

// TextureAtlasDefinition.

void TextureAtlasDefinition::set_atlas_name(const StringName &p_name) {
	atlas_name = p_name;
	emit_changed();
}

StringName TextureAtlasDefinition::get_atlas_name() const {
	return atlas_name;
}

void TextureAtlasDefinition::set_layout(Layout p_layout) {
	layout = p_layout;
	emit_changed();
}

TextureAtlasDefinition::Layout TextureAtlasDefinition::get_layout() const {
	return layout;
}

void TextureAtlasDefinition::set_padding(int p_padding) {
	padding = MAX(p_padding, 0);
	emit_changed();
}

int TextureAtlasDefinition::get_padding() const {
	return padding;
}

void TextureAtlasDefinition::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_atlas_name", "name"), &TextureAtlasDefinition::set_atlas_name);
	ClassDB::bind_method(D_METHOD("get_atlas_name"), &TextureAtlasDefinition::get_atlas_name);
	ClassDB::bind_method(D_METHOD("set_layout", "layout"), &TextureAtlasDefinition::set_layout);
	ClassDB::bind_method(D_METHOD("get_layout"), &TextureAtlasDefinition::get_layout);
	ClassDB::bind_method(D_METHOD("set_padding", "padding"), &TextureAtlasDefinition::set_padding);
	ClassDB::bind_method(D_METHOD("get_padding"), &TextureAtlasDefinition::get_padding);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "atlas_name"), "set_atlas_name", "get_atlas_name");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "layout", PROPERTY_HINT_ENUM, "Plain,Paged"), "set_layout", "get_layout");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding", PROPERTY_HINT_RANGE, "0,16,1"), "set_padding", "get_padding");

	BIND_ENUM_CONSTANT(LAYOUT_PLAIN);
	BIND_ENUM_CONSTANT(LAYOUT_PAGED);
}

// TextureAtlasTable.

String TextureAtlasTable::get_project_table_path() {
	return GLOBAL_GET("rendering/textures/atlas/table_path");
}

String TextureAtlasTable::_uid_text_for_path(const String &p_path) {
	const ResourceUID::ID id = ResourceLoader::get_resource_uid(p_path);
	if (id == ResourceUID::INVALID_ID) {
		return String();
	}
	return ResourceUID::get_singleton()->id_to_text(id);
}

void TextureAtlasTable::set_atlases(const TypedArray<TextureAtlasDefinition> &p_atlases) {
	atlases = p_atlases;
	emit_changed();
}

TypedArray<TextureAtlasDefinition> TextureAtlasTable::get_atlases() const {
	return atlases;
}

void TextureAtlasTable::set_entries(const TypedArray<TextureAtlasEntry> &p_entries) {
	entries = p_entries;
	emit_changed();
}

TypedArray<TextureAtlasEntry> TextureAtlasTable::get_entries() const {
	return entries;
}

Ref<TextureAtlasDefinition> TextureAtlasTable::get_atlas(const StringName &p_name) const {
	for (int i = 0; i < atlases.size(); i++) {
		Ref<TextureAtlasDefinition> atlas = atlases[i];
		if (atlas.is_valid() && atlas->get_atlas_name() == p_name) {
			return atlas;
		}
	}
	return Ref<TextureAtlasDefinition>();
}

Ref<TextureAtlasDefinition> TextureAtlasTable::add_atlas(const StringName &p_name, TextureAtlasDefinition::Layout p_layout) {
	Ref<TextureAtlasDefinition> atlas = get_atlas(p_name);
	if (atlas.is_valid()) {
		return atlas;
	}
	atlas.instantiate();
	atlas->set_atlas_name(p_name);
	atlas->set_layout(p_layout);
	atlases.push_back(atlas);
	emit_changed();
	return atlas;
}

int TextureAtlasTable::find_entry(const String &p_path) const {
	const String uid_text = _uid_text_for_path(p_path);
	if (!uid_text.is_empty()) {
		for (int i = 0; i < entries.size(); i++) {
			Ref<TextureAtlasEntry> entry = entries[i];
			if (entry.is_valid() && entry->get_uid() == uid_text) {
				return i;
			}
		}
	}
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		if (entry.is_valid() && entry->get_texture_path() == p_path) {
			return i;
		}
	}
	return -1;
}

String TextureAtlasTable::resolve_entry(int p_index, bool p_write_back) {
	ERR_FAIL_INDEX_V(p_index, entries.size(), String());
	Ref<TextureAtlasEntry> entry = entries[p_index];
	ERR_FAIL_COND_V(entry.is_null(), String());

	String uid_path;
	if (!entry->get_uid().is_empty()) {
		const ResourceUID::ID id = ResourceUID::get_singleton()->text_to_id(entry->get_uid());
		if (id != ResourceUID::INVALID_ID && ResourceUID::get_singleton()->has_id(id)) {
			uid_path = ResourceUID::get_singleton()->get_id_path(id);
		}
	}

	const String path = entry->get_texture_path();
	String found;
	if (!uid_path.is_empty() && uid_path == path && FileAccess::exists(path)) {
		found = path;
	} else if (!path.is_empty() && FileAccess::exists(path)) {
		// The UID is lost or now names another file: the path wins.
		found = path;
	} else if (!uid_path.is_empty() && FileAccess::exists(uid_path)) {
		// Moved where the editor didn't see it, with its UID.
		found = uid_path;
	}

	if (p_write_back) {
		if (found.is_empty()) {
			if (!entry->is_missing()) {
				entry->set_missing(true);
			}
		} else {
			if (entry->get_texture_path() != found) {
				entry->set_texture_path(found);
			}
			const String uid_text = _uid_text_for_path(found);
			if (!uid_text.is_empty() && entry->get_uid() != uid_text) {
				entry->set_uid(uid_text);
			}
			if (entry->is_missing()) {
				entry->set_missing(false);
			}
		}
	}
	return found;
}

Ref<TextureAtlasEntry> TextureAtlasTable::add_texture(const String &p_path, const StringName &p_atlas) {
	const int existing = find_entry(p_path);
	Ref<TextureAtlasEntry> entry;
	StringName old_atlas;
	if (existing >= 0) {
		entry = entries[existing];
		if (entry->get_atlas() == p_atlas) {
			return entry;
		}
		old_atlas = entry->get_atlas();
	} else {
		entry.instantiate();
		entry->set_texture_path(p_path);
		entry->set_uid(_uid_text_for_path(p_path));
		entries.push_back(entry);
	}
	if (get_atlas(p_atlas).is_null()) {
		add_atlas(p_atlas);
	}
	// Last in its new atlas's list.
	entry->set_order(INT32_MAX);
	entry->set_atlas(p_atlas);
	entry->set_order(get_atlas_entries(p_atlas).size() - 1);
	if (existing >= 0) {
		// Close the gap in the atlas it left.
		TypedArray<TextureAtlasEntry> rest = get_atlas_entries(old_atlas);
		for (int i = 0; i < rest.size(); i++) {
			Ref<TextureAtlasEntry> other = rest[i];
			if (other->get_order() != i) {
				other->set_order(i);
			}
		}
	}
	emit_changed();
	return entry;
}

bool TextureAtlasTable::remove_texture(const String &p_path) {
	const int index = find_entry(p_path);
	if (index < 0) {
		return false;
	}
	Ref<TextureAtlasEntry> entry = entries[index];
	const StringName atlas = entry->get_atlas();
	entries.remove_at(index);
	// Close the gap in its atlas's order.
	TypedArray<TextureAtlasEntry> rest = get_atlas_entries(atlas);
	for (int i = 0; i < rest.size(); i++) {
		Ref<TextureAtlasEntry> other = rest[i];
		if (other->get_order() != i) {
			other->set_order(i);
		}
	}
	emit_changed();
	return true;
}

TypedArray<TextureAtlasEntry> TextureAtlasTable::get_atlas_entries(const StringName &p_atlas) const {
	Vector<Ref<TextureAtlasEntry>> list;
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		if (entry.is_valid() && entry->get_atlas() == p_atlas) {
			list.push_back(entry);
		}
	}
	// A stable sort by order: equal orders keep the table's order.
	for (int i = 1; i < list.size(); i++) {
		Ref<TextureAtlasEntry> key = list[i];
		int j = i - 1;
		while (j >= 0 && list[j]->get_order() > key->get_order()) {
			list.write[j + 1] = list[j];
			j--;
		}
		list.write[j + 1] = key;
	}
	TypedArray<TextureAtlasEntry> result;
	for (const Ref<TextureAtlasEntry> &entry : list) {
		result.push_back(entry);
	}
	return result;
}

void TextureAtlasTable::move_entry(const String &p_path, int p_new_order) {
	const int index = find_entry(p_path);
	ERR_FAIL_COND_MSG(index < 0, vformat("No atlas table entry for \"%s\".", p_path));
	Ref<TextureAtlasEntry> moving = entries[index];
	TypedArray<TextureAtlasEntry> list = get_atlas_entries(moving->get_atlas());
	list.erase(moving);
	const int at = CLAMP(p_new_order, 0, list.size());
	list.insert(at, moving);
	for (int i = 0; i < list.size(); i++) {
		Ref<TextureAtlasEntry> entry = list[i];
		if (entry->get_order() != i) {
			entry->set_order(i);
		}
	}
	emit_changed();
}

bool TextureAtlasTable::update_path_after_move(const String &p_old_path, const String &p_new_path) {
	bool changed = false;
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		if (entry.is_valid() && entry->get_texture_path() == p_old_path) {
			entry->set_texture_path(p_new_path);
			const String uid_text = _uid_text_for_path(p_new_path);
			if (!uid_text.is_empty() && entry->get_uid() != uid_text) {
				entry->set_uid(uid_text);
			}
			if (entry->is_missing()) {
				entry->set_missing(false);
			}
			changed = true;
		}
	}
	if (changed) {
		emit_changed();
	}
	return changed;
}

bool TextureAtlasTable::mark_missing(const String &p_path) {
	bool changed = false;
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		if (entry.is_valid() && entry->get_texture_path() == p_path && !entry->is_missing()) {
			entry->set_missing(true);
			changed = true;
		}
	}
	if (changed) {
		emit_changed();
	}
	return changed;
}

bool TextureAtlasTable::mark_folder_missing(const String &p_folder) {
	const String folder = p_folder.ends_with("/") ? p_folder : p_folder + "/";
	bool changed = false;
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		if (entry.is_valid() && entry->get_texture_path().begins_with(folder) && !entry->is_missing()) {
			entry->set_missing(true);
			changed = true;
		}
	}
	if (changed) {
		emit_changed();
	}
	return changed;
}

PackedStringArray TextureAtlasTable::get_missing_paths() {
	PackedStringArray missing;
	for (int i = 0; i < entries.size(); i++) {
		if (resolve_entry(i, false).is_empty()) {
			Ref<TextureAtlasEntry> entry = entries[i];
			missing.push_back(entry->get_texture_path());
		}
	}
	return missing;
}

void TextureAtlasTable::_bind_methods() {
	ClassDB::bind_static_method("TextureAtlasTable", D_METHOD("get_project_table_path"), &TextureAtlasTable::get_project_table_path);
	ClassDB::bind_method(D_METHOD("set_atlases", "atlases"), &TextureAtlasTable::set_atlases);
	ClassDB::bind_method(D_METHOD("get_atlases"), &TextureAtlasTable::get_atlases);
	ClassDB::bind_method(D_METHOD("set_entries", "entries"), &TextureAtlasTable::set_entries);
	ClassDB::bind_method(D_METHOD("get_entries"), &TextureAtlasTable::get_entries);
	ClassDB::bind_method(D_METHOD("get_atlas", "name"), &TextureAtlasTable::get_atlas);
	ClassDB::bind_method(D_METHOD("add_atlas", "name", "layout"), &TextureAtlasTable::add_atlas, DEFVAL(TextureAtlasDefinition::LAYOUT_PLAIN));
	ClassDB::bind_method(D_METHOD("find_entry", "path"), &TextureAtlasTable::find_entry);
	ClassDB::bind_method(D_METHOD("resolve_entry", "index", "write_back"), &TextureAtlasTable::resolve_entry, DEFVAL(true));
	ClassDB::bind_method(D_METHOD("add_texture", "path", "atlas"), &TextureAtlasTable::add_texture);
	ClassDB::bind_method(D_METHOD("remove_texture", "path"), &TextureAtlasTable::remove_texture);
	ClassDB::bind_method(D_METHOD("get_atlas_entries", "atlas"), &TextureAtlasTable::get_atlas_entries);
	ClassDB::bind_method(D_METHOD("move_entry", "path", "new_order"), &TextureAtlasTable::move_entry);
	ClassDB::bind_method(D_METHOD("update_path_after_move", "old_path", "new_path"), &TextureAtlasTable::update_path_after_move);
	ClassDB::bind_method(D_METHOD("mark_missing", "path"), &TextureAtlasTable::mark_missing);
	ClassDB::bind_method(D_METHOD("mark_folder_missing", "folder"), &TextureAtlasTable::mark_folder_missing);
	ClassDB::bind_method(D_METHOD("get_missing_paths"), &TextureAtlasTable::get_missing_paths);

	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "atlases", PROPERTY_HINT_ARRAY_TYPE, "TextureAtlasDefinition"), "set_atlases", "get_atlases");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "entries", PROPERTY_HINT_ARRAY_TYPE, "TextureAtlasEntry"), "set_entries", "get_entries");
}
