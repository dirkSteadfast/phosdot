/**************************************************************************/
/*  test_texture_atlas_dock.h                                             */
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

#ifdef TOOLS_ENABLED

#include "../editor/texture_atlas_dock.h"
#include "../texture_atlas_table.h"

#include "tests/test_macros.h"

namespace TestTextureAtlasDock {

// The atlas's textures as their paths, in order.
static String listed(const Ref<TextureAtlasTable> &p_table, const StringName &p_atlas) {
	PackedStringArray names;
	const TypedArray<TextureAtlasEntry> entries = p_table->get_atlas_entries(p_atlas);
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		names.push_back(entry->get_texture_path().get_file().get_basename());
	}
	return String(",").join(names);
}

static PackedStringArray paths(const Vector<String> &p_names) {
	PackedStringArray result;
	for (const String &name : p_names) {
		result.push_back("res://dock_test/" + name + ".png");
	}
	return result;
}

static Ref<TextureAtlasTable> make_table() {
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_atlas("menu");
	table->add_atlas("hud", TextureAtlasDefinition::LAYOUT_PAGED);
	TextureAtlasDock::add_textures_to(table, paths({ "a", "b", "c", "d" }), "menu");
	TextureAtlasDock::add_textures_to(table, paths({ "x", "y" }), "hud");
	return table;
}

TEST_CASE("[TextureAtlasDock] Textures dropped at a place in an atlas's list") {
	Ref<TextureAtlasTable> table = make_table();
	CHECK(listed(table, "menu") == "a,b,c,d");
	CHECK(listed(table, "hud") == "x,y");

	// Two new ones dropped between a and b, in the order they came.
	CHECK(TextureAtlasDock::add_textures_to(table, paths({ "e", "f" }), "menu", 1));
	CHECK(listed(table, "menu") == "a,e,f,b,c,d");

	// One from another atlas dropped at the start: it leaves that atlas's list.
	CHECK(TextureAtlasDock::add_textures_to(table, paths({ "y" }), "menu", 0));
	CHECK(listed(table, "menu") == "y,a,e,f,b,c,d");
	CHECK(listed(table, "hud") == "x");

	// Dropped at no place: the end. Dropping it again where it is changes nothing.
	CHECK(TextureAtlasDock::add_textures_to(table, paths({ "g" }), "menu"));
	CHECK(listed(table, "menu") == "y,a,e,f,b,c,d,g");
	CHECK_FALSE(TextureAtlasDock::add_textures_to(table, paths({ "g" }), "menu"));
	CHECK_FALSE(TextureAtlasDock::add_textures_to(table, PackedStringArray(), "menu"));
}

TEST_CASE("[TextureAtlasDock] Dragging a texture counts places in the list before the move") {
	Ref<TextureAtlasTable> table = make_table();

	// a dropped between c and d (place 3 of a,b,c,d) lands there.
	CHECK(TextureAtlasDock::move_texture_to(table, paths({ "a" })[0], "menu", 3));
	CHECK(listed(table, "menu") == "b,c,a,d");
	// d dropped above b (place 0).
	CHECK(TextureAtlasDock::move_texture_to(table, paths({ "d" })[0], "menu", 0));
	CHECK(listed(table, "menu") == "d,b,c,a");
	// Onto its own place: nothing changes.
	CHECK_FALSE(TextureAtlasDock::move_texture_to(table, paths({ "b" })[0], "menu", 1));
	CHECK_FALSE(TextureAtlasDock::move_texture_to(table, paths({ "b" })[0], "menu", 2));
	// To the end, and to another atlas's end.
	CHECK(TextureAtlasDock::move_texture_to(table, paths({ "d" })[0], "menu", -1));
	CHECK(listed(table, "menu") == "b,c,a,d");
	CHECK(TextureAtlasDock::move_texture_to(table, paths({ "c" })[0], "hud", -1));
	CHECK(listed(table, "menu") == "b,a,d");
	CHECK(listed(table, "hud") == "x,y,c");
	// Orders are 0, 1, 2, ... in both.
	const TypedArray<TextureAtlasEntry> hud = table->get_atlas_entries("hud");
	for (int i = 0; i < hud.size(); i++) {
		CHECK(Ref<TextureAtlasEntry>(hud[i])->get_order() == i);
	}
	// A texture not in the table isn't added by a move.
	CHECK_FALSE(TextureAtlasDock::move_texture_to(table, paths({ "z" })[0], "menu", 0));
}

TEST_CASE("[TextureAtlasDock] Only an empty atlas is removed") {
	Ref<TextureAtlasTable> table = make_table();
	CHECK_FALSE(TextureAtlasDock::remove_atlas_from(table, "menu"));
	CHECK(table->get_atlases().size() == 2);
	table->remove_texture(paths({ "x" })[0]);
	table->remove_texture(paths({ "y" })[0]);
	CHECK(TextureAtlasDock::remove_atlas_from(table, "hud"));
	CHECK(table->get_atlases().size() == 1);
	CHECK(table->get_atlas("hud").is_null());
	CHECK_FALSE(TextureAtlasDock::remove_atlas_from(table, "hud"));
}

TEST_CASE("[TextureAtlasDock] A snapshot undoes and redoes every kind of edit") {
	Ref<TextureAtlasTable> table = make_table();
	const Dictionary start = TextureAtlasDock::snapshot(table);
	Ref<TextureAtlasEntry> b = table->get_entries()[table->find_entry(paths({ "b" })[0])];

	// Several edits: a move, a move to another atlas, an add, a removal, an atlas added.
	TextureAtlasDock::move_texture_to(table, paths({ "d" })[0], "menu", 0);
	TextureAtlasDock::move_texture_to(table, paths({ "b" })[0], "hud", 1);
	TextureAtlasDock::add_textures_to(table, paths({ "n" }), "menu", 2);
	table->remove_texture(paths({ "c" })[0]);
	table->add_atlas("extra");
	const Dictionary edited = TextureAtlasDock::snapshot(table);
	CHECK(listed(table, "menu") == "d,a,n");
	CHECK(listed(table, "hud") == "x,b,y");

	TextureAtlasDock::restore(table, start);
	CHECK(listed(table, "menu") == "a,b,c,d");
	CHECK(listed(table, "hud") == "x,y");
	CHECK(table->get_atlases().size() == 2);
	CHECK(table->find_entry(paths({ "n" })[0]) < 0);
	// The same entry object back in its place, so an open Inspector still edits the table's.
	CHECK(Ref<TextureAtlasEntry>(table->get_entries()[table->find_entry(paths({ "b" })[0])]) == b);
	CHECK(TextureAtlasDock::snapshot(table) == start);

	// An edit after an undo leaves the kept snapshot as it was.
	TextureAtlasDock::add_textures_to(table, paths({ "m" }), "menu");
	TextureAtlasDock::restore(table, start);
	CHECK(listed(table, "menu") == "a,b,c,d");

	TextureAtlasDock::restore(table, edited);
	CHECK(listed(table, "menu") == "d,a,n");
	CHECK(listed(table, "hud") == "x,b,y");
	CHECK(table->get_atlas("extra").is_valid());
	CHECK(TextureAtlasDock::snapshot(table) == edited);
}

} // namespace TestTextureAtlasDock

#endif // TOOLS_ENABLED
