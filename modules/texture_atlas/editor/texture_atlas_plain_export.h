/**************************************************************************/
/*  texture_atlas_plain_export.h                                          */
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

#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/material.h"
#include "scene/resources/mesh.h"

class EditorFileSystemDirectory;
class Node;

// The plain layout at export. prepare() packs each plain atlas of a table into
// a texture, leaving out the textures that repeat across a face; then
// atlased_mesh() gives a copy of a mesh whose surfaces sample an atlased
// texture through a plain material, their UVs mapped into the texture's
// rectangle and their materials swapped for the atlas's (materials alike but
// for the texture become one). Everything else is left as it was, so a texture
// used any other way still samples its own file, which stays in the export.
//
// A surface is atlased only when its own material is a BaseMaterial3D whose
// only texture is the albedo, with UV1's scale and offset as they are by
// default, no triplanar mapping and no next pass, and its UVs stay within 0-1
// (or the texture's entry clamps them). A mesh drawn with a material override
// isn't atlased: keep_overridden_meshes() gives such nodes their own copy.
class TextureAtlasPlainExport {
public:
	struct Atlas {
		StringName name;
		Ref<ImageTexture> texture;
		Ref<TextureAtlasMap> map; // Its places; the picture is the texture.
	};

private:
	struct Place {
		int atlas = -1;
		Rect2 uv_rect;
		bool clamp = false;
	};

	Ref<TextureAtlasTable> table;
	HashMap<String, TextureAtlasEntry::Repeat> candidates; // Each plain atlas's textures, by path, before repeats are known.
	HashMap<String, StringName> candidate_atlas;
	HashMap<String, String> repeats_on; // A texture left out for repeating, and the first mesh it repeats on.
	HashMap<String, Place> places;
	bool begun = false; // begin() called since the last clear().
	Vector<Atlas> atlases;
	HashMap<String, Ref<BaseMaterial3D>> merged;
	HashSet<ObjectID> kept_meshes;
	HashSet<ObjectID> scanned;
	PackedStringArray lines;
	int mapped_surfaces = 0;

	static bool _uvs_in_range(const PackedVector2Array &p_uvs);
	static String _material_key(const Ref<BaseMaterial3D> &p_material);
	void _scan_value(const Variant &p_value, const String &p_where);
	void _scan_mesh(const Ref<ArrayMesh> &p_mesh, const String &p_where);
	bool _keep_meshes_in(Object *p_object);
	void _scan_folder(EditorFileSystemDirectory *p_folder);
	int _atlas_meshes_in(Object *p_object);
	int _atlas_tree(Node *p_node);

public:
	// The texture a surface's material samples, when it's plain enough to atlas; else empty.
	static String atlasable_texture(const Ref<Material> &p_material);

	// Reads a table's plain atlases. Then scan() the project's meshes and scenes,
	// then prepare() packs them.
	void begin(const Ref<TextureAtlasTable> &p_table);
	bool has_candidates() const { return !candidates.is_empty(); }
	void scan(const Ref<Resource> &p_resource, const String &p_where);
	// scan() each scene and mesh file of the project (the editor's file system).
	void scan_project();
	Error prepare(int p_max_width, String &r_error);

	const Vector<Atlas> &get_atlases() const { return atlases; }
	static String get_texture_path(const StringName &p_atlas_name);
	bool is_atlased(const String &p_texture_path) const { return places.has(p_texture_path); }
	Rect2 get_uv_rect(const String &p_texture_path) const;

	// A copy of p_mesh with its atlased surfaces mapped, or null when none is.
	Ref<ArrayMesh> atlased_mesh(const Ref<ArrayMesh> &p_mesh);
	// Gives each node under p_node that overrides its mesh's materials its own copy of the mesh, left out of the atlas. True if any did.
	bool keep_overridden_meshes(Node *p_node);
	bool is_kept(const Ref<Resource> &p_mesh) const { return p_mesh.is_valid() && kept_meshes.has(p_mesh->get_instance_id()); }
	// For a tool that saves scenes itself rather than through an export: keep_overridden_meshes(), then each
	// mesh under p_node (its nodes' meshes and multimeshes) swapped for atlased_mesh()'s copy. Returns how many were.
	int atlas_scene(Node *p_node);

	// What was done and left out, a line each, for the export's log.
	const PackedStringArray &get_lines() const { return lines; }
	int get_mapped_surface_count() const { return mapped_surfaces; }
	int get_material_count() const { return merged.size(); }
	void clear();
};
