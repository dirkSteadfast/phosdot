/**************************************************************************/
/*  texture_atlas_plain_export.cpp                                        */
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

#include "texture_atlas_plain_export.h"

#include "texture_atlas_builder.h"

#include "core/config/project_settings.h"
#include "core/io/resource_loader.h"
#include "core/object/class_db.h"
#include "editor/file_system/editor_file_system.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/visual_instance_3d.h"
#include "scene/resources/multimesh.h"
#include "scene/resources/packed_scene.h"

static constexpr float UV_SLACK = 0.0001;

String TextureAtlasPlainExport::atlasable_texture(const Ref<Material> &p_material) {
	const Ref<BaseMaterial3D> material = p_material;
	if (material.is_null() || material->get_next_pass().is_valid()) {
		return String();
	}
	const Ref<Texture2D> albedo = material->get_texture(BaseMaterial3D::TEXTURE_ALBEDO);
	if (albedo.is_null() || albedo->get_path().is_empty() || albedo->get_path().contains("::")) { // A texture of its own file.
		return String();
	}
	for (int i = 0; i < BaseMaterial3D::TEXTURE_MAX; i++) {
		if (i != BaseMaterial3D::TEXTURE_ALBEDO && material->get_texture(BaseMaterial3D::TextureParam(i)).is_valid()) {
			return String();
		}
	}
	if (material->get_flag(BaseMaterial3D::FLAG_UV1_USE_TRIPLANAR) || !material->get_uv1_scale().is_equal_approx(Vector3(1, 1, 1)) || !material->get_uv1_offset().is_zero_approx()) {
		return String();
	}
	return albedo->get_path();
}

bool TextureAtlasPlainExport::_uvs_in_range(const PackedVector2Array &p_uvs) {
	for (const Vector2 &uv : p_uvs) {
		if (uv.x < -UV_SLACK || uv.y < -UV_SLACK || uv.x > 1 + UV_SLACK || uv.y > 1 + UV_SLACK) {
			return false;
		}
	}
	return true;
}

String TextureAtlasPlainExport::_material_key(const Ref<BaseMaterial3D> &p_material) {
	// Every stored setting but the resource's own name and path: materials that agree on all of them draw the same.
	String key = p_material->get_class();
	List<PropertyInfo> properties;
	p_material->get_property_list(&properties);
	for (const PropertyInfo &p : properties) {
		if (!(p.usage & PROPERTY_USAGE_STORAGE) || p.name == "resource_name" || p.name == "resource_path" || p.name == "resource_scene_unique_id") {
			continue;
		}
		const Variant value = p_material->get(p.name);
		String text;
		if (value.get_type() == Variant::OBJECT) {
			const Ref<Resource> res = value;
			text = res.is_null() ? String("null") : (res->get_path().is_empty() ? itos(res->get_instance_id()) : res->get_path());
		} else {
			text = value.get_construct_string();
		}
		key += "|" + p.name + "=" + text;
	}
	return key;
}

void TextureAtlasPlainExport::clear() {
	table.unref();
	candidates.clear();
	candidate_atlas.clear();
	repeats_on.clear();
	places.clear();
	atlases.clear();
	merged.clear();
	kept_meshes.clear();
	begun = false;
	scanned.clear();
	lines.clear();
	mapped_surfaces = 0;
}

void TextureAtlasPlainExport::begin(const Ref<TextureAtlasTable> &p_table) {
	clear();
	table = p_table;
	ERR_FAIL_COND(table.is_null());
	begun = true;
	const TypedArray<TextureAtlasEntry> all = table->get_entries();
	const TypedArray<TextureAtlasDefinition> definitions = table->get_atlases();
	for (int i = 0; i < definitions.size(); i++) {
		const Ref<TextureAtlasDefinition> definition = definitions[i];
		if (definition.is_null() || definition->get_layout() != TextureAtlasDefinition::LAYOUT_PLAIN) {
			continue;
		}
		const TypedArray<TextureAtlasEntry> entries = table->get_atlas_entries(definition->get_atlas_name());
		for (int j = 0; j < entries.size(); j++) {
			const Ref<TextureAtlasEntry> entry = entries[j];
			const String path = table->resolve_entry(all.find(entry), false);
			if (path.is_empty()) {
				lines.push_back(vformat("Atlas \"%s\": \"%s\" can't be found and is left out.", definition->get_atlas_name(), entry->get_texture_path()));
				continue;
			}
			if (entry->get_repeat() == TextureAtlasEntry::REPEAT_ENABLED) {
				lines.push_back(vformat("Atlas \"%s\": \"%s\" is set to repeat and is left out.", definition->get_atlas_name(), path));
				continue;
			}
			candidates[path] = entry->get_repeat();
			candidate_atlas[path] = definition->get_atlas_name();
		}
	}
}

