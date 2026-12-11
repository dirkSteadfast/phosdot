/**************************************************************************/
/*  test_texture_atlas_builder.h                                          */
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

#include "core/io/file_access.h"
#include "servers/rendering/shader_types.h"
#include "tests/test_macros.h"

namespace TestTextureAtlasBuilder {

typedef TextureAtlasEntry::ColorDepth Depth;
static const Depth D4 = TextureAtlasEntry::COLOR_DEPTH_4_BIT_INDEXED;
static const Depth D8 = TextureAtlasEntry::COLOR_DEPTH_8_BIT_INDEXED;
static const Depth D16 = TextureAtlasEntry::COLOR_DEPTH_16_BIT;

static PackedByteArray units_bytes(std::initializer_list<int> p_units) {
	PackedByteArray b;
	for (int u : p_units) {
		b.push_back(u & 0xFF);
		b.push_back((u >> 8) & 0xFF);
	}
	return b;
}

static uint16_t at(const Ref<TextureAtlasBuilder> &p_builder, int p_x, int p_y) {
	return p_builder->get_paged_units()[p_y * TextureAtlasBuilder::PAGED_WIDTH + p_x];
}

TEST_CASE("[TextureAtlasBuilder] Colours become 16-bit units") {
	CHECK(TextureAtlasBuilder::color_to_unit(Color(1, 0, 0)) == 0x001F);
	CHECK(TextureAtlasBuilder::color_to_unit(Color(0, 1, 0)) == 0x03E0);
	CHECK(TextureAtlasBuilder::color_to_unit(Color(0, 0, 1)) == 0x7C00);
	CHECK(TextureAtlasBuilder::color_to_unit(Color(1, 1, 1, 0)) == 0x0000);
	// Opaque black stays drawn.
	CHECK(TextureAtlasBuilder::color_to_unit(Color(0, 0, 0)) == 0x8000);
	// Semi-transparent: the top bit, unless turned off.
	CHECK(TextureAtlasBuilder::color_to_unit(Color(1, 0, 0, 0.5)) == 0x801F);
	CHECK(TextureAtlasBuilder::color_to_unit(Color(1, 0, 0, 0.5), false) == 0x001F);
}

TEST_CASE("[TextureAtlasBuilder] Depths pack their texels into units, the first texel lowest") {
	CHECK(TextureAtlasBuilder::units_wide(64, D4) == 16);
	CHECK(TextureAtlasBuilder::units_wide(64, D8) == 32);
	CHECK(TextureAtlasBuilder::units_wide(64, D16) == 64);
	CHECK(TextureAtlasBuilder::units_wide(5, D4) == 2);

	Vector<uint8_t> indices = { 1, 2, 3, 4, 5 };
	Vector<uint16_t> four = TextureAtlasBuilder::pack_indices(indices, 5, 1, D4);
	REQUIRE(four.size() == 2);
	CHECK(four[0] == 0x4321);
	CHECK(four[1] == 0x0005);
	Vector<uint16_t> eight = TextureAtlasBuilder::pack_indices(indices, 5, 1, D8);
	REQUIRE(eight.size() == 3);
	CHECK(eight[0] == 0x0201);
	CHECK(eight[2] == 0x0005);
}

TEST_CASE("[TextureAtlasBuilder] Fixed places are kept, with their pages and palettes") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	// A 16-bit 2x2 texture at (130, 10): page 2 (x 128), so u starts at 2.
	REQUIRE(b->add_packed_texture("sixteen", units_bytes({ 0x1111, 0x2222, 0x3333, 0x4444 }), 2, 2, D16, PackedByteArray(), Vector2i(130, 10)));
	// A 4-bit 8x1 texture at (520, 300) with its palette at (32, 480).
	PackedByteArray indices;
	for (int i = 0; i < 8; i++) {
		indices.push_back(i);
	}
	REQUIRE(b->add_indexed_texture("four", indices, 8, 1, D4, units_bytes({ 0, 0x001F, 0x03E0, 0x7C00, 0x7FFF, 0x0421, 0x0842, 0x0C63 }), Vector2i(520, 300), -1, Vector2i(32, 480)));
	// An 8-bit texture forced into page 8's window (x 512) though it sits further right.
	PackedByteArray eight;
	eight.push_back(7);
	eight.push_back(9);
	REQUIRE(b->add_indexed_texture("eight", eight, 2, 1, D8, units_bytes({ 0x1234 }), Vector2i(600, 20), 8));
	REQUIRE(b->build_paged() == OK);

