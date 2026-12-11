/**************************************************************************/
/*  texture_atlas_export_plugin.h                                         */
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
#include "texture_atlas_plain_export.h"

#include "editor/export/editor_export_plugin.h"

// With rendering/textures/atlas/build_at_export on (off by default), packs each
// atlas in the project's atlas table at the start of an export and adds its
// TextureAtlasMap at TextureAtlasMap.get_map_path().
// - A paged atlas: its map holds the picture; meshes, materials and textures
//   are left as they are, for a game that draws from the atlas itself.
// - A plain atlas: its picture is a texture at TextureAtlasMap.get_texture_path(),
//   and the meshes that sample its textures through plain materials are
//   mapped onto it (TextureAtlasPlainExport). The textures' own files stay in
//   the export for any other use.
class TextureAtlasExportPlugin : public EditorExportPlugin {
	GDSOFTCLASS(TextureAtlasExportPlugin, EditorExportPlugin);

	static PackedByteArray _palette_bytes(const String &p_path, bool p_semi_transparent_from_alpha);
	static Ref<TextureAtlasTable> _load_project_table();

	TextureAtlasPlainExport plain;
	uint64_t plain_hash = 0;
	bool plain_on = false;
	int plain_lines_told = 0;

	void _end_plain();

protected:
	virtual void _export_begin(const HashSet<String> &p_features, bool p_debug, const String &p_path, int p_flags) override;
	virtual bool _begin_customize_resources(const Ref<EditorExportPlatform> &p_platform, const Vector<String> &p_features) override;
	virtual Ref<Resource> _customize_resource(const Ref<Resource> &p_resource, const String &p_path) override;
	virtual bool _begin_customize_scenes(const Ref<EditorExportPlatform> &p_platform, const Vector<String> &p_features) override;
	virtual Node *_customize_scene(Node *p_root, const String &p_path) override;
	virtual uint64_t _get_customization_configuration_hash() const override;
	virtual void _end_customize_scenes() override;
	virtual void _end_customize_resources() override;

public:
	// The map of one paged atlas, or null with r_error set. Used by the export, and by tools that want the same result.
	static Ref<TextureAtlasMap> build_paged_map(const Ref<TextureAtlasTable> &p_table, const StringName &p_atlas, String &r_error);

	virtual String get_name() const override { return "TextureAtlas"; }
};
