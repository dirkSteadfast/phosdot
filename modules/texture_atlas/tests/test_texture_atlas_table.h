/**************************************************************************/
/*  test_texture_atlas_table.h                                            */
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

#pragma once

#include "../texture_atlas_table.h"

#include "core/io/file_access.h"
#include "core/io/resource_uid.h"
#include "tests/test_macros.h"
#include "tests/test_utils.h"

namespace TestTextureAtlasTable {

static PackedStringArray atlas_paths(const Ref<TextureAtlasTable> &p_table, const StringName &p_atlas) {
	PackedStringArray paths;
	TypedArray<TextureAtlasEntry> list = p_table->get_atlas_entries(p_atlas);
	for (int i = 0; i < list.size(); i++) {
		Ref<TextureAtlasEntry> entry = list[i];
		paths.push_back(entry->get_texture_path());
	}
	return paths;
}

static String make_file(const String &p_name) {
	const String path = TestUtils::get_temp_path(p_name);
	Ref<FileAccess> f = FileAccess::open(path, FileAccess::WRITE);
	f->store_string(p_name);
	return path;
}

TEST_CASE("[TextureAtlasTable] Textures are added to an atlas in order") {
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_texture("res://a.png", "menu");
	table->add_texture("res://b.png", "menu");
	table->add_texture("res://c.png", "level");
	table->add_texture("res://d.png", "menu");

	CHECK(table->get_atlases().size() == 2);
	CHECK(table->get_atlas("menu").is_valid());
	CHECK(atlas_paths(table, "menu") == PackedStringArray({ "res://a.png", "res://b.png", "res://d.png" }));
	CHECK(atlas_paths(table, "level") == PackedStringArray({ "res://c.png" }));

	// Adding the same texture again changes nothing.
	table->add_texture("res://b.png", "menu");
	CHECK(table->get_entries().size() == 4);
	CHECK(table->find_entry("res://b.png") == 1);
	CHECK(table->find_entry("res://nowhere.png") == -1);
}

TEST_CASE("[TextureAtlasTable] Reordering, moving between atlases and removing keep the order whole") {
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_texture("res://a.png", "menu");
	table->add_texture("res://b.png", "menu");
	table->add_texture("res://c.png", "menu");

	table->move_entry("res://c.png", 0);
	CHECK(atlas_paths(table, "menu") == PackedStringArray({ "res://c.png", "res://a.png", "res://b.png" }));
	table->move_entry("res://c.png", 99);
	CHECK(atlas_paths(table, "menu") == PackedStringArray({ "res://a.png", "res://b.png", "res://c.png" }));

	table->add_texture("res://a.png", "level");
	CHECK(atlas_paths(table, "menu") == PackedStringArray({ "res://b.png", "res://c.png" }));
	CHECK(atlas_paths(table, "level") == PackedStringArray({ "res://a.png" }));

	CHECK(table->remove_texture("res://b.png"));
	CHECK_FALSE(table->remove_texture("res://b.png"));
	TypedArray<TextureAtlasEntry> menu = table->get_atlas_entries("menu");
	REQUIRE(menu.size() == 1);
	CHECK(Ref<TextureAtlasEntry>(menu[0])->get_order() == 0);
}

TEST_CASE("[TextureAtlasTable] Moves and removals keep the entries in step") {
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_texture("res://ui/a.png", "menu");
	table->add_texture("res://ui/b.png", "menu");

	CHECK(table->update_path_after_move("res://ui/a.png", "res://menu/a.png"));
	CHECK_FALSE(table->update_path_after_move("res://ui/nothing.png", "res://menu/nothing.png"));
	CHECK(table->find_entry("res://menu/a.png") == 0);
	CHECK(table->find_entry("res://ui/a.png") == -1);

	CHECK(table->mark_missing("res://menu/a.png"));
	CHECK(Ref<TextureAtlasEntry>(table->get_entries()[0])->is_missing());
	// A missing entry is kept, and found again when its texture comes back.
	CHECK(table->get_entries().size() == 2);
	CHECK(table->update_path_after_move("res://menu/a.png", "res://menu/a2.png"));
	CHECK_FALSE(Ref<TextureAtlasEntry>(table->get_entries()[0])->is_missing());

	CHECK(table->mark_folder_missing("res://ui"));
	CHECK(Ref<TextureAtlasEntry>(table->get_entries()[1])->is_missing());
	CHECK_FALSE(Ref<TextureAtlasEntry>(table->get_entries()[0])->is_missing());
}

TEST_CASE("[TextureAtlasTable] An entry is found by its UID, then by its path") {
	const String here = make_file("atlas_table_here.png");
	const String moved = make_file("atlas_table_moved.png");
	ResourceUID *uids = ResourceUID::get_singleton();
	const ResourceUID::ID id = uids->create_id();
	uids->add_id(id, moved);

	Ref<TextureAtlasTable> table;
	table.instantiate();

	// The UID leads to the file, and the path is stale: the UID's path is taken.
	Ref<TextureAtlasEntry> by_uid;
	by_uid.instantiate();
	by_uid->set_uid(uids->id_to_text(id));
	by_uid->set_texture_path(TestUtils::get_temp_path("atlas_table_gone.png"));
	// The UID names another file than the path, and the path's file exists: the path wins.
	Ref<TextureAtlasEntry> by_path;
	by_path.instantiate();
	by_path->set_uid(uids->id_to_text(id));
	by_path->set_texture_path(here);
	// Neither leads anywhere: missing.
	Ref<TextureAtlasEntry> lost;
	lost.instantiate();
	lost->set_uid("uid://doesnotexist");
	lost->set_texture_path(TestUtils::get_temp_path("atlas_table_lost.png"));

	TypedArray<TextureAtlasEntry> entries;
	entries.push_back(by_uid);
	entries.push_back(by_path);
	entries.push_back(lost);
	table->set_entries(entries);

	CHECK(table->resolve_entry(0, false) == moved);
	CHECK(by_uid->get_texture_path() != moved); // Not written back.
	CHECK(table->resolve_entry(0) == moved);
	CHECK(by_uid->get_texture_path() == moved);
	CHECK_FALSE(by_uid->is_missing());

	CHECK(table->resolve_entry(1) == here);
	CHECK(by_path->get_texture_path() == here);

	CHECK(table->resolve_entry(2).is_empty());
	CHECK(lost->is_missing());
	CHECK(table->get_missing_paths() == PackedStringArray({ lost->get_texture_path() }));

	uids->remove_id(id);
}

} // namespace TestTextureAtlasTable