	CHECK(at(b, 130, 10) == 0x1111);
	CHECK(at(b, 131, 11) == 0x4444);
	TextureAtlasBuilder::Placed p;
	REQUIRE(b->find_placed("sixteen", p));
	CHECK(p.page == 2);
	CHECK(p.uv_rect == Rect2i(2, 10, 2, 2));

	CHECK(at(b, 520, 300) == 0x3210);
	CHECK(at(b, 521, 300) == 0x7654);
	REQUIRE(b->find_placed("four", p));
	CHECK(p.page == 16 + 8);
	CHECK(p.uv_rect == Rect2i(32, 44, 8, 1));
	CHECK(p.palette_place == Vector2i(32, 480));
	CHECK(p.palette_size == 16);
	CHECK(at(b, 33, 480) == 0x001F);
	CHECK(at(b, 47, 480) == 0x0000);

	REQUIRE(b->find_placed("eight", p));
	CHECK(p.page_origin == Vector2i(512, 0));
	CHECK(p.uv_rect == Rect2i(176, 20, 2, 1));
	CHECK(at(b, 600, 20) == 0x0907);
	// Its palette, placed: 256 units at the bottom row.
	CHECK(p.palette_size == 256);
	CHECK(p.palette_place.y == 511);
	CHECK(at(b, p.palette_place.x, 511) == 0x1234);

	// The pieces: three textures and two palettes, as put.
	CHECK(b->get_piece_list().size() == 5);
	Ref<Image> image = b->get_paged_image();
	REQUIRE(image.is_valid());
	CHECK(image->get_format() == Image::FORMAT_RG8);
	CHECK(image->get_pixel(130, 10).get_r8() == 0x11);
}

TEST_CASE("[TextureAtlasBuilder] Fixed places that clash or leave their window are errors") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	b->add_packed_texture("a", units_bytes({ 1, 2 }), 2, 1, D16, PackedByteArray(), Vector2i(10, 10));
	b->add_packed_texture("b", units_bytes({ 3, 4 }), 2, 1, D16, PackedByteArray(), Vector2i(11, 10));
	CHECK(b->build_paged() == ERR_ALREADY_IN_USE);
	CHECK(b->get_error_text().contains("\"b\""));

	b->clear();
	// 4-bit: the window is 64 units wide, so 8 units at x 60 leave it.
	PackedByteArray idx;
	idx.resize(32);
	idx.fill(1);
	b->add_indexed_texture("wide", idx, 32, 1, D4, units_bytes({ 0, 1 }), Vector2i(60, 0));
	CHECK(b->build_paged() == ERR_PARAMETER_RANGE_ERROR);
}

TEST_CASE("[TextureAtlasBuilder] A fixed palette may lie inside another where their colours agree") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	PackedByteArray big;
	for (int i = 0; i < 256; i++) {
		big.push_back(i & 0xFF);
		big.push_back(0x10);
	}
	PackedByteArray small = big.slice(32 * 2, 48 * 2); // Colours 32-47: the 16 units from x 32 on.
	PackedByteArray one;
	one.push_back(0);
	REQUIRE(b->add_indexed_texture("eight", one, 1, 1, D8, big, Vector2i(640, 0), -1, Vector2i(0, 500)));
	REQUIRE(b->add_indexed_texture("four", one, 1, 1, D4, small, Vector2i(700, 0), -1, Vector2i(32, 500)));
	REQUIRE(b->build_paged() == OK);
	CHECK(at(b, 32, 500) == 0x1020);
	CHECK(at(b, 47, 500) == 0x102F);
	CHECK(at(b, 255, 500) == 0x10FF);

	// Other colours at that place, or a texture under the palette, are errors.
	b->clear();
	PackedByteArray other = small;
	other.set(0, 0x77);
	b->add_indexed_texture("eight", one, 1, 1, D8, big, Vector2i(640, 0), -1, Vector2i(0, 500));
	b->add_indexed_texture("four", one, 1, 1, D4, other, Vector2i(700, 0), -1, Vector2i(32, 500));
	CHECK(b->build_paged() == ERR_ALREADY_IN_USE);
	b->clear();
	b->add_packed_texture("under", units_bytes({ 5 }), 1, 1, D16, PackedByteArray(), Vector2i(40, 500));
	b->add_indexed_texture("four", one, 1, 1, D4, small, Vector2i(700, 0), -1, Vector2i(32, 500));
	CHECK(b->build_paged() == ERR_ALREADY_IN_USE);
}

