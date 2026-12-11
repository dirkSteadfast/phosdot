/**************************************************************************/
/*  texture_atlas_export_plugin.cpp                                       */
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

#include "texture_atlas_export_plugin.h"

#include "texture_atlas_builder.h"

#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "editor/file_system/editor_paths.h"

PackedByteArray TextureAtlasExportPlugin::_palette_bytes(const String &p_path, bool p_semi_transparent_from_alpha) {
	PackedByteArray bytes;
	if (p_path.is_empty()) {
		return bytes;
	}
	// A palette file is a picture whose pixels, row by row, are the colours.
	Ref<Image> image;
	image.instantiate();
	// The file itself, by its full path: a res:// path to an imported image is read as the import, with a warning.
	if (image->load(ProjectSettings::get_singleton()->globalize_path(p_path)) != OK || image->is_empty()) {
		return bytes;
	}
	for (int y = 0; y < image->get_height(); y++) {
		for (int x = 0; x < image->get_width(); x++) {
			const int unit = TextureAtlasBuilder::color_to_unit(image->get_pixel(x, y), p_semi_transparent_from_alpha);
			bytes.push_back(unit & 0xFF);
			bytes.push_back((unit >> 8) & 0xFF);
		}
	}
	return bytes;
}

Ref<TextureAtlasMap> TextureAtlasExportPlugin::build_paged_map(const Ref<TextureAtlasTable> &p_table, const StringName &p_atlas, String &r_error) {
	ERR_FAIL_COND_V(p_table.is_null(), Ref<TextureAtlasMap>());
	Ref<TextureAtlasBuilder> builder;
	builder.instantiate();
	const TypedArray<TextureAtlasEntry> all = p_table->get_entries();
	const TypedArray<TextureAtlasEntry> entries = p_table->get_atlas_entries(p_atlas);
	PackedStringArray missing;
	for (int i = 0; i < entries.size(); i++) {
		Ref<TextureAtlasEntry> entry = entries[i];
		const String path = p_table->resolve_entry(all.find(entry), false);
		if (path.is_empty()) {
			missing.push_back(entry->get_texture_path());
			continue;
		}
		Ref<Image> image;
		image.instantiate();
		if (image->load(ProjectSettings::get_singleton()->globalize_path(path)) != OK || image->is_empty()) {
			r_error = vformat("Atlas \"%s\": couldn't read \"%s\".", p_atlas, path);
			return Ref<TextureAtlasMap>();
		}
		// A texture set to repeat gets a texture window, which needs sides that are powers of two.
		const bool repeats = entry->get_repeat() == TextureAtlasEntry::REPEAT_ENABLED;
		if (repeats && !TextureAtlasBuilder::can_have_window(image->get_width(), image->get_height())) {
			WARN_PRINT(vformat("Atlas \"%s\": \"%s\" is set to repeat but is %dx%d; a repeating texture's sides must be powers of two from 8 to 256. It's left out.", p_atlas, path, image->get_width(), image->get_height()));
			continue;
		}
		if (!builder->add_texture(path, image, entry->get_color_depth(), entry->get_place(), entry->get_page(), _palette_bytes(entry->get_palette(), builder->is_semi_transparent_from_alpha()), entry->get_palette_place()) ||
				(repeats && !builder->set_texture_window(path, true))) {
			r_error = vformat("Atlas \"%s\": \"%s\" can't go in (see the error above).", p_atlas, path);
			return Ref<TextureAtlasMap>();
		}
	}
	if (!missing.is_empty()) {
		WARN_PRINT(vformat("Atlas \"%s\": %d texture(s) in the atlas table can't be found and are left out: %s", p_atlas, missing.size(), String(", ").join(missing)));
	}
	const Error err = builder->build_paged();
	if (err != OK) {
		r_error = vformat("Atlas \"%s\": %s", p_atlas, builder->get_error_text());
		return Ref<TextureAtlasMap>();
	}
	Ref<TextureAtlasMap> map;
	map.instantiate();
	map->set_atlas_name(p_atlas);
	map->set_layout(TextureAtlasDefinition::LAYOUT_PAGED);
	map->set_size(Vector2i(TextureAtlasBuilder::PAGED_WIDTH, TextureAtlasBuilder::PAGED_HEIGHT));
	map->set_data(builder->get_paged_bytes());
	Dictionary places;
	const PackedStringArray names = builder->get_names();
	for (const String &name : names) {
		places[name] = builder->get_place(name);
	}
	map->set_places(places);
	map->set_pieces(builder->get_pieces());
	return map;
}

