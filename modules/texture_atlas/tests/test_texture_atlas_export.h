/**************************************************************************/
/*  test_texture_atlas_export.h                                           */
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

#include "../editor/texture_atlas_builder.h"
#include "../editor/texture_atlas_export_plugin.h"
#include "../texture_atlas_map.h"
#include "../texture_atlas_table.h"

#include "tests/test_macros.h"
#include "tests/test_utils.h"

namespace TestTextureAtlasExport {

static String make_png(const String &p_name, int p_width, int p_height, const Vector<Color> &p_colors) {
	Ref<Image> image = Image::create_empty(p_width, p_height, false, Image::FORMAT_RGBA8);
	for (int i = 0; i < p_width * p_height; i++) {
		image->set_pixel(i % p_width, i / p_width, p_colors[i % p_colors.size()]);
	}
	const String path = TestUtils::get_temp_path(p_name);
	REQUIRE(image->save_png(path) == OK);
	return path;
}

static int unit_at(const Ref<TextureAtlasMap> &p_map, int p_x, int p_y) {
	const PackedByteArray data = p_map->get_data();
	const int at = (p_y * p_map->get_size().x + p_x) * 2;
	return data[at] | (data[at + 1] << 8);
}

TEST_CASE("[TextureAtlasExport] A paged atlas from the table becomes a map of its picture and places") {
	const Color red(1, 0, 0);
	const Color green(0, 1, 0);
	const String four = make_png("atlas_export_four.png", 4, 2, { red, green });
	const String sixteen = make_png("atlas_export_sixteen.png", 2, 2, { Color(0, 0, 1) });

	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_atlas("menu", TextureAtlasDefinition::LAYOUT_PAGED);
	Ref<TextureAtlasEntry> a = table->add_texture(four, "menu");
	a->set_color_depth(TextureAtlasEntry::COLOR_DEPTH_4_BIT_INDEXED);
	Ref<TextureAtlasEntry> b = table->add_texture(sixteen, "menu");
	b->set_place(Vector2i(512, 0));

	String error;
	Ref<TextureAtlasMap> map = TextureAtlasExportPlugin::build_paged_map(table, "menu", error);
	REQUIRE_MESSAGE(map.is_valid(), error);
	CHECK(map->get_atlas_name() == StringName("menu"));
	CHECK(map->get_size() == Vector2i(TextureAtlasBuilder::PAGED_WIDTH, TextureAtlasBuilder::PAGED_HEIGHT));
	CHECK(map->get_places().size() == 2);
	CHECK(map->has_texture(four));
	CHECK_FALSE(map->has_texture("res://nowhere.png"));

	const Dictionary place = map->get_place(sixteen);
	CHECK(Rect2i(place["rect"]) == Rect2i(512, 0, 2, 2));
	CHECK(unit_at(map, 512, 0) == TextureAtlasBuilder::color_to_unit(Color(0, 0, 1)));

	// The 4-bit texture: two units a row, its palette placed with it.
	const Dictionary p4 = map->get_place(four);
	CHECK(int(p4["palette_size"]) == 16);
	const Rect2i r4 = p4["rect"];
	CHECK(r4.size == Vector2i(1, 2));
	const Vector2i pal = p4["palette_place"];
	const int i0 = unit_at(map, r4.position.x, r4.position.y) & 0xF;
	const int i1 = (unit_at(map, r4.position.x, r4.position.y) >> 4) & 0xF;
	CHECK(unit_at(map, pal.x + i0, pal.y) == TextureAtlasBuilder::color_to_unit(red));
	CHECK(unit_at(map, pal.x + i1, pal.y) == TextureAtlasBuilder::color_to_unit(green));

	const Ref<Image> image = map->get_image();
	REQUIRE(image.is_valid());
	CHECK(image->get_format() == Image::FORMAT_RG8);
	CHECK(image->get_width() == TextureAtlasBuilder::PAGED_WIDTH);

	CHECK(TextureAtlasMap::get_map_path("menu") == "res://.texture_atlas/menu.res");
}

TEST_CASE("[TextureAtlasExport] An atlas that can't be built gives no map and says why") {
	const String one = make_png("atlas_export_one.png", 2, 1, { Color(1, 1, 1) });
	const String two = make_png("atlas_export_two.png", 2, 1, { Color(0, 0, 0) });
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_atlas("clash", TextureAtlasDefinition::LAYOUT_PAGED);
	table->add_texture(one, "clash")->set_place(Vector2i(10, 10));
	table->add_texture(two, "clash")->set_place(Vector2i(11, 10));
	String error;
	ERR_PRINT_OFF;
	Ref<TextureAtlasMap> map = TextureAtlasExportPlugin::build_paged_map(table, "clash", error);
	ERR_PRINT_ON;
	CHECK(map.is_null());
	CHECK(error.contains("clash"));
	CHECK(error.contains("overlaps"));
}

TEST_CASE("[TextureAtlasExport] A paged entry set to repeat gets a texture window; one whose sides can't is left out") {
	const String tiled = make_png("atlas_export_tiled.png", 16, 16, { Color(1, 0, 0), Color(0, 1, 0), Color(0, 0, 1) });
	const String odd = make_png("atlas_export_odd.png", 12, 16, { Color(1, 1, 0) });
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_atlas("floors", TextureAtlasDefinition::LAYOUT_PAGED);
	table->add_texture(tiled, "floors")->set_repeat(TextureAtlasEntry::REPEAT_ENABLED);
	table->add_texture(odd, "floors")->set_repeat(TextureAtlasEntry::REPEAT_ENABLED);
	String error;
	ERR_PRINT_OFF;
	Ref<TextureAtlasMap> map = TextureAtlasExportPlugin::build_paged_map(table, "floors", error);
	ERR_PRINT_ON;
	REQUIRE_MESSAGE(map.is_valid(), error);
	CHECK(map->has_texture(tiled));
	CHECK_FALSE(map->has_texture(odd));
	CHECK(Vector2i(map->get_place(tiled)["window_mask"]) == Vector2i(240, 240));
}

} // namespace TestTextureAtlasExport

#endif // TOOLS_ENABLED
