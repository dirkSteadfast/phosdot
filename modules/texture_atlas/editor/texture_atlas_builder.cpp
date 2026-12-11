/**************************************************************************/
/*  texture_atlas_builder.cpp                                             */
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

#include "texture_atlas_builder.h"

#include "core/math/geometry_2d.h"
#include "core/object/class_db.h"

// Helpers.

int TextureAtlasBuilder::_bits(TextureAtlasEntry::ColorDepth p_depth) {
	switch (p_depth) {
		case TextureAtlasEntry::COLOR_DEPTH_4_BIT_INDEXED:
			return 4;
		case TextureAtlasEntry::COLOR_DEPTH_8_BIT_INDEXED:
			return 8;
		default:
			return 16;
	}
}

int TextureAtlasBuilder::_window_units(TextureAtlasEntry::ColorDepth p_depth) {
	// 256 texels at the depth, in 16-bit units.
	return 16 * _bits(p_depth);
}

int TextureAtlasBuilder::_palette_colors(TextureAtlasEntry::ColorDepth p_depth) {
	switch (p_depth) {
		case TextureAtlasEntry::COLOR_DEPTH_4_BIT_INDEXED:
			return 16;
		case TextureAtlasEntry::COLOR_DEPTH_8_BIT_INDEXED:
			return 256;
		default:
			return 0;
	}
}

int TextureAtlasBuilder::units_wide(int p_width, TextureAtlasEntry::ColorDepth p_depth) {
	return (p_width * _bits(p_depth) + 15) / 16;
}

PackedByteArray TextureAtlasBuilder::_bytes_from_units(const Vector<uint16_t> &p_units) {
	PackedByteArray bytes;
	bytes.resize(p_units.size() * 2);
	uint8_t *w = bytes.ptrw();
	for (int i = 0; i < p_units.size(); i++) {
		w[i * 2] = p_units[i] & 0xFF;
		w[i * 2 + 1] = p_units[i] >> 8;
	}
	return bytes;
}

Vector<uint16_t> TextureAtlasBuilder::_units_from_bytes(const PackedByteArray &p_bytes) {
	Vector<uint16_t> units;
	units.resize(p_bytes.size() / 2);
	const uint8_t *r = p_bytes.ptr();
	for (int i = 0; i < units.size(); i++) {
		units.write[i] = r[i * 2] | (r[i * 2 + 1] << 8);
	}
	return units;
}

int TextureAtlasBuilder::color_to_unit(const Color &p_color, bool p_semi_transparent_from_alpha) {
	const int a = p_color.get_a8();
	if (a == 0) {
		return 0;
	}
	int unit = (p_color.get_r8() >> 3) | ((p_color.get_g8() >> 3) << 5) | ((p_color.get_b8() >> 3) << 10);
	if (p_semi_transparent_from_alpha && a < 255) {
		unit |= 0x8000;
	}
	if (unit == 0) {
		// Opaque black would read as transparent: keep it drawn.
		unit = 0x8000;
	}
	return unit;
}

Color TextureAtlasBuilder::unit_to_color(int p_unit) {
	if ((p_unit & 0xFFFF) == 0) {
		return Color(0, 0, 0, 0);
	}
	const float r = (p_unit & 31) / 31.0f;
	const float g = ((p_unit >> 5) & 31) / 31.0f;
	const float b = ((p_unit >> 10) & 31) / 31.0f;
	const bool semi = (p_unit & 0x8000) && (p_unit & 0x7FFF);
	return Color(r, g, b, semi ? 0.5f : 1.0f);
}

static int _unit_distance(uint16_t p_a, uint16_t p_b) {
	const int dr = int(p_a & 31) - int(p_b & 31);
	const int dg = int((p_a >> 5) & 31) - int((p_b >> 5) & 31);
	const int db = int((p_a >> 10) & 31) - int((p_b >> 10) & 31);
	return dr * dr + dg * dg + db * db;
}

static int _nearest_index(uint16_t p_unit, const Vector<uint16_t> &p_palette) {
	if (p_unit == 0) {
		const int transparent = p_palette.find(0);
		if (transparent >= 0) {
			return transparent;
		}
	}
	int best = 0;
	int best_distance = INT32_MAX;
	for (int i = 0; i < p_palette.size(); i++) {
		if (p_palette[i] == 0 && p_unit != 0) {
			continue; // Never map a drawn texel to transparent.
		}
		const int d = _unit_distance(p_unit, p_palette[i]);
		if (d < best_distance) { // Ties keep the lowest index.
			best_distance = d;
			best = i;
		}
	}
	return best;
}

struct _ColorCount {
	uint16_t unit = 0;
	int count = 0;
};

static int _channel(uint16_t p_unit, int p_channel) {
	return (p_unit >> (p_channel * 5)) & 31;
}