Ref<TextureAtlasTable> TextureAtlasExportPlugin::_load_project_table() {
	if (!bool(GLOBAL_GET("rendering/textures/atlas/build_at_export"))) {
		return Ref<TextureAtlasTable>();
	}
	const String table_path = TextureAtlasTable::get_project_table_path();
	if (!ResourceLoader::exists(table_path)) {
		WARN_PRINT(vformat("Texture atlases are built at export, but there's no atlas table at \"%s\".", table_path));
		return Ref<TextureAtlasTable>();
	}
	Ref<TextureAtlasTable> table = ResourceLoader::load(table_path, "", ResourceFormatLoader::CACHE_MODE_IGNORE);
	ERR_FAIL_COND_V_MSG(table.is_null(), table, vformat("Couldn't load the atlas table \"%s\".", table_path));
	return table;
}

void TextureAtlasExportPlugin::_export_begin(const HashSet<String> &p_features, bool p_debug, const String &p_path, int p_flags) {
	const Ref<TextureAtlasTable> table = _load_project_table();
	if (table.is_null()) {
		return;
	}

	const TypedArray<TextureAtlasDefinition> atlases = table->get_atlases();
	for (int i = 0; i < atlases.size(); i++) {
		Ref<TextureAtlasDefinition> atlas = atlases[i];
		if (atlas.is_null()) {
			continue;
		}
		if (atlas->get_layout() != TextureAtlasDefinition::LAYOUT_PAGED) {
			continue; // Plain atlases are built with the meshes they change (_begin_customize_resources).
		}
		String error;
		Ref<TextureAtlasMap> map = build_paged_map(table, atlas->get_atlas_name(), error);
		if (map.is_null()) {
			ERR_PRINT(error + " It's left out of the export.");
			continue;
		}
		// Saved to the editor's cache and added as bytes: the map is made here, not a file of the project.
		const String temp = EditorPaths::get_singleton()->get_cache_dir().path_join("texture_atlas_" + String(atlas->get_atlas_name()).validate_filename() + ".res");
		Error err = ResourceSaver::save(map, temp);
		if (err != OK) {
			ERR_PRINT(vformat("Atlas \"%s\": couldn't save its map to \"%s\".", atlas->get_atlas_name(), temp));
			continue;
		}
		add_file(TextureAtlasMap::get_map_path(atlas->get_atlas_name()), FileAccess::get_file_as_bytes(temp), false);
		print_line(vformat("Atlas \"%s\": %d textures and %d palettes built into \"%s\".", atlas->get_atlas_name(), map->get_places().size(), map->get_pieces().size() - map->get_places().size(), TextureAtlasMap::get_map_path(atlas->get_atlas_name())));
	}
}

// The plain layout.