void TextureAtlasPlainExport::_scan_mesh(const Ref<ArrayMesh> &p_mesh, const String &p_where) {
	for (int s = 0; s < p_mesh->get_surface_count(); s++) {
		const String texture = atlasable_texture(p_mesh->surface_get_material(s));
		if (texture.is_empty() || !candidates.has(texture) || candidates[texture] != TextureAtlasEntry::REPEAT_AUTO || repeats_on.has(texture)) {
			continue;
		}
		const Array arrays = p_mesh->surface_get_arrays(s);
		if (!_uvs_in_range(arrays[Mesh::ARRAY_TEX_UV])) {
			repeats_on[texture] = p_where;
		}
	}
}

void TextureAtlasPlainExport::_scan_value(const Variant &p_value, const String &p_where) {
	switch (p_value.get_type()) {
		case Variant::OBJECT: {
			const Ref<Resource> res = p_value;
			if (res.is_null() || scanned.has(res->get_instance_id())) {
				return;
			}
			scanned.insert(res->get_instance_id());
			const Ref<ArrayMesh> mesh = res;
			if (mesh.is_valid()) {
				_scan_mesh(mesh, mesh->get_name().is_empty() ? p_where : vformat("%s (%s)", p_where, mesh->get_name()));
				return;
			}
			const Ref<PackedScene> scene = res;
			if (scene.is_valid()) {
				const Ref<SceneState> state = scene->get_state();
				for (int n = 0; n < state->get_node_count(); n++) {
					for (int p = 0; p < state->get_node_property_count(n); p++) {
						_scan_value(state->get_node_property_value(n, p), vformat("%s, node \"%s\"", p_where, state->get_node_name(n)));
					}
				}
				return;
			}
			List<PropertyInfo> properties;
			res->get_property_list(&properties);
			for (const PropertyInfo &p : properties) {
				if ((p.usage & PROPERTY_USAGE_STORAGE) && (p.type == Variant::OBJECT || p.type == Variant::ARRAY || p.type == Variant::DICTIONARY)) {
					_scan_value(res->get(p.name), p_where);
				}
			}
		} break;
		case Variant::ARRAY: {
			const Array array = p_value;
			for (int i = 0; i < array.size(); i++) {
				_scan_value(array[i], p_where);
			}
		} break;
		case Variant::DICTIONARY: {
			const Dictionary dictionary = p_value;
			const Array keys = dictionary.keys();
			for (int i = 0; i < keys.size(); i++) {
				_scan_value(keys[i], p_where);
				_scan_value(dictionary[keys[i]], p_where);
			}
		} break;
		default:
			break;
	}
}

void TextureAtlasPlainExport::scan(const Ref<Resource> &p_resource, const String &p_where) {
	if (!candidates.is_empty()) {
		_scan_value(p_resource, p_where);
	}
}

String TextureAtlasPlainExport::get_texture_path(const StringName &p_atlas_name) {
	return TextureAtlasMap::get_texture_path(p_atlas_name);
}

