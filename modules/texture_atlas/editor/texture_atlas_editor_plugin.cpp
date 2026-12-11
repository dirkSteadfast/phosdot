/**************************************************************************/
/*  texture_atlas_editor_plugin.cpp                                       */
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

#include "texture_atlas_editor_plugin.h"

#include "../texture_atlas_table.h"
#include "texture_atlas_dock.h"
#include "texture_atlas_export_plugin.h"

#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/object/callable_mp.h"
#include "editor/docks/filesystem_dock.h"

Ref<TextureAtlasTable> TextureAtlasEditorPlugin::_load_table() const {
	const String path = TextureAtlasTable::get_project_table_path();
	if (path.is_empty() || !FileAccess::exists(path)) {
		return Ref<TextureAtlasTable>();
	}
	// The cached instance, so an open Inspector and this plugin edit the same table.
	return ResourceLoader::load(path, "TextureAtlasTable", ResourceFormatLoader::CACHE_MODE_REUSE);
}

void TextureAtlasEditorPlugin::_save_table(const Ref<TextureAtlasTable> &p_table) const {
	const String path = TextureAtlasTable::get_project_table_path();
	const Error err = ResourceSaver::save(p_table, path);
	ERR_FAIL_COND_MSG(err != OK, vformat("Couldn't save the atlas table \"%s\".", path));
}

void TextureAtlasEditorPlugin::_files_moved(const String &p_old_file, const String &p_new_file) {
	Ref<TextureAtlasTable> table = _load_table();
	if (table.is_valid() && table->update_path_after_move(p_old_file, p_new_file)) {
		print_verbose(vformat("Atlas table: \"%s\" -> \"%s\".", p_old_file, p_new_file));
		_save_table(table);
	}
}

void TextureAtlasEditorPlugin::_file_removed(const String &p_file) {
	Ref<TextureAtlasTable> table = _load_table();
	if (table.is_valid() && table->mark_missing(p_file)) {
		_save_table(table);
	}
}

void TextureAtlasEditorPlugin::_folder_removed(const String &p_folder) {
	Ref<TextureAtlasTable> table = _load_table();
	if (table.is_valid() && table->mark_folder_missing(p_folder)) {
		_save_table(table);
	}
}

void TextureAtlasEditorPlugin::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			FileSystemDock *dock = FileSystemDock::get_singleton();
			if (dock && !connected) {
				dock->connect("files_moved", callable_mp(this, &TextureAtlasEditorPlugin::_files_moved));
				dock->connect("file_removed", callable_mp(this, &TextureAtlasEditorPlugin::_file_removed));
				dock->connect("folder_removed", callable_mp(this, &TextureAtlasEditorPlugin::_folder_removed));
				connected = true;
			}
			if (export_plugin.is_null()) {
				export_plugin.instantiate();
				add_export_plugin(export_plugin);
			}
			if (!atlas_dock) {
				atlas_dock = memnew(TextureAtlasDock);
				add_dock(atlas_dock);
			}
		} break;
		case NOTIFICATION_EXIT_TREE: {
			FileSystemDock *dock = FileSystemDock::get_singleton();
			if (dock && connected) {
				dock->disconnect("files_moved", callable_mp(this, &TextureAtlasEditorPlugin::_files_moved));
				dock->disconnect("file_removed", callable_mp(this, &TextureAtlasEditorPlugin::_file_removed));
				dock->disconnect("folder_removed", callable_mp(this, &TextureAtlasEditorPlugin::_folder_removed));
			}
			connected = false;
			if (export_plugin.is_valid()) {
				remove_export_plugin(export_plugin);
				export_plugin.unref();
			}
			if (atlas_dock) {
				remove_dock(atlas_dock);
				memdelete(atlas_dock);
				atlas_dock = nullptr;
			}
		} break;
	}
}