Vector<uint8_t> TextureAtlasBuilder::index_image(const Ref<Image> &p_image, int p_colors, const Vector<uint16_t> &p_palette, Vector<uint16_t> &r_palette, bool p_semi_transparent_from_alpha) {
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), Vector<uint8_t>());
	ERR_FAIL_COND_V(p_colors < 2 || p_colors > 256, Vector<uint8_t>());
	Ref<Image> image = p_image->duplicate();
	image->decompress();
	image->convert(Image::FORMAT_RGBA8);
	const int w = image->get_width();
	const int h = image->get_height();

	Vector<uint16_t> units;
	units.resize(w * h);
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			units.write[y * w + x] = color_to_unit(image->get_pixel(x, y), p_semi_transparent_from_alpha);
		}
	}

	Vector<uint8_t> indices;
	indices.resize(w * h);

	if (!p_palette.is_empty()) {
		r_palette = p_palette;
		for (int i = 0; i < units.size(); i++) {
			indices.write[i] = _nearest_index(units[i], p_palette);
		}
		return indices;
	}

	// The image's own colours, the transparent one first, then in the order they appear.
	Vector<_ColorCount> colors;
	HashMap<uint16_t, int> where;
	bool transparent = false;
	for (int i = 0; i < units.size(); i++) {
		const uint16_t u = units[i];
		if (u == 0) {
			transparent = true;
			continue;
		}
		HashMap<uint16_t, int>::Iterator it = where.find(u);
		if (it) {
			colors.write[it->value].count++;
		} else {
			where[u] = colors.size();
			_ColorCount c;
			c.unit = u;
			c.count = 1;
			colors.push_back(c);
		}
	}

	r_palette.clear();
	if (transparent) {
		r_palette.push_back(0);
	}
	const int room = p_colors - r_palette.size();
	if (colors.size() <= room) {
		for (const _ColorCount &c : colors) {
			r_palette.push_back(c.unit);
		}
	} else {
		// Median cut on the 5-bit channels.
		Vector<Vector<_ColorCount>> boxes;
		boxes.push_back(colors);
		while (boxes.size() < room) {
			int pick = -1;
			int pick_channel = 0;
			int pick_range = 0;
			for (int b = 0; b < boxes.size(); b++) {
				if (boxes[b].size() < 2) {
					continue;
				}
				for (int ch = 0; ch < 3; ch++) {
					int lo = 31, hi = 0;
					for (const _ColorCount &c : boxes[b]) {
						lo = MIN(lo, _channel(c.unit, ch));
						hi = MAX(hi, _channel(c.unit, ch));
					}
					if (hi - lo > pick_range) {
						pick_range = hi - lo;
						pick = b;
						pick_channel = ch;
					}
				}
			}
			if (pick < 0) {
				break;
			}
			Vector<_ColorCount> box = boxes[pick];
			const int ch = pick_channel;
			// A stable sort on the channel.
			for (int i = 1; i < box.size(); i++) {
				_ColorCount key = box[i];
				int j = i - 1;
				while (j >= 0 && _channel(box[j].unit, ch) > _channel(key.unit, ch)) {
					box.write[j + 1] = box[j];
					j--;
				}
				box.write[j + 1] = key;
			}
			int total = 0;
			for (const _ColorCount &c : box) {
				total += c.count;
			}
			int split = 1;
			int running = 0;
			for (int i = 0; i < box.size() - 1; i++) {
				running += box[i].count;
				split = i + 1;
				if (running * 2 >= total) {
					break;
				}
			}
			boxes.write[pick] = box.slice(0, split);
			boxes.push_back(box.slice(split));
		}
		for (const Vector<_ColorCount> &box : boxes) {
			int64_t sum[3] = { 0, 0, 0 };
			int total = 0;
			int semi = 0;
			for (const _ColorCount &c : box) {
				for (int ch = 0; ch < 3; ch++) {
					sum[ch] += int64_t(_channel(c.unit, ch)) * c.count;
				}
				total += c.count;
				if (c.unit & 0x8000) {
					semi += c.count;
				}
			}
			uint16_t u = 0;
			for (int ch = 0; ch < 3; ch++) {
				u |= uint16_t((sum[ch] + total / 2) / total) << (ch * 5);
			}
			if (semi * 2 > total || u == 0) {
				u |= 0x8000;
			}
			r_palette.push_back(u);
		}
	}

	for (int i = 0; i < units.size(); i++) {
		indices.write[i] = _nearest_index(units[i], r_palette);
	}
	while (r_palette.size() < p_colors) {
		r_palette.push_back(0);
	}
	return indices;
}

Vector<uint16_t> TextureAtlasBuilder::pack_indices(const Vector<uint8_t> &p_indices, int p_width, int p_height, TextureAtlasEntry::ColorDepth p_depth) {
	const int bits = _bits(p_depth);
	ERR_FAIL_COND_V(bits == 16, Vector<uint16_t>());
	ERR_FAIL_COND_V(p_indices.size() != p_width * p_height, Vector<uint16_t>());
	const int per_unit = 16 / bits;
	const int mask = (1 << bits) - 1;
	const int uw = units_wide(p_width, p_depth);
	Vector<uint16_t> units;
	units.resize(uw * p_height);
	for (int y = 0; y < p_height; y++) {
		for (int ux = 0; ux < uw; ux++) {
			uint16_t unit = 0;
			for (int k = 0; k < per_unit; k++) {
				const int x = ux * per_unit + k;
				const int index = x < p_width ? p_indices[y * p_width + x] : 0;
				unit |= uint16_t(index & mask) << (k * bits);
			}
			units.write[y * uw + ux] = unit;
		}
	}
	return units;
}

// Adding textures.

void TextureAtlasBuilder::set_semi_transparent_from_alpha(bool p_enabled) {
	semi_transparent_from_alpha = p_enabled;
}

bool TextureAtlasBuilder::is_semi_transparent_from_alpha() const {
	return semi_transparent_from_alpha;
}

void TextureAtlasBuilder::clear() {
	sources.clear();
	placed.clear();
	placed_index.clear();
	pieces.clear();
	error_text = String();
	built = false;
}

