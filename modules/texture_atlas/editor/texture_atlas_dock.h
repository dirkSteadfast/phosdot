/**************************************************************************/
/*  texture_atlas_dock.h                                                  */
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

#include "editor/docks/editor_dock.h"

class Button;
class LineEdit;
class OptionButton;
class Tree;
class TreeItem;
class Label;
class TextureAtlasTable;

// The "Texture Atlases" dock: the project's atlases and their textures in
// order. Textures are dropped in from the FileSystem dock, dragged to reorder
// them or to move them to another atlas, and an atlas or texture picked here
// is edited in the Inspector. Every change is made to the table only (its
// saved resource shows just that) and can be undone.
class TextureAtlasDock : public EditorDock {
	GDCLASS(TextureAtlasDock, EditorDock);

	Ref<TextureAtlasTable> table;

	Label *no_table_label = nullptr;
	Button *create_table_button = nullptr;
	LineEdit *atlas_name_edit = nullptr;
	OptionButton *atlas_layout_option = nullptr;
	Button *add_atlas_button = nullptr;
	Button *remove_button = nullptr;
	Tree *tree = nullptr;

	bool save_queued = false;
	bool refresh_queued = false;
	Vector<Ref<Resource>> watched; // The table's atlases and entries whose "changed" signal is connected.

	void _load_table();
	void _watch();
	void _unwatch();
	void _resource_changed();
	void _save_and_refresh();
	void _refresh();
	void _update_buttons();

	void _restore(const Dictionary &p_snapshot);
	void _commit(const String &p_action, const Dictionary &p_before);

	void _create_table();
	void _add_atlas();
	void _remove_selected();
	void _item_selected();
	void _name_text_changed(const String &p_text);

	Variant get_drag_data_fw(const Point2 &p_point, Control *p_from);
	bool can_drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from) const;
	void drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from);
	// Where a drop at p_point puts textures: the atlas, and the place in its
	// list (-1: at its end). False when it can't take them.
	bool _drop_target(const Point2 &p_point, StringName &r_atlas, int &r_order) const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	// The edits the dock makes, on a table, without the editor (the unit tests
	// call these). Each returns whether the table changed.
	// The table's state, to undo and redo a change: the atlas and entry lists
	// and each entry's atlas and order.
	static Dictionary snapshot(const Ref<TextureAtlasTable> &p_table);
	static void restore(const Ref<TextureAtlasTable> &p_table, const Dictionary &p_snapshot);
	// Textures into an atlas at a place in its list (-1: the end), in the
	// given order; one already in another atlas moves. (A drop keeps only
	// textures before it calls this.)
	static bool add_textures_to(const Ref<TextureAtlasTable> &p_table, const PackedStringArray &p_paths, const StringName &p_atlas, int p_order = -1);
	// A listed texture to a place in an atlas's list (-1: the end), counted in
	// the list as it is before the move (as a drop's place is).
	static bool move_texture_to(const Ref<TextureAtlasTable> &p_table, const String &p_path, const StringName &p_atlas, int p_order);
	// Only an empty atlas is removed.
	static bool remove_atlas_from(const Ref<TextureAtlasTable> &p_table, const StringName &p_name);

	void set_table(const Ref<TextureAtlasTable> &p_table);
	Ref<TextureAtlasTable> get_table() const { return table; }

	TextureAtlasDock();
	~TextureAtlasDock();
};
