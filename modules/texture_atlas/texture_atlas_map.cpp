/**************************************************************************/
/*  texture_atlas_map.cpp                                                 */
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

#include "texture_atlas_map.h"

#include "core/io/resource_loader.h"
#include "core/object/class_db.h"
#include "scene/resources/texture.h"

String TextureAtlasMap::get_map_path(const StringName &p_atlas_name) {
	return "res://.texture_atlas/" + String(p_atlas_name).validate_filename() + ".res";
}

String TextureAtlasMap::get_texture_path(const StringName &p_atlas_name) {
	return "res://.texture_atlas/" + String(p_atlas_name).validate_filename() + "_texture.res";
}

void TextureAtlasMap::set_atlas_name(const StringName &p_name) {
	atlas_name = p_name;
}

StringName TextureAtlasMap::get_atlas_name() const {
	return atlas_name;
}

void TextureAtlasMap::set_layout(int p_layout) {
	layout = p_layout;
}

int TextureAtlasMap::get_layout() const {
	return layout;
}

void TextureAtlasMap::set_size(const Vector2i &p_size) {
	size = p_size;
}

Vector2i TextureAtlasMap::get_size() const {
	return size;
}

void TextureAtlasMap::set_data(const PackedByteArray &p_data) {
	data = p_data;
}

PackedByteArray TextureAtlasMap::get_data() const {
	return data;
}

void TextureAtlasMap::set_places(const Dictionary &p_places) {
	places = p_places;
}

Dictionary TextureAtlasMap::get_places() const {
	return places;
}

void TextureAtlasMap::set_pieces(const Array &p_pieces) {
	pieces = p_pieces;
}

Array TextureAtlasMap::get_pieces() const {
	return pieces;
}

bool TextureAtlasMap::has_texture(const String &p_path) const {
	return places.has(p_path);
}

Dictionary TextureAtlasMap::get_place(const String &p_path) const {
	return places.get(p_path, Dictionary());
}

Ref<Image> TextureAtlasMap::get_image() const {
	if (layout == 0) {
		// The plain layout: RGBA8, or, as exported, the atlas's texture.
		if (data.is_empty()) {
			const Ref<Texture2D> texture = ResourceLoader::load(get_texture_path(atlas_name));
			return texture.is_valid() ? texture->get_image() : Ref<Image>();
		}
		ERR_FAIL_COND_V(size.x <= 0 || size.y <= 0 || data.size() != size.x * size.y * 4, Ref<Image>());
		return Image::create_from_data(size.x, size.y, false, Image::FORMAT_RGBA8, data);
	}
	ERR_FAIL_COND_V(size.x <= 0 || size.y <= 0 || data.size() != size.x * size.y * 2, Ref<Image>());
	// The paged layout: one 16-bit unit a pixel, the low byte in red.
	return Image::create_from_data(size.x, size.y, false, Image::FORMAT_RG8, data);
}

void TextureAtlasMap::_bind_methods() {
	ClassDB::bind_static_method("TextureAtlasMap", D_METHOD("get_map_path", "atlas_name"), &TextureAtlasMap::get_map_path);
	ClassDB::bind_static_method("TextureAtlasMap", D_METHOD("get_texture_path", "atlas_name"), &TextureAtlasMap::get_texture_path);
	ClassDB::bind_method(D_METHOD("set_atlas_name", "name"), &TextureAtlasMap::set_atlas_name);
	ClassDB::bind_method(D_METHOD("get_atlas_name"), &TextureAtlasMap::get_atlas_name);
	ClassDB::bind_method(D_METHOD("set_layout", "layout"), &TextureAtlasMap::set_layout);
	ClassDB::bind_method(D_METHOD("get_layout"), &TextureAtlasMap::get_layout);
	ClassDB::bind_method(D_METHOD("set_size", "size"), &TextureAtlasMap::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &TextureAtlasMap::get_size);
	ClassDB::bind_method(D_METHOD("set_data", "data"), &TextureAtlasMap::set_data);
	ClassDB::bind_method(D_METHOD("get_data"), &TextureAtlasMap::get_data);
	ClassDB::bind_method(D_METHOD("set_places", "places"), &TextureAtlasMap::set_places);
	ClassDB::bind_method(D_METHOD("get_places"), &TextureAtlasMap::get_places);
	ClassDB::bind_method(D_METHOD("set_pieces", "pieces"), &TextureAtlasMap::set_pieces);
	ClassDB::bind_method(D_METHOD("get_pieces"), &TextureAtlasMap::get_pieces);
	ClassDB::bind_method(D_METHOD("has_texture", "path"), &TextureAtlasMap::has_texture);
	ClassDB::bind_method(D_METHOD("get_place", "path"), &TextureAtlasMap::get_place);
	ClassDB::bind_method(D_METHOD("get_image"), &TextureAtlasMap::get_image);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "atlas_name"), "set_atlas_name", "get_atlas_name");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "layout", PROPERTY_HINT_ENUM, "Plain,Paged"), "set_layout", "get_layout");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2I, "size"), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_BYTE_ARRAY, "data"), "set_data", "get_data");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "places"), "set_places", "get_places");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "pieces"), "set_pieces", "get_pieces");
}
