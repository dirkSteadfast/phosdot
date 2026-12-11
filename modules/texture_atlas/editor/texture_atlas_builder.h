/**************************************************************************/
/*  texture_atlas_builder.h                                               */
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

#include "../texture_atlas_map.h"
#include "../texture_atlas_table.h"

#include "core/io/image.h"
#include "core/object/ref_counted.h"
#include "core/templates/hash_map.h"

// Packs textures into one atlas. The paged layout: a 1024x512 picture of
// 16-bit units, cut into 64-unit-wide, 256-row page columns. A texture sits in
// a 256x256-texel window starting at a page's corner: 64 units wide at 4 bits a
// texel, 128 at 8 and 256 at 16. Indexed textures' palettes are rows of 16 or
// 256 units, at x a multiple of 16. A unit is 5:5:5 colour plus a
// semi-transparency bit, and 0x0000 is transparent.
//
// The plain layout: an ordinary RGBA8 picture with each texture copied in
// exactly, a border of padding texels around it that repeats its edge (so
// filtering doesn't bleed in its neighbours), packed in the order the textures
// were added (rows, left to right) or as tightly as Geometry2D::make_atlas can.
class TextureAtlasBuilder : public RefCounted {
	GDCLASS(TextureAtlasBuilder, RefCounted);

public:
	static constexpr int PAGED_WIDTH = 1024;
	static constexpr int PAGED_HEIGHT = 512;
	static constexpr int PAGE_WIDTH = 64;
	static constexpr int PAGE_HEIGHT = 256;
	static constexpr int PAGE_COLUMNS = PAGED_WIDTH / PAGE_WIDTH;
	static constexpr int PAGE_ROWS = PAGED_HEIGHT / PAGE_HEIGHT;

	struct Placed {
		String name;
		TextureAtlasEntry::ColorDepth depth = TextureAtlasEntry::COLOR_DEPTH_16_BIT;
		Rect2i rect; // In units.
		Vector2i page_origin; // In units.
		int page = 0;
		Rect2i uv_rect; // In texels, from the page's corner.
		Vector2i palette_place = Vector2i(-1, -1);
		int palette_size = 0;
		// A repeating texture's texture window, in texels: (texel & ~mask) | (offset & mask). A mask of 0 is none.
		Vector2i window_mask;
		Vector2i window_offset;
	};

	enum PlainPacking {
		PLAIN_PACK_IN_ORDER, // Rows in the order added: neighbours stay neighbours.
		PLAIN_PACK_TIGHT, // Geometry2D::make_atlas: sorted by size.
	};

	struct PlainPlaced {
		String name;
		Rect2i rect; // In texels, the padding not included.
	};

	struct Piece {
		String name;
		bool palette = false;
		Rect2i rect; // In units.
		Vector<uint16_t> units; // Row by row.
	};

private:
	struct Source {
		String name;
		TextureAtlasEntry::ColorDepth depth = TextureAtlasEntry::COLOR_DEPTH_16_BIT;
		int width = 0; // In texels.
		int height = 0;
		Vector<uint16_t> units; // Packed, row by row, (width in units) x height.
		Vector<uint16_t> palette;
		Vector2i place = Vector2i(-1, -1);
		int page = -1;
		Vector2i palette_place = Vector2i(-1, -1);
		bool window = false; // Repeats: placed aligned to its size, with a texture window.
	};

	Vector<Source> sources;
	bool semi_transparent_from_alpha = true;

	Vector<uint16_t> picture;
	Vector<uint8_t> used;
	int column_depth[PAGE_COLUMNS * PAGE_ROWS];
	Vector<Placed> placed;
	HashMap<String, int> placed_index;
	Vector<Piece> pieces;
	String error_text;
	bool built = false;

	struct PlainSource {
		String name;
		Ref<Image> image; // RGBA8.
	};
	Vector<PlainSource> plain_sources;
	Vector<PlainPlaced> plain_placed;
	HashMap<String, int> plain_index;
	Ref<Image> plain_image;
	String plain_error_text;

	static Vector<Point2i> _pack_in_order(const Vector<Size2i> &p_sizes, int p_width, int &r_height);

	static int _bits(TextureAtlasEntry::ColorDepth p_depth);
	static int _window_units(TextureAtlasEntry::ColorDepth p_depth);
	static int _palette_colors(TextureAtlasEntry::ColorDepth p_depth);
	static PackedByteArray _bytes_from_units(const Vector<uint16_t> &p_units);
	static Vector<uint16_t> _units_from_bytes(const PackedByteArray &p_bytes);

	enum : uint8_t {
		USED_TEXTURE = 1,
		USED_PALETTE = 2,
	};

