/**************************************************************************/
/*  texture_atlas_table.h                                                 */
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

#include "core/io/resource.h"
#include "core/variant/typed_array.h"

// One texture's place in the project's atlas table: which atlas it goes in,
// its order there, and the settings it is packed with. The table only takes
// effect at export; a texture's import is never changed by it.
class TextureAtlasEntry : public Resource {
	GDCLASS(TextureAtlasEntry, Resource);

public:
	enum Repeat {
		REPEAT_AUTO,
		REPEAT_CLAMP,
		REPEAT_ENABLED,
	};

	enum ColorDepth {
		COLOR_DEPTH_16_BIT,
		COLOR_DEPTH_8_BIT_INDEXED,
		COLOR_DEPTH_4_BIT_INDEXED,
	};

private:
	String uid; // "uid://..." text, so the saved table stays readable in a diff.
	String texture_path;
	StringName atlas;
	int order = 0;
	Repeat repeat = REPEAT_AUTO;
	ColorDepth color_depth = COLOR_DEPTH_16_BIT;
	String palette; // Empty: worked out at export.
	int page = -1; // -1: any page.
	Vector2i place = Vector2i(-1, -1); // (-1, -1): placed at export.
	Vector2i palette_place = Vector2i(-1, -1); // (-1, -1): placed at export.
	bool missing = false;

protected:
	static void _bind_methods();

public:
	void set_uid(const String &p_uid);
	String get_uid() const;
	void set_texture_path(const String &p_path);
	String get_texture_path() const;
	void set_atlas(const StringName &p_atlas);
	StringName get_atlas() const;
	void set_order(int p_order);
	int get_order() const;
	void set_repeat(Repeat p_repeat);
	Repeat get_repeat() const;
	void set_color_depth(ColorDepth p_depth);
	ColorDepth get_color_depth() const;
	void set_palette(const String &p_palette);
	String get_palette() const;
	void set_page(int p_page);
	int get_page() const;
	void set_place(const Vector2i &p_place);
	Vector2i get_place() const;
	void set_palette_place(const Vector2i &p_place);
	Vector2i get_palette_place() const;
	void set_missing(bool p_missing);
	bool is_missing() const;
};

// One atlas: its name, layout and padding. Its textures are the table's
// entries naming it, in their order.
class TextureAtlasDefinition : public Resource {
	GDCLASS(TextureAtlasDefinition, Resource);

public:
	enum Layout {
		LAYOUT_PLAIN,
		LAYOUT_PAGED,
	};

private:
	StringName atlas_name;
	Layout layout = LAYOUT_PLAIN;
	int padding = 0;

protected:
	static void _bind_methods();

public:
	void set_atlas_name(const StringName &p_name);
	StringName get_atlas_name() const;
	void set_layout(Layout p_layout);
	Layout get_layout() const;
	void set_padding(int p_padding);
	int get_padding() const;
};

// The project's atlas table: one committed resource mapping textures to
// atlases, keyed by each texture's UID with its path as the fallback.
class TextureAtlasTable : public Resource {
	GDCLASS(TextureAtlasTable, Resource);

	TypedArray<TextureAtlasDefinition> atlases;
	TypedArray<TextureAtlasEntry> entries;

	static String _uid_text_for_path(const String &p_path);

protected:
	static void _bind_methods();

public:
	static String get_project_table_path();

	void set_atlases(const TypedArray<TextureAtlasDefinition> &p_atlases);
	TypedArray<TextureAtlasDefinition> get_atlases() const;
	void set_entries(const TypedArray<TextureAtlasEntry> &p_entries);
	TypedArray<TextureAtlasEntry> get_entries() const;

	Ref<TextureAtlasDefinition> get_atlas(const StringName &p_name) const;
	Ref<TextureAtlasDefinition> add_atlas(const StringName &p_name, TextureAtlasDefinition::Layout p_layout = TextureAtlasDefinition::LAYOUT_PLAIN);

	// Finds a texture's entry: by its UID first, then by path.
	int find_entry(const String &p_path) const;
	// Where an entry's texture is now, or "" if it can't be found. Looks up the
	// UID; if that doesn't lead to the entry's path, the path wins when its file
	// exists, and the UID's path is taken when only that one does. With
	// p_write_back, the entry's path, UID and missing flag are brought up to date.
	String resolve_entry(int p_index, bool p_write_back = true);

	Ref<TextureAtlasEntry> add_texture(const String &p_path, const StringName &p_atlas);
	bool remove_texture(const String &p_path);
	// The entries of one atlas, in their order.
	TypedArray<TextureAtlasEntry> get_atlas_entries(const StringName &p_atlas) const;
	// Moves an entry to another place in its atlas's list, renumbering the rest.
	void move_entry(const String &p_path, int p_new_order);

	// Kept in step by the editor. Each returns whether the table changed.
	bool update_path_after_move(const String &p_old_path, const String &p_new_path);
	bool mark_missing(const String &p_path);
	bool mark_folder_missing(const String &p_folder);
	// The entries whose textures can't be found, as their paths (export warnings).
	PackedStringArray get_missing_paths();
};

VARIANT_ENUM_CAST(TextureAtlasEntry::Repeat);
VARIANT_ENUM_CAST(TextureAtlasEntry::ColorDepth);
VARIANT_ENUM_CAST(TextureAtlasDefinition::Layout);