TEST_CASE("[TextureAtlasBuilder] Auto places: in order, no overlaps, one depth per page column") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	PackedByteArray sixteen;
	sixteen.resize(40 * 40 * 2);
	sixteen.fill(0x11);
	PackedByteArray indices;
	indices.resize(100 * 50);
	indices.fill(3);
	for (int i = 0; i < 6; i++) {
		REQUIRE(b->add_packed_texture(vformat("s%d", i), sixteen, 40, 40, D16));
		REQUIRE(b->add_indexed_texture(vformat("f%d", i), indices, 100, 50, D4, units_bytes({ 0, 0x1F, 0x3E0, 0x7C00 })));
		REQUIRE(b->add_indexed_texture(vformat("e%d", i), indices, 100, 50, D8, units_bytes({ 0, 0x1F, 0x3E0, 0x7C00 })));
	}
	REQUIRE(b->build_paged() == OK);

	const Vector<TextureAtlasBuilder::Placed> &list = b->get_placed_list();
	REQUIRE(list.size() == 18);
	// No two overlap, and each is inside its page's window.
	for (int i = 0; i < list.size(); i++) {
		const TextureAtlasBuilder::Placed &p = list[i];
		CHECK(p.rect.position.x >= p.page_origin.x);
		CHECK(p.uv_rect.get_end().x <= 256);
		CHECK(p.uv_rect.get_end().y <= 256);
		for (int j = i + 1; j < list.size(); j++) {
			CHECK_FALSE(p.rect.intersects(list[j].rect));
		}
	}
	// Each page column holds one depth.
	int depth_of[TextureAtlasBuilder::PAGE_COLUMNS * TextureAtlasBuilder::PAGE_ROWS];
	for (int &d : depth_of) {
		d = -1;
	}
	bool one_depth = true;
	for (const TextureAtlasBuilder::Placed &p : list) {
		for (int y = p.rect.position.y / 256; y <= (p.rect.get_end().y - 1) / 256; y++) {
			for (int x = p.rect.position.x / 64; x <= (p.rect.get_end().x - 1) / 64; x++) {
				int &d = depth_of[y * 16 + x];
				if (d >= 0 && d != int(p.depth)) {
					one_depth = false;
				}
				d = p.depth;
			}
		}
	}
	CHECK(one_depth);
	// The first one added sits at the top-left; the same palette is put once.
	CHECK(list[0].rect.position == Vector2i(0, 0));
	int palettes = 0;
	for (const TextureAtlasBuilder::Piece &piece : b->get_piece_list()) {
		palettes += piece.palette ? 1 : 0;
	}
	CHECK(palettes == 2); // One of 16 colours, one of 256.
	// Each texture's units are where its place says.
	TextureAtlasBuilder::Placed f;
	REQUIRE(b->find_placed("f3", f));
	CHECK(at(b, f.rect.position.x, f.rect.position.y) == 0x3333);
}

TEST_CASE("[TextureAtlasBuilder] A full atlas is an error that says what's in it") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	PackedByteArray big;
	big.resize(256 * 256 * 2);
	for (int i = 0; i < 9; i++) {
		b->add_packed_texture(vformat("big%d", i), big, 256, 256, D16);
	}
	CHECK(b->build_paged() == ERR_OUT_OF_MEMORY);
	CHECK(b->get_error_text().contains("big8"));
	CHECK(b->get_error_text().contains("8 textures"));
}

