/**************************************************************************/
/*  texture_atlas_map.h                                                   */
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

#include "core/io/image.h"
#include "core/io/resource.h"

// One atlas as built at export: its picture and where each texture went. A
// game that draws from the atlas itself (by page and palette) reads it from
// get_map_path() in the exported project; in the editor there is none, and
// the textures are still their own files.
class TextureAtlasMap : public Resource {
	GDCLASS(TextureAtlasMap, Resource);

	StringName atlas_name;
	int layout = 0;
	Vector2i size;
	PackedByteArray data;
	Dictionary places;
	Array pieces;

protected:
	static void _bind_methods();

public:
	static String get_map_path(const StringName &p_atlas_name);
	// A plain atlas's texture in an exported project; its map then holds no picture of its own.
	static String get_texture_path(const StringName &p_atlas_name);

	void set_atlas_name(const StringName &p_name);
	StringName get_atlas_name() const;
	void set_layout(int p_layout);
	int get_layout() const;
	void set_size(const Vector2i &p_size);
	Vector2i get_size() const;
	void set_data(const PackedByteArray &p_data);
	PackedByteArray get_data() const;
	void set_places(const Dictionary &p_places);
	Dictionary get_places() const;
	void set_pieces(const Array &p_pieces);
	Array get_pieces() const;

	bool has_texture(const String &p_path) const;
	Dictionary get_place(const String &p_path) const;
	Ref<Image> get_image() const;
};