bool TextureAtlasBuilder::_add_source(const Source &p_source) {
	for (const Source &s : sources) {
		ERR_FAIL_COND_V_MSG(s.name == p_source.name, false, vformat("A texture named \"%s\" is already in the atlas.", p_source.name));
	}
	ERR_FAIL_COND_V_MSG(p_source.width <= 0 || p_source.height <= 0, false, vformat("\"%s\" has no size.", p_source.name));
	ERR_FAIL_COND_V_MSG(p_source.width > 256 || p_source.height > PAGE_HEIGHT, false, vformat("\"%s\" is %dx%d; a texture can be at most 256x256.", p_source.name, p_source.width, p_source.height));
	ERR_FAIL_COND_V(p_source.units.size() != units_wide(p_source.width, p_source.depth) * p_source.height, false);
	const int colors = _palette_colors(p_source.depth);
	ERR_FAIL_COND_V_MSG(colors > 0 && p_source.palette.size() != colors, false, vformat("\"%s\" needs a palette of %d colours.", p_source.name, colors));
	ERR_FAIL_COND_V_MSG(p_source.palette_place.x >= 0 && (p_source.palette_place.x % 16) != 0, false, vformat("\"%s\": a palette's x must be a multiple of 16.", p_source.name));
	sources.push_back(p_source);
	built = false;
	return true;
}

bool TextureAtlasBuilder::add_texture(const String &p_name, const Ref<Image> &p_image, TextureAtlasEntry::ColorDepth p_depth, const Vector2i &p_place, int p_page, const PackedByteArray &p_palette, const Vector2i &p_palette_place) {
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), false);
	Source source;
	source.name = p_name;
	source.depth = p_depth;
	source.width = p_image->get_width();
	source.height = p_image->get_height();
	source.place = p_place;
	source.page = p_page;
	source.palette_place = p_palette_place;
	if (_bits(p_depth) == 16) {
		Ref<Image> image = p_image->duplicate();
		image->decompress();
		image->convert(Image::FORMAT_RGBA8);
		source.units.resize(source.width * source.height);
		for (int y = 0; y < source.height; y++) {
			for (int x = 0; x < source.width; x++) {
				source.units.write[y * source.width + x] = color_to_unit(image->get_pixel(x, y), semi_transparent_from_alpha);
			}
		}
	} else {
		const int colors = _palette_colors(p_depth);
		Vector<uint16_t> palette_in = _units_from_bytes(p_palette);
		ERR_FAIL_COND_V_MSG(palette_in.size() > colors, false, vformat("\"%s\": the palette has more than %d colours.", p_name, colors));
		Vector<uint16_t> palette;
		const Vector<uint8_t> indices = index_image(p_image, colors, palette_in, palette, semi_transparent_from_alpha);
		while (palette.size() < colors) {
			palette.push_back(0);
		}
		source.units = pack_indices(indices, source.width, source.height, p_depth);
		source.palette = palette;
	}
	return _add_source(source);
}

bool TextureAtlasBuilder::add_indexed_texture(const String &p_name, const PackedByteArray &p_indices, int p_width, int p_height, TextureAtlasEntry::ColorDepth p_depth, const PackedByteArray &p_palette, const Vector2i &p_place, int p_page, const Vector2i &p_palette_place) {
	ERR_FAIL_COND_V_MSG(_bits(p_depth) == 16, false, "An indexed texture needs a 4- or 8-bit colour depth.");
	ERR_FAIL_COND_V(p_indices.size() != p_width * p_height, false);
	const int colors = _palette_colors(p_depth);
	Vector<uint16_t> palette = _units_from_bytes(p_palette);
	ERR_FAIL_COND_V_MSG(palette.size() > colors, false, vformat("\"%s\": the palette has more than %d colours.", p_name, colors));
	while (palette.size() < colors) {
		palette.push_back(0);
	}
	Vector<uint8_t> indices;
	indices.resize(p_indices.size());
	for (int i = 0; i < p_indices.size(); i++) {
		ERR_FAIL_COND_V_MSG(p_indices[i] >= colors, false, vformat("\"%s\": index %d is past the palette.", p_name, p_indices[i]));
		indices.write[i] = p_indices[i];
	}
	Source source;
	source.name = p_name;
	source.depth = p_depth;
	source.width = p_width;
	source.height = p_height;
	source.units = pack_indices(indices, p_width, p_height, p_depth);
	source.palette = palette;
	source.place = p_place;
	source.page = p_page;
	source.palette_place = p_palette_place;
	return _add_source(source);
}

bool TextureAtlasBuilder::add_packed_texture(const String &p_name, const PackedByteArray &p_units, int p_width, int p_height, TextureAtlasEntry::ColorDepth p_depth, const PackedByteArray &p_palette, const Vector2i &p_place, int p_page, const Vector2i &p_palette_place) {
	Source source;
	source.name = p_name;
	source.depth = p_depth;
	source.width = p_width;
	source.height = p_height;
	source.units = _units_from_bytes(p_units);
	ERR_FAIL_COND_V_MSG(source.units.size() != units_wide(p_width, p_depth) * p_height, false, vformat("\"%s\": %d units given, %d needed.", p_name, source.units.size(), units_wide(p_width, p_depth) * p_height));
	const int colors = _palette_colors(p_depth);
	if (colors > 0) {
		source.palette = _units_from_bytes(p_palette);
		ERR_FAIL_COND_V_MSG(source.palette.is_empty() || source.palette.size() > colors, false, vformat("\"%s\" needs a palette of up to %d colours.", p_name, colors));
		while (source.palette.size() < colors) {
			source.palette.push_back(0);
		}
	}
	source.place = p_place;
	source.page = p_page;
	source.palette_place = p_palette_place;
	return _add_source(source);
}

// Building.

bool TextureAtlasBuilder::_is_free(const Rect2i &p_rect) const {
	const uint8_t *u = used.ptr();
	for (int y = p_rect.position.y; y < p_rect.get_end().y; y++) {
		for (int x = p_rect.position.x; x < p_rect.get_end().x; x++) {
			if (u[y * PAGED_WIDTH + x]) {
				return false;
			}
		}
	}
	return true;
}