bool TextureAtlasExportPlugin::_begin_customize_resources(const Ref<EditorExportPlatform> &p_platform, const Vector<String> &p_features) {
	_end_plain();
	const Ref<TextureAtlasTable> table = _load_project_table();
	if (table.is_null()) {
		return false;
	}
	plain.begin(table);
	if (plain.has_candidates()) {
		// Which textures repeat across a face is known only from the meshes using them.
		plain.scan_project();
		String error;
		const int max_width = GLOBAL_GET("editor/import/atlas_max_width");
		if (plain.prepare(max_width, error) != OK) {
			ERR_PRINT(error + " The plain atlases are left out of the export; their textures stay as they are.");
			plain.clear();
		}
	}
	for (const String &line : plain.get_lines()) {
		print_line(line);
	}
	plain_lines_told = plain.get_lines().size();

	// The cache of changed files must change with the table, the atlased textures and the settings.
	String hash_text = FileAccess::get_md5(TextureAtlasTable::get_project_table_path()) + itos(int(GLOBAL_GET("editor/import/atlas_max_width"))) + "plain1";
	for (const TextureAtlasPlainExport::Atlas &atlas : plain.get_atlases()) {
		const Dictionary places = atlas.map->get_places();
		const Array paths = places.keys();
		for (int i = 0; i < paths.size(); i++) {
			const String path = paths[i];
			hash_text += path + FileAccess::get_md5(path) + (FileAccess::exists(path + ".import") ? FileAccess::get_md5(path + ".import") : String());
		}
	}
	plain_hash = hash_text.hash64();

	for (const TextureAtlasPlainExport::Atlas &atlas : plain.get_atlases()) {
		const String cache = EditorPaths::get_singleton()->get_cache_dir();
		const String file = String(atlas.name).validate_filename();
		const String texture_temp = cache.path_join("texture_atlas_" + file + "_texture.res");
		const String map_temp = cache.path_join("texture_atlas_" + file + ".res");
		if (ResourceSaver::save(atlas.texture, texture_temp) != OK || ResourceSaver::save(atlas.map, map_temp) != OK) {
			ERR_PRINT(vformat("Atlas \"%s\": couldn't save its texture and map to the editor's cache.", atlas.name));
			plain.clear();
			return false;
		}
		add_file(TextureAtlasMap::get_texture_path(atlas.name), FileAccess::get_file_as_bytes(texture_temp), false);
		add_file(TextureAtlasMap::get_map_path(atlas.name), FileAccess::get_file_as_bytes(map_temp), false);
		// Materials refer to the texture by this path in the exported files.
		atlas.texture->set_path(TextureAtlasMap::get_texture_path(atlas.name), true);
	}
	plain_on = !plain.get_atlases().is_empty();
	return plain_on;
}

Ref<Resource> TextureAtlasExportPlugin::_customize_resource(const Ref<Resource> &p_resource, const String &p_path) {
	const Ref<ArrayMesh> mesh = p_resource;
	if (!plain_on || mesh.is_null()) {
		return Ref<Resource>();
	}
	if (p_path.is_empty() && mesh->get_path().is_resource_file()) {
		return Ref<Resource>(); // A mesh file of its own is changed as that file.
	}
	return plain.atlased_mesh(mesh);
}

bool TextureAtlasExportPlugin::_begin_customize_scenes(const Ref<EditorExportPlatform> &p_platform, const Vector<String> &p_features) {
	return plain_on;
}

Node *TextureAtlasExportPlugin::_customize_scene(Node *p_root, const String &p_path) {
	return plain_on && plain.keep_overridden_meshes(p_root) ? p_root : nullptr;
}

uint64_t TextureAtlasExportPlugin::_get_customization_configuration_hash() const {
	return plain_hash;
}

void TextureAtlasExportPlugin::_end_plain() {
	if (plain_on) {
		print_line(vformat("Texture atlases: %d mesh surfaces mapped onto the plain atlases, sharing %d materials.", plain.get_mapped_surface_count(), plain.get_material_count()));
		const PackedStringArray lines = plain.get_lines();
		for (int i = plain_lines_told; i < lines.size(); i++) {
			print_line(lines[i]);
		}
	}
	for (const TextureAtlasPlainExport::Atlas &atlas : plain.get_atlases()) {
		atlas.texture->set_path(String()); // Out of the resource cache again.
	}
	plain.clear();
	plain_on = false;
	plain_hash = 0;
	plain_lines_told = 0;
}

void TextureAtlasExportPlugin::_end_customize_scenes() {
}

void TextureAtlasExportPlugin::_end_customize_resources() {
	_end_plain();
}
