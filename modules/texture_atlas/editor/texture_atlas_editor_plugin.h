/**************************************************************************/
/*  texture_atlas_editor_plugin.h                                         */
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

#include "texture_atlas_export_plugin.h"

#include "editor/plugins/editor_plugin.h"

class TextureAtlasTable;
class TextureAtlasDock;

// Keeps the project's atlas table in step with the FileSystem dock: a moved or
// renamed texture's entry follows it, and a removed one is kept and marked
// missing, so an undo or a re-add finds it again. It also adds the export
// plugin that builds the atlases, and the "Texture Atlases" dock.
class TextureAtlasEditorPlugin : public EditorPlugin {
	GDCLASS(TextureAtlasEditorPlugin, EditorPlugin);

	bool connected = false;
	Ref<TextureAtlasExportPlugin> export_plugin; // Builds the paged atlases at export.
	TextureAtlasDock *atlas_dock = nullptr; // The "Texture Atlases" dock.

	Ref<TextureAtlasTable> _load_table() const;
	void _save_table(const Ref<TextureAtlasTable> &p_table) const;

	void _files_moved(const String &p_old_file, const String &p_new_file);
	void _file_removed(const String &p_file);
	void _folder_removed(const String &p_folder);

protected:
	void _notification(int p_what);

public:
	virtual String get_plugin_name() const override { return "TextureAtlas"; }
};