bool TextureAtlasBuilder::_palette_fits(const Rect2i &p_rect, const Vector<uint16_t> &p_units) const {
	const uint8_t *u = used.ptr();
	const uint16_t *pic = picture.ptr();
	for (int x = 0; x < p_rect.size.x; x++) {
		const int at = p_rect.position.y * PAGED_WIDTH + p_rect.position.x + x;
		if (u[at] == USED_TEXTURE || (u[at] == USED_PALETTE && pic[at] != p_units[x])) {
			return false;
		}
	}
	return true;
}

bool TextureAtlasBuilder::_columns_allow(const Rect2i &p_rect, int p_bits) const {
	for (int row = p_rect.position.y / PAGE_HEIGHT; row <= (p_rect.get_end().y - 1) / PAGE_HEIGHT; row++) {
		for (int col = p_rect.position.x / PAGE_WIDTH; col <= (p_rect.get_end().x - 1) / PAGE_WIDTH; col++) {
			const int d = column_depth[row * PAGE_COLUMNS + col];
			if (d >= 0 && d != p_bits) {
				return false;
			}
		}
	}
	return true;
}

void TextureAtlasBuilder::_put(const Rect2i &p_rect, const Vector<uint16_t> &p_units, int p_bits) {
	uint16_t *pic = picture.ptrw();
	uint8_t *u = used.ptrw();
	const int w = p_rect.size.x;
	for (int y = 0; y < p_rect.size.y; y++) {
		for (int x = 0; x < w; x++) {
			const int at = (p_rect.position.y + y) * PAGED_WIDTH + p_rect.position.x + x;
			pic[at] = p_units[y * w + x];
			u[at] = p_bits > 0 ? USED_TEXTURE : USED_PALETTE;
		}
	}
	if (p_bits > 0) {
		for (int row = p_rect.position.y / PAGE_HEIGHT; row <= (p_rect.get_end().y - 1) / PAGE_HEIGHT; row++) {
			for (int col = p_rect.position.x / PAGE_WIDTH; col <= (p_rect.get_end().x - 1) / PAGE_WIDTH; col++) {
				int &d = column_depth[row * PAGE_COLUMNS + col];
				if (d < 0) {
					d = p_bits;
				}
			}
		}
	}
}

bool TextureAtlasBuilder::can_have_window(int p_width, int p_height) {
	return p_width >= 8 && p_width <= 256 && p_height >= 8 && p_height <= 256 && (p_width & (p_width - 1)) == 0 && (p_height & (p_height - 1)) == 0;
}

bool TextureAtlasBuilder::set_texture_window(const String &p_name, bool p_window) {
	for (Source &s : sources) {
		if (s.name == p_name) {
			ERR_FAIL_COND_V_MSG(p_window && !can_have_window(s.width, s.height), false, vformat("\"%s\" is %dx%d; a repeating texture's sides must be powers of two from 8 to 256.", p_name, s.width, s.height));
			s.window = p_window;
			built = false;
			return true;
		}
	}
	ERR_FAIL_V_MSG(false, vformat("No texture named \"%s\".", p_name));
}

bool TextureAtlasBuilder::_find_texture_place(const Source &p_source, int p_units_wide, Vector2i &r_place, Vector2i &r_page_origin) const {
	const int bits = _bits(p_source.depth);
	const int window = _window_units(p_source.depth);
	const int first_page = p_source.page >= 0 ? p_source.page : 0;
	const int last_page = p_source.page >= 0 ? p_source.page : PAGE_COLUMNS * PAGE_ROWS - 1;
	const uint8_t *u = used.ptr();
	for (int page = first_page; page <= last_page; page++) {
		const int ox = (page % PAGE_COLUMNS) * PAGE_WIDTH;
		const int oy = (page / PAGE_COLUMNS) * PAGE_HEIGHT;
		const int x_last = MIN(ox + window, PAGED_WIDTH) - p_units_wide;
		const int y_last = oy + PAGE_HEIGHT - p_source.height;
		if (p_source.window) {
			// Aligned to its size from the page's corner: steps of its own width and height.
			for (int y = oy; y <= y_last; y += p_source.height) {
				for (int x = ox; x <= x_last; x += p_units_wide) {
					const Rect2i rect(x, y, p_units_wide, p_source.height);
					if (_columns_allow(rect, bits) && _is_free(rect)) {
						r_place = Vector2i(x, y);
						r_page_origin = Vector2i(ox, oy);
						return true;
					}
				}
			}
			continue;
		}
		for (int y = oy; y <= y_last; y++) {
			int x = ox;
			while (x <= x_last) {
				const Rect2i rect(x, y, p_units_wide, p_source.height);
				// A page column holding another depth: skip past it.
				int blocked_column = -1;
				for (int col = x / PAGE_WIDTH; col <= (x + p_units_wide - 1) / PAGE_WIDTH; col++) {
					const int d = column_depth[(y / PAGE_HEIGHT) * PAGE_COLUMNS + col];
					if (d >= 0 && d != bits) {
						blocked_column = col;
					}
				}
				if (blocked_column >= 0) {
					x = (blocked_column + 1) * PAGE_WIDTH;
					continue;
				}
				// Anything in the way: skip past its rightmost unit.
				int blocker = -1;
				for (int yy = y; yy < rect.get_end().y && blocker < 0; yy++) {
					for (int xx = rect.get_end().x - 1; xx >= x; xx--) {
						if (u[yy * PAGED_WIDTH + xx]) {
							blocker = xx;
							break;
						}
					}
				}
				if (blocker >= 0) {
					x = blocker + 1;
					continue;
				}
				r_place = Vector2i(x, y);
				r_page_origin = Vector2i(ox, oy);
				return true;
			}
		}
	}
	return false;
}