Error TextureAtlasPlainExport::prepare(int p_max_width, String &r_error) {
	ERR_FAIL_COND_V(table.is_null(), ERR_UNCONFIGURED);
	const TypedArray<TextureAtlasDefinition> definitions = table->get_atlases();
	for (int i = 0; i < definitions.size(); i++) {
		const Ref<TextureAtlasDefinition> definition = definitions[i];
		if (definition.is_null() || definition->get_layout() != TextureAtlasDefinition::LAYOUT_PLAIN) {
			continue;
		}
		const StringName name = definition->get_atlas_name();
		Ref<TextureAtlasBuilder> builder;
		builder.instantiate();
		PackedStringArray paths;
		// The table's order, as begin() found them.
		const TypedArray<TextureAtlasEntry> all = table->get_entries();
		const TypedArray<TextureAtlasEntry> entries = table->get_atlas_entries(name);
		for (int j = 0; j < entries.size(); j++) {
			const String path = table->resolve_entry(all.find(entries[j]), false);
			if (path.is_empty() || !candidates.has(path) || candidate_atlas[path] != name) {
				continue;
			}
			if (repeats_on.has(path)) {
				lines.push_back(vformat("Atlas \"%s\": \"%s\" repeats across a face on %s (UVs outside 0-1) and is left out.", name, path, repeats_on[path]));
				continue;
			}
			Ref<Image> image;
			image.instantiate();
			// The source file itself, by its full path (a res:// image path would be read as the imported resource).
			if (image->load(ProjectSettings::get_singleton()->globalize_path(path)) != OK || image->is_empty()) {
				r_error = vformat("Atlas \"%s\": couldn't read \"%s\".", name, path);
				return ERR_FILE_CANT_READ;
			}
			if (!builder->add_plain_texture(path, image)) {
				r_error = vformat("Atlas \"%s\": \"%s\" can't go in (see the error above).", name, path);
				return ERR_INVALID_DATA;
			}
			paths.push_back(path);
		}
		if (paths.is_empty()) {
			lines.push_back(vformat("Atlas \"%s\": no texture to pack.", name));
			continue;
		}
		const Error err = builder->build_plain(definition->get_padding(), p_max_width);
		if (err != OK) {
			r_error = vformat("Atlas \"%s\": %s", name, builder->get_plain_error_text());
			return err;
		}
		Atlas atlas;
		atlas.name = name;
		atlas.texture = ImageTexture::create_from_image(builder->get_plain_image());
		atlas.map = builder->make_plain_map(name);
		atlas.map->set_data(PackedByteArray()); // The picture is the texture's.
		for (const String &path : paths) {
			Place place;
			place.atlas = atlases.size();
			place.uv_rect = Dictionary(builder->get_plain_place(path))["uv_rect"];
			place.clamp = candidates[path] == TextureAtlasEntry::REPEAT_CLAMP;
			places[path] = place;
		}
		lines.push_back(vformat("Atlas \"%s\": %d textures packed into %dx%d.", name, paths.size(), atlas.texture->get_width(), atlas.texture->get_height()));
		atlases.push_back(atlas);
	}
	return OK;
}

Rect2 TextureAtlasPlainExport::get_uv_rect(const String &p_texture_path) const {
	const Place *place = places.getptr(p_texture_path);
	return place ? place->uv_rect : Rect2();
}