TEST_CASE("[TextureAtlasBuilder] Images are indexed exactly when they have few colours, and mapped onto a given palette") {
	Ref<Image> image = Image::create_empty(4, 2, false, Image::FORMAT_RGBA8);
	image->set_pixel(0, 0, Color(1, 0, 0));
	image->set_pixel(1, 0, Color(0, 1, 0));
	image->set_pixel(2, 0, Color(1, 0, 0));
	image->set_pixel(3, 0, Color(0, 0, 0, 0));
	image->set_pixel(0, 1, Color(0, 0, 1));
	image->set_pixel(1, 1, Color(0, 0, 1));
	image->set_pixel(2, 1, Color(0, 1, 0));
	image->set_pixel(3, 1, Color(1, 0, 0));

	Vector<uint16_t> palette;
	Vector<uint8_t> indices = TextureAtlasBuilder::index_image(image, 16, Vector<uint16_t>(), palette);
	REQUIRE(palette.size() == 16);
	// Transparent first, then the colours as they appear.
	CHECK(palette[0] == 0x0000);
	CHECK(palette[1] == 0x001F);
	CHECK(palette[2] == 0x03E0);
	CHECK(palette[3] == 0x7C00);
	CHECK(indices == Vector<uint8_t>({ 1, 2, 1, 0, 3, 3, 2, 1 }));

	// Mapped onto a palette: the nearest colour, ties to the lowest index.
	Vector<uint16_t> given = { 0x7C00, 0x001F, 0x001F, 0x03E0 };
	Vector<uint16_t> out;
	indices = TextureAtlasBuilder::index_image(image, 16, given, out);
	CHECK(out == given);
	CHECK(indices[0] == 1);
	CHECK(indices[1] == 3);
	CHECK(indices[4] == 0);

	// More colours than room: reduced to the palette's size.
	Ref<Image> ramp = Image::create_empty(64, 1, false, Image::FORMAT_RGBA8);
	for (int x = 0; x < 64; x++) {
		ramp->set_pixel(x, 0, Color(x / 63.0, 0.5, 1.0 - x / 63.0));
	}
	indices = TextureAtlasBuilder::index_image(ramp, 16, Vector<uint16_t>(), palette);
	CHECK(palette.size() == 16);
	bool in_range = true;
	for (uint8_t i : indices) {
		in_range = in_range && i < 16;
	}
	CHECK(in_range);
}

TEST_CASE("[TextureAtlasBuilder] The paged sampling include compiles in a spatial shader") {
	// Run from the source root, where the include is.
	const String path = "modules/texture_atlas/shaders/paged_texture.gdshaderinc";
	if (!FileAccess::exists(path) || ShaderTypes::get_singleton() == nullptr) {
		MESSAGE("Skipped: run from the source root with a rendering server to compile the include.");
		return;
	}
	const String code = "shader_type spatial;\n" + FileAccess::get_file_as_string(path) +
			"\nuniform sampler2D atlas : filter_nearest, repeat_disable;\n"
			"void fragment() {\n"
			"\tvec4 c = paged_sample(atlas, UV * 256.0, ivec2(64, 0), 4, ivec2(0, 480), uvec2(224u), uvec2(64u, 96u));\n"
			"\tALBEDO = c.rgb;\n"
			"\tALPHA = c.a;\n"
			"}\n";
	ShaderLanguage sl;
	ShaderLanguage::ShaderCompileInfo info;
	info.functions = ShaderTypes::get_singleton()->get_functions(RSE::SHADER_SPATIAL);
	info.render_modes = ShaderTypes::get_singleton()->get_modes(RSE::SHADER_SPATIAL);
	info.shader_types = ShaderTypes::get_singleton()->get_types();
	const Error err = sl.compile(code, info);
	if (err != OK) {
		MESSAGE(vformat("Line %d: %s", sl.get_error_line(), sl.get_error_text()));
	}
	CHECK(err == OK);
}

// Texture windows (C1).

static Ref<Image> window_pic(int p_width, int p_height, int p_colors) {
	Ref<Image> image = Image::create_empty(p_width, p_height, false, Image::FORMAT_RGBA8);
	for (int y = 0; y < p_height; y++) {
		for (int x = 0; x < p_width; x++) {
			const int c = (x * 3 + y * 5) % p_colors;
			image->set_pixel(x, y, Color::from_rgba8(c * 16 + 8, 255 - c * 12, c * 10, 255)); // p_colors colours exactly.
		}
	}
	return image;
}