bool TextureAtlasBuilder::_find_palette_place(int p_size, Vector2i &r_place) const {
	// From the bottom row up, away from the textures, which fill from the top.
	for (int y = PAGED_HEIGHT - 1; y >= 0; y--) {
		for (int x = 0; x + p_size <= PAGED_WIDTH; x += 16) {
			if (_is_free(Rect2i(x, y, p_size, 1))) {
				r_place = Vector2i(x, y);
				return true;
			}
		}
	}
	return false;
}

String TextureAtlasBuilder::_contents_summary() const {
	int used_units = 0;
	for (int i = 0; i < used.size(); i++) {
		used_units += used[i];
	}
	int palettes = 0;
	for (const Piece &p : pieces) {
		palettes += p.palette ? 1 : 0;
	}
	return vformat("In it: %d textures, %d palettes, %d%% of the picture used.", placed.size(), palettes, used_units * 100 / (PAGED_WIDTH * PAGED_HEIGHT));
}

Error TextureAtlasBuilder::build_paged() {
	picture.resize(PAGED_WIDTH * PAGED_HEIGHT);
	picture.fill(0);
	used.resize(PAGED_WIDTH * PAGED_HEIGHT);
	used.fill(0);
	for (int i = 0; i < PAGE_COLUMNS * PAGE_ROWS; i++) {
		column_depth[i] = -1;
	}
	placed.clear();
	placed_index.clear();
	pieces.clear();
	error_text = String();
	built = false;

	Vector<int> placed_of_source;
	placed_of_source.resize(sources.size());
	placed_of_source.fill(-1);

	auto record = [&](int p_source, const Vector2i &p_place, const Vector2i &p_origin) {
		const Source &s = sources[p_source];
		const int bits = _bits(s.depth);
		const int uw = units_wide(s.width, s.depth);
		Placed p;
		p.name = s.name;
		p.depth = s.depth;
		p.rect = Rect2i(p_place, Vector2i(uw, s.height));
		p.page_origin = p_origin;
		p.page = (p_origin.y / PAGE_HEIGHT) * PAGE_COLUMNS + p_origin.x / PAGE_WIDTH;
		p.uv_rect = Rect2i((p_place.x - p_origin.x) * (16 / bits), p_place.y - p_origin.y, s.width, s.height);
		if (s.window) {
			p.window_mask = Vector2i(255 & ~(s.width - 1), 255 & ~(s.height - 1));
			p.window_offset = p.uv_rect.position;
		}
		_put(p.rect, s.units, bits);
		placed_of_source.write[p_source] = placed.size();
		placed_index[s.name] = placed.size();
		placed.push_back(p);
		Piece piece;
		piece.name = s.name;
		piece.rect = p.rect;
		piece.units = s.units;
		pieces.push_back(piece);
	};

	// 1. Textures at fixed places.
	for (int i = 0; i < sources.size(); i++) {
		const Source &s = sources[i];
		if (s.place.x < 0) {
			continue;
		}
		const int uw = units_wide(s.width, s.depth);
		const Rect2i rect(s.place, Vector2i(uw, s.height));
		if (rect.position.y < 0 || rect.get_end().x > PAGED_WIDTH || rect.get_end().y > PAGED_HEIGHT) {
			error_text = vformat("\"%s\" at (%d, %d) runs off the atlas.", s.name, s.place.x, s.place.y);
			return ERR_PARAMETER_RANGE_ERROR;
		}
		Vector2i origin;
		if (s.page >= 0) {
			origin = Vector2i((s.page % PAGE_COLUMNS) * PAGE_WIDTH, (s.page / PAGE_COLUMNS) * PAGE_HEIGHT);
		} else {
			origin = Vector2i(s.place.x / PAGE_WIDTH * PAGE_WIDTH, s.place.y / PAGE_HEIGHT * PAGE_HEIGHT);
		}
		if (rect.position.x < origin.x || rect.position.y < origin.y || rect.get_end().x > origin.x + _window_units(s.depth) || rect.get_end().y > origin.y + PAGE_HEIGHT) {
			error_text = vformat("\"%s\" at (%d, %d) isn't inside its page's 256x256-texel window.", s.name, s.place.x, s.place.y);
			return ERR_PARAMETER_RANGE_ERROR;
		}
		if (s.window && (((s.place.x - origin.x) * (16 / _bits(s.depth))) % s.width != 0 || (s.place.y - origin.y) % s.height != 0)) {
			error_text = vformat("\"%s\" at (%d, %d) repeats, so it must sit at a multiple of its own size from its page's corner.", s.name, s.place.x, s.place.y);
			return ERR_PARAMETER_RANGE_ERROR;
		}
		if (!_is_free(rect)) {
			error_text = vformat("\"%s\" at (%d, %d) overlaps another texture.", s.name, s.place.x, s.place.y);
			return ERR_ALREADY_IN_USE;
		}
		record(i, s.place, origin);
	}

	// 2. Palettes at fixed places. The same palette may be given the same place more than once.
	struct PalettePlace {
		Vector<uint16_t> units;
		Vector2i place;
	};
	Vector<PalettePlace> palettes;
	auto add_palette_piece = [&](const String &p_name, const Vector2i &p_place, const Vector<uint16_t> &p_units) {
		Piece piece;
		piece.name = p_name;
		piece.palette = true;
		piece.rect = Rect2i(p_place, Vector2i(p_units.size(), 1));
		piece.units = p_units;
		pieces.push_back(piece);
		PalettePlace pp;
		pp.units = p_units;
		pp.place = p_place;
		palettes.push_back(pp);
	};
	auto set_palette = [&](int p_source, const Vector2i &p_place) {
		const int pi = placed_of_source[p_source];
		if (pi >= 0) {
			placed.write[pi].palette_place = p_place;
			placed.write[pi].palette_size = sources[p_source].palette.size();
		}
	};
	for (int i = 0; i < sources.size(); i++) {
		const Source &s = sources[i];
		if (s.palette.is_empty() || s.palette_place.x < 0) {
			continue;
		}
		const Rect2i rect(s.palette_place, Vector2i(s.palette.size(), 1));
		if (rect.position.y < 0 || rect.get_end().x > PAGED_WIDTH || rect.get_end().y > PAGED_HEIGHT) {
			error_text = vformat("\"%s\"'s palette at (%d, %d) runs off the atlas.", s.name, s.palette_place.x, s.palette_place.y);
			return ERR_PARAMETER_RANGE_ERROR;
		}
		bool shared = false;
		for (const PalettePlace &pp : palettes) {
			if (pp.place == s.palette_place && pp.units == s.palette) {
				shared = true;
				break;
			}
		}
		if (!shared) {
			// A fixed palette may lie over other palettes where their units agree (a 16-colour palette inside a
			// 256-colour one, as some source data has them); never over a texture.
			if (!_palette_fits(rect, s.palette)) {
				error_text = vformat("\"%s\"'s palette at (%d, %d) overlaps a texture or a palette with other colours.", s.name, s.palette_place.x, s.palette_place.y);
				return ERR_ALREADY_IN_USE;
			}
			_put(rect, s.palette, 0);
			add_palette_piece(s.name + ":palette", s.palette_place, s.palette);
		}
	}

	// 3. The other textures, in order.
	for (int i = 0; i < sources.size(); i++) {
		const Source &s = sources[i];
		if (s.place.x >= 0) {
			continue;
		}
		Vector2i where;
		Vector2i origin;
		if (!_find_texture_place(s, units_wide(s.width, s.depth), where, origin)) {
			error_text = vformat("The atlas is full: no room for \"%s\" (%dx%d texels, %d-bit%s). %s", s.name, s.width, s.height, _bits(s.depth), s.page >= 0 ? vformat(", page %d", s.page) : String(), _contents_summary());
			return ERR_OUT_OF_MEMORY;
		}
		record(i, where, origin);
	}

	// 4. The palettes: fixed ones noted, the rest placed, an equal palette shared.
	for (int i = 0; i < sources.size(); i++) {
		const Source &s = sources[i];
		if (s.palette.is_empty()) {
			continue;
		}
		if (s.palette_place.x >= 0) {
			set_palette(i, s.palette_place);
			continue;
		}
		Vector2i where(-1, -1);
		for (const PalettePlace &pp : palettes) {
			if (pp.units == s.palette) {
				where = pp.place;
				break;
			}
		}
		if (where.x < 0) {
			if (!_find_palette_place(s.palette.size(), where)) {
				error_text = vformat("The atlas is full: no room for \"%s\"'s palette (%d colours). %s", s.name, s.palette.size(), _contents_summary());
				return ERR_OUT_OF_MEMORY;
			}
			_put(Rect2i(where, Vector2i(s.palette.size(), 1)), s.palette, 0);
			add_palette_piece(s.name + ":palette", where, s.palette);
		}
		set_palette(i, where);
	}

	built = true;
	return OK;
}