Ref<ArrayMesh> TextureAtlasPlainExport::atlased_mesh(const Ref<ArrayMesh> &p_mesh) {
	if (p_mesh.is_null() || is_kept(p_mesh) || places.is_empty()) {
		return Ref<ArrayMesh>();
	}
	const int count = p_mesh->get_surface_count();
	Vector<String> textures;
	textures.resize(count);
	bool any = false;
	for (int s = 0; s < count; s++) {
		const String texture = atlasable_texture(p_mesh->surface_get_material(s));
		const Place *place = places.getptr(texture);
		if (!place) {
			continue;
		}
		const Array arrays = p_mesh->surface_get_arrays(s);
		const PackedVector2Array uvs = arrays[Mesh::ARRAY_TEX_UV];
		if (uvs.is_empty()) {
			continue;
		}
		if (!place->clamp && !_uvs_in_range(uvs)) {
			lines.push_back(vformat("\"%s\" repeats on a surface of mesh \"%s\" that wasn't scanned; that surface keeps its own texture.", texture, p_mesh->get_name()));
			continue;
		}
		textures.write[s] = texture;
		any = true;
	}
	if (!any) {
		return Ref<ArrayMesh>();
	}

	const uint64_t keep_flags = (uint64_t(Mesh::ARRAY_FORMAT_CUSTOM_MASK) << Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT) |
			(uint64_t(Mesh::ARRAY_FORMAT_CUSTOM_MASK) << Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT) |
			(uint64_t(Mesh::ARRAY_FORMAT_CUSTOM_MASK) << Mesh::ARRAY_FORMAT_CUSTOM2_SHIFT) |
			(uint64_t(Mesh::ARRAY_FORMAT_CUSTOM_MASK) << Mesh::ARRAY_FORMAT_CUSTOM3_SHIFT) |
			Mesh::ARRAY_FLAG_USE_2D_VERTICES | Mesh::ARRAY_FLAG_USE_DYNAMIC_UPDATE | Mesh::ARRAY_FLAG_USE_8_BONE_WEIGHTS | Mesh::ARRAY_FLAG_COMPRESS_ATTRIBUTES;

	Ref<ArrayMesh> out;
	out.instantiate();
	out->set_name(p_mesh->get_name());
	for (int b = 0; b < p_mesh->get_blend_shape_count(); b++) {
		out->add_blend_shape(p_mesh->get_blend_shape_name(b));
	}
	out->set_blend_shape_mode(p_mesh->get_blend_shape_mode());
	for (int s = 0; s < count; s++) {
		Array arrays = p_mesh->surface_get_arrays(s);
		Ref<Material> material = p_mesh->surface_get_material(s);
		if (!textures[s].is_empty()) {
			const Place &place = places[textures[s]];
			PackedVector2Array uvs = arrays[Mesh::ARRAY_TEX_UV];
			Vector2 *w = uvs.ptrw();
			for (int i = 0; i < uvs.size(); i++) {
				w[i] = place.uv_rect.position + w[i].clamp(Vector2(), Vector2(1, 1)) * place.uv_rect.size;
			}
			arrays[Mesh::ARRAY_TEX_UV] = uvs;

			Ref<BaseMaterial3D> atlased = Ref<BaseMaterial3D>(material)->duplicate();
			atlased->set_name(String());
			atlased->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, atlases[place.atlas].texture);
			atlased->set_flag(BaseMaterial3D::FLAG_USE_TEXTURE_REPEAT, false);
			const String key = _material_key(atlased);
			if (!merged.has(key)) {
				atlased->set_name("atlas " + String(atlases[place.atlas].name));
				merged[key] = atlased;
			}
			material = merged[key];
			mapped_surfaces++;
		}
		out->add_surface_from_arrays(p_mesh->surface_get_primitive_type(s), arrays, p_mesh->surface_get_blend_shape_arrays(s), p_mesh->surface_get_lods(s), BitField<Mesh::ArrayFormat>(p_mesh->surface_get_format(s) & keep_flags));
		out->surface_set_name(s, p_mesh->surface_get_name(s));
		out->surface_set_material(s, material);
	}
	out->set_custom_aabb(p_mesh->get_custom_aabb());
	out->set_shadow_mesh(p_mesh->get_shadow_mesh());
	out->set_lightmap_size_hint(p_mesh->get_lightmap_size_hint());
	return out;
}

bool TextureAtlasPlainExport::_keep_meshes_in(Object *p_object) {
	bool changed = false;
	List<PropertyInfo> properties;
	p_object->get_property_list(&properties);
	for (const PropertyInfo &p : properties) {
		if (p.type != Variant::OBJECT || !(p.usage & PROPERTY_USAGE_STORAGE)) {
			continue;
		}
		const Variant value = p_object->get(p.name);
		const Ref<ArrayMesh> mesh = value;
		const Ref<MultiMesh> multimesh = value;
		if (mesh.is_valid() && !is_kept(mesh)) {
			Ref<ArrayMesh> copy = mesh->duplicate();
			kept_meshes.insert(copy->get_instance_id());
			p_object->set(p.name, copy);
			changed = true;
		} else if (multimesh.is_valid() && Ref<ArrayMesh>(multimesh->get_mesh()).is_valid() && !is_kept(multimesh->get_mesh())) {
			Ref<MultiMesh> copy = multimesh->duplicate();
			_keep_meshes_in(copy.ptr());
			p_object->set(p.name, copy);
			changed = true;
		}
	}
	return changed;
}