// What the paged include's paged_sample() reads for a texel, done here on the CPU.
static uint16_t sample_through_window(const Ref<TextureAtlasBuilder> &p_builder, const Dictionary &p_place, int p_u, int p_v) {
	const Vector2i origin = p_place["page_origin"];
	const Vector2i mask = p_place["window_mask"];
	const Vector2i offset = p_place["window_offset"];
	const Vector2i palette = p_place["palette_place"];
	const int depth = p_place["depth"];
	const int bits = depth == D4 ? 4 : (depth == D8 ? 8 : 16);
	const int tx = ((p_u & 255) & ~mask.x) | (offset.x & mask.x);
	const int ty = ((p_v & 255) & ~mask.y) | (offset.y & mask.y);
	if (bits == 16) {
		return at(p_builder, origin.x + tx, origin.y + ty);
	}
	const int per_unit = 16 / bits;
	const int unit = at(p_builder, origin.x + tx / per_unit, origin.y + ty);
	const int index = (unit >> ((tx % per_unit) * bits)) & ((1 << bits) - 1);
	return at(p_builder, palette.x + index, palette.y);
}

TEST_CASE("[TextureAtlasBuilder] A repeating texture sits at a multiple of its size, with its texture window") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	REQUIRE(b->add_texture("pad", window_pic(10, 10, 50), D16));
	REQUIRE(b->add_texture("wall", window_pic(32, 32, 50), D16));
	REQUIRE(b->add_texture("floor", window_pic(64, 16, 12), D4));
	REQUIRE(b->set_texture_window("wall", true));
	REQUIRE(b->set_texture_window("floor", true));
	REQUIRE(b->build_paged() == OK);

	const Dictionary wall = b->get_place("wall");
	CHECK(Rect2i(wall["uv_rect"]).position == Vector2i(32, 0)); // (0, 0) holds the pad.
	CHECK(Vector2i(wall["window_mask"]) == Vector2i(224, 224));
	CHECK(Vector2i(wall["window_offset"]) == Vector2i(32, 0));
	const Dictionary floor = b->get_place("floor");
	CHECK(int(floor["page"]) == 1); // Page 0's column holds 16-bit texels.
	CHECK(Rect2i(floor["uv_rect"]).position == Vector2i(0, 0));
	CHECK(Vector2i(floor["window_mask"]) == Vector2i(192, 240));
	CHECK(Vector2i(b->get_place("pad")["window_mask"]) == Vector2i()); // No window.

	ERR_PRINT_OFF;
	b->clear();
	b->add_texture("odd", window_pic(12, 16, 4), D16);
	CHECK_FALSE(b->set_texture_window("odd", true));
	CHECK_FALSE(b->set_texture_window("nothing", true));
	b->add_texture("tiny", window_pic(4, 8, 4), D16);
	CHECK_FALSE(b->set_texture_window("tiny", true));
	ERR_PRINT_ON;
	b->clear();
	b->add_texture("misplaced", window_pic(16, 16, 4), D16, Vector2i(8, 0));
	b->set_texture_window("misplaced", true);
	CHECK(b->build_paged() == ERR_PARAMETER_RANGE_ERROR);
	CHECK(b->get_error_text().contains("multiple of its own size"));
	b->clear();
	b->add_texture("placed", window_pic(16, 16, 4), D16, Vector2i(16, 32));
	b->set_texture_window("placed", true);
	CHECK(b->build_paged() == OK);
	CHECK(Vector2i(b->get_place("placed")["window_offset"]) == Vector2i(16, 32));
}

TEST_CASE("[TextureAtlasBuilder] A tiled floor read through its window is its own picture, tile after tile") {
	for (const Depth depth : { D4, D8, D16 }) {
		Ref<TextureAtlasBuilder> b;
		b.instantiate();
		const Ref<Image> tile = window_pic(16, 32, 14);
		REQUIRE(b->add_texture("other", window_pic(24, 24, 14), depth));
		REQUIRE(b->add_texture("floor", tile, depth));
		REQUIRE(b->set_texture_window("floor", true));
		REQUIRE(b->build_paged() == OK);
		const Dictionary place = b->get_place("floor");
		// A face four tiles wide and three deep, its UVs in texels from the window's own corner, and from anywhere else in the page.
		int different = 0;
		for (const Vector2i start : { Vector2i(place["window_offset"]), Vector2i(0, 0), Vector2i(200, 100) }) {
			for (int v = 0; v < 32 * 3; v++) {
				for (int u = 0; u < 16 * 4; u++) {
					const int expected = TextureAtlasBuilder::color_to_unit(tile->get_pixel((start.x + u) % 16, (start.y + v) % 32));
					if (sample_through_window(b, place, start.x + u, start.y + v) != expected) {
						different++;
					}
				}
			}
		}
		CHECK_MESSAGE(different == 0, "depth ", int(depth));
	}
}