String TextureAtlasBuilder::get_error_text() const {
	return error_text;
}

bool TextureAtlasBuilder::find_placed(const String &p_name, Placed &r_placed) const {
	HashMap<String, int>::ConstIterator it = placed_index.find(p_name);
	if (!it) {
		return false;
	}
	r_placed = placed[it->value];
	return true;
}

// The plain layout.

bool TextureAtlasBuilder::add_plain_texture(const String &p_name, const Ref<Image> &p_image) {
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), false);
	ERR_FAIL_COND_V_MSG(plain_index.has(p_name), false, vformat("A texture named \"%s\" is already in the atlas.", p_name));
	Ref<Image> image = p_image->duplicate();
	if (image->is_compressed()) {
		ERR_FAIL_COND_V_MSG(image->decompress() != OK, false, vformat("\"%s\" can't be decompressed.", p_name));
	}
	if (image->has_mipmaps()) {
		image->clear_mipmaps();
	}
	image->convert(Image::FORMAT_RGBA8);
	plain_index[p_name] = plain_sources.size();
	plain_sources.push_back({ p_name, image });
	plain_placed.clear();
	plain_image.unref();
	return true;
}

void TextureAtlasBuilder::clear_plain() {
	plain_sources.clear();
	plain_placed.clear();
	plain_index.clear();
	plain_image.unref();
	plain_error_text = String();
}

Vector<Point2i> TextureAtlasBuilder::_pack_in_order(const Vector<Size2i> &p_sizes, int p_width, int &r_height) {
	// Rows, left to right in the list's order; a row starts below the tallest of the one before.
	Vector<Point2i> places;
	int x = 0;
	int y = 0;
	int row_height = 0;
	for (const Size2i &s : p_sizes) {
		if (x > 0 && x + s.width > p_width) {
			x = 0;
			y += row_height;
			row_height = 0;
		}
		places.push_back(Point2i(x, y));
		x += s.width;
		row_height = MAX(row_height, s.height);
	}
	r_height = y + row_height;
	return places;
}