	bool _is_free(const Rect2i &p_rect) const;
	bool _palette_fits(const Rect2i &p_rect, const Vector<uint16_t> &p_units) const;
	bool _columns_allow(const Rect2i &p_rect, int p_bits) const;
	void _put(const Rect2i &p_rect, const Vector<uint16_t> &p_units, int p_bits);
	bool _find_texture_place(const Source &p_source, int p_units_wide, Vector2i &r_place, Vector2i &r_page_origin) const;
	bool _find_palette_place(int p_size, Vector2i &r_place) const;
	bool _add_source(const Source &p_source);
	String _contents_summary() const;

protected:
	static void _bind_methods();

public:
	static int color_to_unit(const Color &p_color, bool p_semi_transparent_from_alpha = true);
	static Color unit_to_color(int p_unit);
	static int units_wide(int p_width, TextureAtlasEntry::ColorDepth p_depth);
	// Indices for an image with at most p_colors colours: its own palette if it
	// has few enough colours, else a reduced one; or mapped onto p_palette when
	// that isn't empty. Index 0 is the transparent unit where one is needed.
	static Vector<uint8_t> index_image(const Ref<Image> &p_image, int p_colors, const Vector<uint16_t> &p_palette, Vector<uint16_t> &r_palette, bool p_semi_transparent_from_alpha = true);
	// One byte a texel into units: the first texel in the lowest bits.
	static Vector<uint16_t> pack_indices(const Vector<uint8_t> &p_indices, int p_width, int p_height, TextureAtlasEntry::ColorDepth p_depth);

	void set_semi_transparent_from_alpha(bool p_enabled);
	bool is_semi_transparent_from_alpha() const;

	void clear();
	// A texture from an image: in units at 16 bits, or indexed (with p_palette
	// as the palette to map onto, if not empty).
	bool add_texture(const String &p_name, const Ref<Image> &p_image, TextureAtlasEntry::ColorDepth p_depth, const Vector2i &p_place = Vector2i(-1, -1), int p_page = -1, const PackedByteArray &p_palette = PackedByteArray(), const Vector2i &p_palette_place = Vector2i(-1, -1));
	// A texture from its indices (one byte a texel) and its palette (units as little-endian bytes).
	bool add_indexed_texture(const String &p_name, const PackedByteArray &p_indices, int p_width, int p_height, TextureAtlasEntry::ColorDepth p_depth, const PackedByteArray &p_palette, const Vector2i &p_place = Vector2i(-1, -1), int p_page = -1, const Vector2i &p_palette_place = Vector2i(-1, -1));
	// A texture already packed in units (little-endian bytes), as the paged picture holds it.
	bool add_packed_texture(const String &p_name, const PackedByteArray &p_units, int p_width, int p_height, TextureAtlasEntry::ColorDepth p_depth, const PackedByteArray &p_palette = PackedByteArray(), const Vector2i &p_place = Vector2i(-1, -1), int p_page = -1, const Vector2i &p_palette_place = Vector2i(-1, -1));

	// A texture that repeats across a face: its width and height must be powers
	// of two from 8 to 256. It's placed aligned to its size inside its page, and
	// its place gets a texture window, so a shader can repeat it inside its square.
	bool set_texture_window(const String &p_name, bool p_window);
	static bool can_have_window(int p_width, int p_height);

	// Fixed places first, then the rest in the order they were added; palettes last.
	Error build_paged();
	String get_error_text() const;

	const Vector<uint16_t> &get_paged_units() const { return picture; }
	const Vector<Piece> &get_piece_list() const { return pieces; }
	const Vector<Placed> &get_placed_list() const { return placed; }
	bool find_placed(const String &p_name, Placed &r_placed) const;

	// The plain layout, kept apart from the paged one.
	bool add_plain_texture(const String &p_name, const Ref<Image> &p_image);
	void clear_plain();
	// p_max_width caps the atlas's width (as editor/import/atlas_max_width does
	// for the 2D importer); the height is what the packing needs.
	Error build_plain(int p_padding = 0, int p_max_width = 2048, PlainPacking p_packing = PLAIN_PACK_IN_ORDER);
	String get_plain_error_text() const;
	Ref<Image> get_plain_image() const;
	const Vector<PlainPlaced> &get_plain_placed_list() const { return plain_placed; }
	Dictionary get_plain_place(const String &p_name) const; // rect (texels) and uv_rect (0-1).
	PackedStringArray get_plain_names() const;
	Ref<TextureAtlasMap> make_plain_map(const StringName &p_atlas_name) const;

	Ref<Image> get_paged_image() const; // RG8: the low byte in red.
	PackedByteArray get_paged_bytes() const;
	Array get_pieces() const;
	Dictionary get_place(const String &p_name) const;
	PackedStringArray get_names() const;

	TextureAtlasBuilder();
};

VARIANT_ENUM_CAST(TextureAtlasBuilder::PlainPacking);