bool TextureAtlasPlainExport::keep_overridden_meshes(Node *p_node) {
	bool changed = false;
	GeometryInstance3D *geometry = Object::cast_to<GeometryInstance3D>(p_node);
	if (geometry && !places.is_empty()) {
		bool overridden = geometry->get_material_override().is_valid();
		MeshInstance3D *mesh_instance = Object::cast_to<MeshInstance3D>(p_node);
		if (mesh_instance) {
			for (int i = 0; i < mesh_instance->get_surface_override_material_count(); i++) {
				overridden = overridden || mesh_instance->get_surface_override_material(i).is_valid();
			}
		}
		if (overridden && _keep_meshes_in(p_node)) {
			lines.push_back(vformat("\"%s\" overrides its mesh's materials, so its mesh is left out of the atlas.", p_node->get_name()));
			changed = true;
		}
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		changed = keep_overridden_meshes(p_node->get_child(i)) || changed;
	}
	return changed;
}

void TextureAtlasPlainExport::_scan_folder(EditorFileSystemDirectory *p_folder) {
	if (!p_folder) {
		return;
	}
	for (int i = 0; i < p_folder->get_file_count(); i++) {
		const StringName type = p_folder->get_file_type(i);
		if (type == SNAME("PackedScene") || ClassDB::is_parent_class(type, SNAME("Mesh")) || ClassDB::is_parent_class(type, SNAME("MultiMesh"))) {
			const String path = p_folder->get_file_path(i);
			scan(ResourceLoader::load(path), path);
		}
	}
	for (int i = 0; i < p_folder->get_subdir_count(); i++) {
		_scan_folder(p_folder->get_subdir(i));
	}
}

void TextureAtlasPlainExport::scan_project() {
	if (!candidates.is_empty() && EditorFileSystem::get_singleton()) {
		_scan_folder(EditorFileSystem::get_singleton()->get_filesystem());
	}
}

int TextureAtlasPlainExport::_atlas_meshes_in(Object *p_object) {
	int count = 0;
	List<PropertyInfo> properties;
	p_object->get_property_list(&properties);
	for (const PropertyInfo &p : properties) {
		if (p.type != Variant::OBJECT || !(p.usage & PROPERTY_USAGE_STORAGE)) {
			continue;
		}
		const Variant value = p_object->get(p.name);
		const Ref<ArrayMesh> mesh = value;
		const Ref<MultiMesh> multimesh = value;
		if (mesh.is_valid()) {
			const Ref<ArrayMesh> atlased = atlased_mesh(mesh);
			if (atlased.is_valid()) {
				p_object->set(p.name, atlased);
				count++;
			}
		} else if (multimesh.is_valid() && Ref<ArrayMesh>(multimesh->get_mesh()).is_valid()) {
			const Ref<ArrayMesh> atlased = atlased_mesh(multimesh->get_mesh());
			if (atlased.is_valid()) {
				Ref<MultiMesh> copy = multimesh->duplicate();
				copy->set_mesh(atlased);
				p_object->set(p.name, copy);
				count++;
			}
		}
	}
	return count;
}

int TextureAtlasPlainExport::atlas_scene(Node *p_node) {
	if (!begun) {
		return 0; // Never begun (a tool with atlases off): nothing is touched.
	}
	if (!p_node || places.is_empty()) {
		return 0;
	}
	keep_overridden_meshes(p_node);
	return _atlas_tree(p_node);
}

int TextureAtlasPlainExport::_atlas_tree(Node *p_node) {
	int count = _atlas_meshes_in(p_node);
	for (int i = 0; i < p_node->get_child_count(); i++) {
		count += _atlas_tree(p_node->get_child(i));
	}
	return count;
}