// The plain layout.

static Ref<Image> plain_pic(int p_width, int p_height, int p_seed) {
	Ref<Image> image = Image::create_empty(p_width, p_height, false, Image::FORMAT_RGBA8);
	for (int y = 0; y < p_height; y++) {
		for (int x = 0; x < p_width; x++) {
			image->set_pixel(x, y, Color::from_rgba8((x * 7 + p_seed * 40) & 255, (y * 13 + p_seed * 17) & 255, (p_seed * 29) & 255, 255 - p_seed));
		}
	}
	return image;
}

static bool plain_copied_exactly(const Ref<Image> &p_atlas, const Rect2i &p_rect, const Ref<Image> &p_source) {
	if (p_rect.size != p_source->get_size()) {
		return false;
	}
	for (int y = 0; y < p_rect.size.height; y++) {
		for (int x = 0; x < p_rect.size.width; x++) {
			if (p_atlas->get_pixel(p_rect.position.x + x, p_rect.position.y + y) != p_source->get_pixel(x, y)) {
				return false;
			}
		}
	}
	return true;
}

static bool plain_padding_repeats_edges(const Ref<Image> &p_atlas, const Rect2i &p_rect, const Ref<Image> &p_source, int p_padding) {
	for (int y = -p_padding; y < p_rect.size.height + p_padding; y++) {
		for (int x = -p_padding; x < p_rect.size.width + p_padding; x++) {
			const Color edge = p_source->get_pixel(CLAMP(x, 0, p_rect.size.width - 1), CLAMP(y, 0, p_rect.size.height - 1));
			if (p_atlas->get_pixel(p_rect.position.x + x, p_rect.position.y + y) != edge) {
				return false;
			}
		}
	}
	return true;
}

static void plain_check(TextureAtlasBuilder::PlainPacking p_packing, int p_padding) {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	const Size2i sizes[] = { Size2i(16, 16), Size2i(5, 9), Size2i(32, 8), Size2i(1, 1), Size2i(24, 30), Size2i(7, 3), Size2i(64, 12) };
	Vector<Ref<Image>> images;
	for (int i = 0; i < 7; i++) {
		images.push_back(plain_pic(sizes[i].width, sizes[i].height, i));
		REQUIRE(b->add_plain_texture(itos(i), images[i]));
	}
	REQUIRE(b->build_plain(p_padding, 128, p_packing) == OK);
	const Ref<Image> atlas = b->get_plain_image();
	CHECK(atlas->get_format() == Image::FORMAT_RGBA8);
	CHECK(atlas->get_width() <= 128);
	const Rect2i whole(Point2i(), atlas->get_size());
	Vector<Rect2i> padded;
	for (int i = 0; i < 7; i++) {
		const Rect2i rect = Dictionary(b->get_plain_place(itos(i)))["rect"];
		CHECK_MESSAGE(plain_copied_exactly(atlas, rect, images[i]), "texture ", i);
		CHECK_MESSAGE(plain_padding_repeats_edges(atlas, rect, images[i], p_padding), "texture ", i);
		padded.push_back(rect.grow(p_padding));
		CHECK(whole.encloses(padded[i]));
	}
	for (int i = 0; i < 7; i++) {
		for (int j = i + 1; j < 7; j++) {
			CHECK_MESSAGE(!padded[i].intersects(padded[j]), "textures ", i, " and ", j, " overlap");
		}
	}
}

TEST_CASE("[TextureAtlasBuilder] Plain: each texture copied exactly at its rect, its padding repeating its edges") {
	plain_check(TextureAtlasBuilder::PLAIN_PACK_IN_ORDER, 0);
	plain_check(TextureAtlasBuilder::PLAIN_PACK_IN_ORDER, 2);
	plain_check(TextureAtlasBuilder::PLAIN_PACK_TIGHT, 0);
	plain_check(TextureAtlasBuilder::PLAIN_PACK_TIGHT, 3);
}