Error TextureAtlasBuilder::build_plain(int p_padding, int p_max_width, PlainPacking p_packing) {
	plain_placed.clear();
	plain_image.unref();
	plain_error_text = String();
	if (plain_sources.is_empty()) {
		plain_error_text = "The atlas has no textures.";
		return ERR_INVALID_DATA;
	}
	if (p_padding < 0 || p_max_width <= 0) {
		plain_error_text = vformat("Padding %d and a largest width of %d can't be used.", p_padding, p_max_width);
		return ERR_INVALID_PARAMETER;
	}

	Vector<Size2i> sizes;
	int widest = 0;
	int64_t area = 0;
	for (const PlainSource &s : plain_sources) {
		const Size2i padded = s.image->get_size() + Size2i(p_padding * 2, p_padding * 2);
		sizes.push_back(padded);
		widest = MAX(widest, padded.width);
		area += int64_t(padded.width) * padded.height;
	}
	for (int i = 0; i < sizes.size(); i++) {
		if (sizes[i].width > p_max_width) {
			plain_error_text = vformat("\"%s\" is %d texels wide with its padding, wider than the atlas may be (%d).", plain_sources[i].name, sizes[i].width, p_max_width);
			return ERR_OUT_OF_MEMORY;
		}
	}

	Vector<Point2i> places;
	Size2i size;
	if (p_packing == PLAIN_PACK_TIGHT) {
		Geometry2D::make_atlas(sizes, places, size);
		if (places.size() != sizes.size() || size.width > p_max_width) {
			plain_error_text = vformat("The tight packing needs a width of %d, more than the atlas may be (%d).", size.width, p_max_width);
			return ERR_OUT_OF_MEMORY;
		}
	} else {
		// The narrowest power of two (or the largest width) that keeps the atlas no taller than it is wide.
		int width = MAX(int(Math::nearest_power_of_2_templated(uint32_t(widest))), int(Math::nearest_power_of_2_templated(uint32_t(Math::ceil(Math::sqrt(double(area)))))));
		width = MIN(width, p_max_width);
		while (true) {
			int height = 0;
			places = _pack_in_order(sizes, width, height);
			size = Size2i(width, height);
			if (height <= width || width >= p_max_width) {
				break;
			}
			width = MIN(width * 2, p_max_width);
		}
		// Trim the unused width on the right.
		int used_width = 0;
		for (int i = 0; i < places.size(); i++) {
			used_width = MAX(used_width, places[i].x + sizes[i].width);
		}
		size.width = used_width;
	}
	if (size.width > Image::MAX_WIDTH || size.height > Image::MAX_HEIGHT) {
		plain_error_text = vformat("The atlas would be %dx%d, larger than a picture can be.", size.width, size.height);
		return ERR_OUT_OF_MEMORY;
	}

	Ref<Image> atlas = Image::create_empty(size.width, size.height, false, Image::FORMAT_RGBA8);
	for (int i = 0; i < plain_sources.size(); i++) {
		const Ref<Image> &src = plain_sources[i].image;
		const Size2i s = src->get_size();
		const Point2i at = places[i] + Point2i(p_padding, p_padding);
		atlas->blit_rect(src, Rect2i(Point2i(), s), at);
		// The padding repeats the nearest edge texel.
		for (int y = -p_padding; y < s.height + p_padding; y++) {
			for (int x = -p_padding; x < s.width + p_padding; x++) {
				if (x >= 0 && x < s.width && y >= 0 && y < s.height) {
					continue;
				}
				atlas->set_pixel(at.x + x, at.y + y, src->get_pixel(CLAMP(x, 0, s.width - 1), CLAMP(y, 0, s.height - 1)));
			}
		}
		plain_placed.push_back({ plain_sources[i].name, Rect2i(at, s) });
	}
	plain_image = atlas;
	return OK;
}

String TextureAtlasBuilder::get_plain_error_text() const {
	return plain_error_text;
}

Ref<Image> TextureAtlasBuilder::get_plain_image() const {
	ERR_FAIL_COND_V_MSG(plain_image.is_null(), Ref<Image>(), "Build the plain atlas first.");
	return plain_image;
}

Dictionary TextureAtlasBuilder::get_plain_place(const String &p_name) const {
	if (plain_image.is_null() || !plain_index.has(p_name)) {
		return Dictionary();
	}
	const Rect2i rect = plain_placed[plain_index[p_name]].rect;
	const Vector2 size = plain_image->get_size();
	Dictionary d;
	d["rect"] = rect;
	d["uv_rect"] = Rect2(Vector2(rect.position) / size, Vector2(rect.size) / size);
	return d;
}

PackedStringArray TextureAtlasBuilder::get_plain_names() const {
	PackedStringArray names;
	for (const PlainPlaced &p : plain_placed) {
		names.push_back(p.name);
	}
	return names;
}

Ref<TextureAtlasMap> TextureAtlasBuilder::make_plain_map(const StringName &p_atlas_name) const {
	ERR_FAIL_COND_V_MSG(plain_image.is_null(), Ref<TextureAtlasMap>(), "Build the plain atlas first.");
	Ref<TextureAtlasMap> map;
	map.instantiate();
	map->set_atlas_name(p_atlas_name);
	map->set_layout(TextureAtlasDefinition::LAYOUT_PLAIN);
	map->set_size(plain_image->get_size());
	map->set_data(plain_image->get_data());
	Dictionary places;
	for (const PlainPlaced &p : plain_placed) {
		places[p.name] = get_plain_place(p.name);
	}
	map->set_places(places);
	return map;
}

Ref<Image> TextureAtlasBuilder::get_paged_image() const {
	ERR_FAIL_COND_V_MSG(!built, Ref<Image>(), "Build the atlas first.");
	return Image::create_from_data(PAGED_WIDTH, PAGED_HEIGHT, false, Image::FORMAT_RG8, _bytes_from_units(picture));
}

PackedByteArray TextureAtlasBuilder::get_paged_bytes() const {
	ERR_FAIL_COND_V_MSG(!built, PackedByteArray(), "Build the atlas first.");
	return _bytes_from_units(picture);
}

Array TextureAtlasBuilder::get_pieces() const {
	Array result;
	for (const Piece &p : pieces) {
		Dictionary d;
		d["name"] = p.name;
		d["palette"] = p.palette;
		d["rect"] = p.rect;
		d["data"] = _bytes_from_units(p.units);
		result.push_back(d);
	}
	return result;
}