TEST_CASE("[TextureAtlasBuilder] Plain: in order, rows left to right in the order added") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	b->add_plain_texture("a", plain_pic(8, 8, 1));
	b->add_plain_texture("b", plain_pic(8, 4, 2));
	b->add_plain_texture("c", plain_pic(16, 8, 3));
	b->add_plain_texture("d", plain_pic(4, 4, 4));
	REQUIRE(b->build_plain(1, 32) == OK);
	CHECK(b->get_plain_names() == PackedStringArray({ "a", "b", "c", "d" }));
	// Padded widths 10, 10, 18, 6: a and b share the first row, c starts the next, d follows it.
	CHECK(Rect2i(Dictionary(b->get_plain_place("a"))["rect"]) == Rect2i(1, 1, 8, 8));
	CHECK(Rect2i(Dictionary(b->get_plain_place("b"))["rect"]) == Rect2i(11, 1, 8, 4));
	CHECK(Rect2i(Dictionary(b->get_plain_place("c"))["rect"]) == Rect2i(1, 11, 16, 8));
	CHECK(Rect2i(Dictionary(b->get_plain_place("d"))["rect"]) == Rect2i(19, 11, 4, 4));
	CHECK(b->get_plain_image()->get_size() == Size2i(24, 20));
	// The space no texture uses is transparent.
	CHECK(b->get_plain_image()->get_pixel(23, 0) == Color(0, 0, 0, 0));
}

TEST_CASE("[TextureAtlasBuilder] Plain: the width cap, and what can't be built") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	ERR_PRINT_OFF;
	CHECK(b->build_plain() != OK);
	CHECK(b->get_plain_error_text().contains("no textures"));
	ERR_PRINT_ON;

	for (int i = 0; i < 20; i++) {
		b->add_plain_texture(itos(i), plain_pic(10, 10, i));
	}
	REQUIRE(b->build_plain(1, 40) == OK);
	CHECK(b->get_plain_image()->get_width() <= 40);
	CHECK(b->get_plain_image()->get_height() == 12 * 7); // Three 12-texel cells a row, 7 rows.

	ERR_PRINT_OFF;
	CHECK_FALSE(b->add_plain_texture("3", plain_pic(2, 2, 0))); // Already there.
	ERR_PRINT_ON;
	b->add_plain_texture("wide", plain_pic(40, 4, 0));
	CHECK(b->build_plain(1, 40) != OK);
	CHECK(b->get_plain_error_text().contains("\"wide\""));
	CHECK(b->get_plain_place("0").is_empty()); // Nothing kept from a failed build.

	// Other formats are copied as RGBA8.
	b->clear_plain();
	Ref<Image> rgb = Image::create_empty(3, 2, false, Image::FORMAT_RGB8);
	rgb->fill(Color::from_rgba8(10, 20, 30));
	b->add_plain_texture("rgb", rgb);
	REQUIRE(b->build_plain() == OK);
	CHECK(b->get_plain_image()->get_pixel(2, 1) == Color::from_rgba8(10, 20, 30, 255));
}

TEST_CASE("[TextureAtlasBuilder] Plain: the map gives the picture and each texture's rect and UVs") {
	Ref<TextureAtlasBuilder> b;
	b.instantiate();
	b->add_plain_texture("res://one.png", plain_pic(6, 6, 1));
	b->add_plain_texture("res://two.png", plain_pic(10, 2, 2));
	REQUIRE(b->build_plain(1) == OK);
	const Ref<TextureAtlasMap> map = b->make_plain_map("menu");
	REQUIRE(map.is_valid());
	CHECK(map->get_atlas_name() == StringName("menu"));
	CHECK(map->get_layout() == TextureAtlasDefinition::LAYOUT_PLAIN);
	const Ref<Image> image = map->get_image();
	REQUIRE(image.is_valid());
	CHECK(image->get_data() == b->get_plain_image()->get_data());
	CHECK(map->has_texture("res://two.png"));
	const Dictionary two = map->get_place("res://two.png");
	const Rect2i rect = two["rect"];
	const Rect2 uv = two["uv_rect"];
	const Vector2 size = image->get_size();
	CHECK(uv.position.is_equal_approx(Vector2(rect.position) / size));
	CHECK(uv.size.is_equal_approx(Vector2(rect.size) / size));
}

} // namespace TestTextureAtlasBuilder

#endif // TOOLS_ENABLED