Dictionary TextureAtlasBuilder::get_place(const String &p_name) const {
	Placed p;
	if (!find_placed(p_name, p)) {
		return Dictionary();
	}
	Dictionary d;
	d["rect"] = p.rect;
	d["page_origin"] = p.page_origin;
	d["page"] = p.page;
	d["uv_rect"] = p.uv_rect;
	d["depth"] = p.depth;
	d["palette_place"] = p.palette_place;
	d["palette_size"] = p.palette_size;
	d["window_mask"] = p.window_mask;
	d["window_offset"] = p.window_offset;
	return d;
}

PackedStringArray TextureAtlasBuilder::get_names() const {
	PackedStringArray names;
	for (const Placed &p : placed) {
		names.push_back(p.name);
	}
	return names;
}

void TextureAtlasBuilder::_bind_methods() {
	ClassDB::bind_static_method("TextureAtlasBuilder", D_METHOD("color_to_unit", "color", "semi_transparent_from_alpha"), &TextureAtlasBuilder::color_to_unit, DEFVAL(true));
	ClassDB::bind_static_method("TextureAtlasBuilder", D_METHOD("unit_to_color", "unit"), &TextureAtlasBuilder::unit_to_color);
	ClassDB::bind_static_method("TextureAtlasBuilder", D_METHOD("units_wide", "width", "depth"), &TextureAtlasBuilder::units_wide);
	ClassDB::bind_method(D_METHOD("set_semi_transparent_from_alpha", "enabled"), &TextureAtlasBuilder::set_semi_transparent_from_alpha);
	ClassDB::bind_method(D_METHOD("is_semi_transparent_from_alpha"), &TextureAtlasBuilder::is_semi_transparent_from_alpha);
	ClassDB::bind_method(D_METHOD("clear"), &TextureAtlasBuilder::clear);
	ClassDB::bind_method(D_METHOD("add_texture", "name", "image", "depth", "place", "page", "palette", "palette_place"), &TextureAtlasBuilder::add_texture, DEFVAL(Vector2i(-1, -1)), DEFVAL(-1), DEFVAL(PackedByteArray()), DEFVAL(Vector2i(-1, -1)));
	ClassDB::bind_method(D_METHOD("add_indexed_texture", "name", "indices", "width", "height", "depth", "palette", "place", "page", "palette_place"), &TextureAtlasBuilder::add_indexed_texture, DEFVAL(Vector2i(-1, -1)), DEFVAL(-1), DEFVAL(Vector2i(-1, -1)));
	ClassDB::bind_method(D_METHOD("add_packed_texture", "name", "units", "width", "height", "depth", "palette", "place", "page", "palette_place"), &TextureAtlasBuilder::add_packed_texture, DEFVAL(PackedByteArray()), DEFVAL(Vector2i(-1, -1)), DEFVAL(-1), DEFVAL(Vector2i(-1, -1)));
	ClassDB::bind_method(D_METHOD("set_texture_window", "name", "window"), &TextureAtlasBuilder::set_texture_window);
	ClassDB::bind_static_method("TextureAtlasBuilder", D_METHOD("can_have_window", "width", "height"), &TextureAtlasBuilder::can_have_window);
	ClassDB::bind_method(D_METHOD("build_paged"), &TextureAtlasBuilder::build_paged);
	ClassDB::bind_method(D_METHOD("get_error_text"), &TextureAtlasBuilder::get_error_text);
	ClassDB::bind_method(D_METHOD("add_plain_texture", "name", "image"), &TextureAtlasBuilder::add_plain_texture);
	ClassDB::bind_method(D_METHOD("clear_plain"), &TextureAtlasBuilder::clear_plain);
	ClassDB::bind_method(D_METHOD("build_plain", "padding", "max_width", "packing"), &TextureAtlasBuilder::build_plain, DEFVAL(0), DEFVAL(2048), DEFVAL(PLAIN_PACK_IN_ORDER));
	ClassDB::bind_method(D_METHOD("get_plain_error_text"), &TextureAtlasBuilder::get_plain_error_text);
	ClassDB::bind_method(D_METHOD("get_plain_image"), &TextureAtlasBuilder::get_plain_image);
	ClassDB::bind_method(D_METHOD("get_plain_place", "name"), &TextureAtlasBuilder::get_plain_place);
	ClassDB::bind_method(D_METHOD("get_plain_names"), &TextureAtlasBuilder::get_plain_names);
	ClassDB::bind_method(D_METHOD("make_plain_map", "atlas_name"), &TextureAtlasBuilder::make_plain_map);
	ClassDB::bind_method(D_METHOD("get_paged_image"), &TextureAtlasBuilder::get_paged_image);
	ClassDB::bind_method(D_METHOD("get_paged_bytes"), &TextureAtlasBuilder::get_paged_bytes);
	ClassDB::bind_method(D_METHOD("get_pieces"), &TextureAtlasBuilder::get_pieces);
	ClassDB::bind_method(D_METHOD("get_place", "name"), &TextureAtlasBuilder::get_place);
	ClassDB::bind_method(D_METHOD("get_names"), &TextureAtlasBuilder::get_names);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "semi_transparent_from_alpha"), "set_semi_transparent_from_alpha", "is_semi_transparent_from_alpha");

	BIND_CONSTANT(PAGED_WIDTH);
	BIND_CONSTANT(PAGED_HEIGHT);
	BIND_CONSTANT(PAGE_WIDTH);
	BIND_CONSTANT(PAGE_HEIGHT);

	BIND_ENUM_CONSTANT(PLAIN_PACK_IN_ORDER);
	BIND_ENUM_CONSTANT(PLAIN_PACK_TIGHT);
}

TextureAtlasBuilder::TextureAtlasBuilder() {
	for (int i = 0; i < PAGE_COLUMNS * PAGE_ROWS; i++) {
		column_depth[i] = -1;
	}
}
