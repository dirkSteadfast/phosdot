/**************************************************************************/
/*  test_texture_atlas_plain_export.h                                     */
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

#ifdef TOOLS_ENABLED

#include "../editor/texture_atlas_plain_export.h"
#include "../texture_atlas_map.h"
#include "../texture_atlas_table.h"

#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/multimesh_instance_3d.h"
#include "scene/resources/multimesh.h"
#include "tests/test_macros.h"
#include "tests/test_utils.h"

namespace TestTextureAtlasPlainExport {

// A picture of distinct texels, saved as a file, and a texture of it known by that file's path.
static Ref<ImageTexture> texture_file(const String &p_name, int p_width, int p_height, int p_seed) {
	Ref<Image> image = Image::create_empty(p_width, p_height, false, Image::FORMAT_RGBA8);
	for (int y = 0; y < p_height; y++) {
		for (int x = 0; x < p_width; x++) {
			image->set_pixel(x, y, Color::from_rgba8(x * 30 + p_seed, y * 40 + p_seed, p_seed * 50, 255));
		}
	}
	const String path = TestUtils::get_temp_path(p_name);
	REQUIRE(image->save_png(path) == OK);
	Ref<ImageTexture> texture = ImageTexture::create_from_image(image);
	texture->set_path(path, true);
	return texture;
}

static Ref<StandardMaterial3D> material_of(const Ref<Texture2D> &p_texture, const Color &p_color = Color(1, 1, 1)) {
	Ref<StandardMaterial3D> material;
	material.instantiate();
	material->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, p_texture);
	material->set_albedo(p_color);
	return material;
}

static Ref<ArrayMesh> triangle(const Ref<Material> &p_material, const PackedVector2Array &p_uvs) {
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = PackedVector3Array({ Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(0, 1, 0) });
	arrays[Mesh::ARRAY_TEX_UV] = p_uvs;
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	mesh->surface_set_material(0, p_material);
	return mesh;
}

static PackedVector2Array uvs_of(const Ref<ArrayMesh> &p_mesh, int p_surface = 0) {
	return Array(p_mesh->surface_get_arrays(p_surface))[Mesh::ARRAY_TEX_UV];
}

TEST_CASE("[TextureAtlasPlainExport] Only plain materials sampling one texture through UV1 can be atlased") {
	const Ref<ImageTexture> a = texture_file("plain_rule_a.png", 2, 2, 1);
	CHECK(TextureAtlasPlainExport::atlasable_texture(material_of(a)) == a->get_path());

	Ref<StandardMaterial3D> normal = material_of(a);
	normal->set_texture(BaseMaterial3D::TEXTURE_NORMAL, a);
	CHECK(TextureAtlasPlainExport::atlasable_texture(normal).is_empty());

	Ref<StandardMaterial3D> scaled = material_of(a);
	scaled->set_uv1_scale(Vector3(2, 2, 1));
	CHECK(TextureAtlasPlainExport::atlasable_texture(scaled).is_empty());

	Ref<StandardMaterial3D> triplanar = material_of(a);
	triplanar->set_flag(BaseMaterial3D::FLAG_UV1_USE_TRIPLANAR, true);
	CHECK(TextureAtlasPlainExport::atlasable_texture(triplanar).is_empty());

	Ref<StandardMaterial3D> passes = material_of(a);
	passes->set_next_pass(material_of(a));
	CHECK(TextureAtlasPlainExport::atlasable_texture(passes).is_empty());

	CHECK(TextureAtlasPlainExport::atlasable_texture(material_of(Ref<Texture2D>())).is_empty());
	Ref<ShaderMaterial> shader;
	shader.instantiate();
	CHECK(TextureAtlasPlainExport::atlasable_texture(shader).is_empty());
}

TEST_CASE("[TextureAtlasPlainExport] Meshes mapped onto the atlas sample the same texels; repeats and overrides left alone") {
	const Ref<ImageTexture> a = texture_file("plain_flow_a.png", 4, 4, 1);
	const Ref<ImageTexture> b = texture_file("plain_flow_b.png", 2, 2, 2);
	const Ref<ImageTexture> tiled = texture_file("plain_flow_tiled.png", 2, 2, 3);
	const Ref<ImageTexture> forced = texture_file("plain_flow_forced.png", 2, 2, 4);
	const Ref<ImageTexture> clamped = texture_file("plain_flow_clamped.png", 2, 2, 5);

	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_atlas("props", TextureAtlasDefinition::LAYOUT_PLAIN)->set_padding(1);
	table->add_atlas("tiles", TextureAtlasDefinition::LAYOUT_PAGED); // Not this class's.
	table->add_texture(a->get_path(), "props");
	table->add_texture(b->get_path(), "props");
	table->add_texture(tiled->get_path(), "props");
	table->add_texture(forced->get_path(), "props")->set_repeat(TextureAtlasEntry::REPEAT_ENABLED);
	table->add_texture(clamped->get_path(), "props")->set_repeat(TextureAtlasEntry::REPEAT_CLAMP);
	table->add_texture("res://nowhere/missing.png", "props");

	const PackedVector2Array inside({ Vector2(0, 0), Vector2(1, 0), Vector2(0.5, 1) });
	const PackedVector2Array outside({ Vector2(0, 0), Vector2(3, 0), Vector2(0, 3) });
	const Ref<ArrayMesh> mesh_a = triangle(material_of(a), inside);
	const Ref<ArrayMesh> mesh_b = triangle(material_of(b), inside);
	const Ref<ArrayMesh> mesh_red = triangle(material_of(b, Color(1, 0, 0)), inside);
	const Ref<ArrayMesh> floor = triangle(material_of(tiled), outside);
	const Ref<ArrayMesh> tiled_inside = triangle(material_of(tiled), inside);
	const Ref<ArrayMesh> mesh_clamped = triangle(material_of(clamped), outside);
	Ref<StandardMaterial3D> normal = material_of(a);
	normal->set_texture(BaseMaterial3D::TEXTURE_NORMAL, b);
	const Ref<ArrayMesh> mesh_normal = triangle(normal, inside);

	TextureAtlasPlainExport plain;
	plain.begin(table);
	REQUIRE(plain.has_candidates());
	for (const Ref<ArrayMesh> &mesh : { mesh_a, mesh_b, floor, mesh_clamped }) {
		plain.scan(mesh, "test");
	}
	String error;
	REQUIRE_MESSAGE(plain.prepare(64, error) == OK, error);
	REQUIRE(plain.get_atlases().size() == 1);

	CHECK(plain.is_atlased(a->get_path()));
	CHECK(plain.is_atlased(b->get_path()));
	CHECK(plain.is_atlased(clamped->get_path()));
	CHECK_FALSE(plain.is_atlased(tiled->get_path())); // Repeats on the floor.
	CHECK_FALSE(plain.is_atlased(forced->get_path())); // Set to repeat.
	const String lines = String("\n").join(plain.get_lines());
	CHECK(lines.contains("plain_flow_tiled.png\" repeats across a face"));
	CHECK(lines.contains("plain_flow_forced.png\" is set to repeat"));
	CHECK(lines.contains("missing.png\" can't be found"));

	const TextureAtlasPlainExport::Atlas &atlas = plain.get_atlases()[0];
	CHECK(atlas.name == StringName("props"));
	CHECK(atlas.map->get_layout() == TextureAtlasDefinition::LAYOUT_PLAIN);
	CHECK(atlas.map->get_data().is_empty());
	CHECK(atlas.map->has_texture(a->get_path()));
	CHECK_FALSE(atlas.map->has_texture(tiled->get_path()));
	CHECK(TextureAtlasMap::get_texture_path("props") == "res://.texture_atlas/props_texture.res");

	// Each texel a corner's UV lands on is the texel it sampled before.
	const Ref<Image> picture = atlas.texture->get_image();
	const Ref<ArrayMesh> out_a = plain.atlased_mesh(mesh_a);
	REQUIRE(out_a.is_valid());
	const PackedVector2Array mapped = uvs_of(out_a);
	const Rect2 rect = plain.get_uv_rect(a->get_path());
	for (int i = 0; i < 3; i++) {
		CHECK(mapped[i].is_equal_approx(rect.position + inside[i] * rect.size));
	}
	const Ref<Image> source_a = a->get_image();
	for (const Vector2 &uv : { Vector2(0, 0), Vector2(0.99, 0), Vector2(0.5, 0.99), Vector2(0.3, 0.6) }) {
		const Vector2 in_atlas = rect.position + uv * rect.size;
		const Vector2i at = Vector2i((in_atlas * Vector2(picture->get_size())).floor());
		const Vector2i from = Vector2i((uv * Vector2(source_a->get_size())).floor());
		CHECK_MESSAGE(picture->get_pixelv(at) == source_a->get_pixelv(from), "uv ", uv);
	}

	// Materials alike but for the texture become one; another colour stays its own.
	const Ref<ArrayMesh> out_b = plain.atlased_mesh(mesh_b);
	const Ref<ArrayMesh> out_red = plain.atlased_mesh(mesh_red);
	REQUIRE(out_b.is_valid());
	REQUIRE(out_red.is_valid());
	CHECK(out_a->surface_get_material(0) == out_b->surface_get_material(0));
	CHECK(out_a->surface_get_material(0) != out_red->surface_get_material(0));
	const Ref<BaseMaterial3D> shared = out_a->surface_get_material(0);
	CHECK(shared->get_texture(BaseMaterial3D::TEXTURE_ALBEDO) == atlas.texture);
	CHECK_FALSE(shared->get_flag(BaseMaterial3D::FLAG_USE_TEXTURE_REPEAT));
	CHECK(plain.get_material_count() == 2);
	// The source mesh is as it was.
	CHECK(uvs_of(mesh_a)[1] == Vector2(1, 0));
	CHECK(Ref<BaseMaterial3D>(mesh_a->surface_get_material(0))->get_texture(BaseMaterial3D::TEXTURE_ALBEDO) == a);

	// Clamped UVs are clamped into the texture's rect.
	const Ref<ArrayMesh> out_clamped = plain.atlased_mesh(mesh_clamped);
	REQUIRE(out_clamped.is_valid());
	const Rect2 clamped_rect = plain.get_uv_rect(clamped->get_path());
	CHECK(uvs_of(out_clamped)[1].is_equal_approx(clamped_rect.position + Vector2(1, 0) * clamped_rect.size));

	// Not atlased: a texture left out, a material with other textures.
	CHECK(plain.atlased_mesh(floor).is_null());
	CHECK(plain.atlased_mesh(tiled_inside).is_null());
	CHECK(plain.atlased_mesh(mesh_normal).is_null());

	// A node overriding its mesh's material gets its own copy, which is left alone.
	MeshInstance3D *overridden = memnew(MeshInstance3D);
	overridden->set_mesh(mesh_a);
	overridden->set_surface_override_material(0, material_of(b));
	MeshInstance3D *plain_node = memnew(MeshInstance3D);
	plain_node->set_mesh(mesh_b);
	overridden->add_child(plain_node);
	CHECK(plain.keep_overridden_meshes(overridden));
	CHECK(overridden->get_mesh() != mesh_a);
	CHECK(plain.is_kept(overridden->get_mesh()));
	CHECK(plain.atlased_mesh(overridden->get_mesh()).is_null());
	CHECK(plain_node->get_mesh() == mesh_b);
	CHECK_FALSE(plain.keep_overridden_meshes(plain_node));
	memdelete(overridden);

	CHECK(plain.get_mapped_surface_count() == 4);
}

TEST_CASE("[TextureAtlasPlainExport] A table with no plain atlas has nothing to do") {
	const Ref<ImageTexture> a = texture_file("plain_none_a.png", 2, 2, 1);
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_atlas("tiles", TextureAtlasDefinition::LAYOUT_PAGED);
	table->add_texture(a->get_path(), "tiles");
	TextureAtlasPlainExport plain;
	plain.begin(table);
	CHECK_FALSE(plain.has_candidates());
	String error;
	CHECK(plain.prepare(64, error) == OK);
	CHECK(plain.get_atlases().is_empty());
	CHECK(plain.atlased_mesh(triangle(material_of(a), PackedVector2Array({ Vector2(), Vector2(1, 0), Vector2(0, 1) }))).is_null());
}

TEST_CASE("[TextureAtlasPlainExport] A scene's meshes swapped for their atlased copies, for tools that save scenes themselves") {
	const Ref<ImageTexture> a = texture_file("plain_scene_a.png", 4, 4, 1);
	Ref<TextureAtlasTable> table;
	table.instantiate();
	table->add_atlas("props", TextureAtlasDefinition::LAYOUT_PLAIN);
	table->add_texture(a->get_path(), "props");
	const PackedVector2Array inside({ Vector2(0, 0), Vector2(1, 0), Vector2(0, 1) });
	const Ref<ArrayMesh> mesh = triangle(material_of(a), inside);

	TextureAtlasPlainExport plain;
	CHECK(plain.atlas_scene(nullptr) == 0);
	plain.begin(table);
	String error;
	REQUIRE(plain.prepare(64, error) == OK);

	Node3D *root = memnew(Node3D);
	MeshInstance3D *one = memnew(MeshInstance3D);
	one->set_mesh(mesh);
	root->add_child(one);
	MeshInstance3D *overridden = memnew(MeshInstance3D);
	overridden->set_mesh(mesh);
	overridden->set_material_override(material_of(a));
	root->add_child(overridden);
	MultiMeshInstance3D *many = memnew(MultiMeshInstance3D);
	Ref<MultiMesh> multimesh;
	multimesh.instantiate();
	multimesh->set_transform_format(MultiMesh::TRANSFORM_3D);
	multimesh->set_mesh(mesh);
	many->set_multimesh(multimesh);
	one->add_child(many);

	CHECK(plain.atlas_scene(root) == 2);
	const Ref<ArrayMesh> mapped = one->get_mesh();
	CHECK(mapped != mesh);
	CHECK(uvs_of(mapped)[1].is_equal_approx(plain.get_uv_rect(a->get_path()).position + Vector2(1, 0) * plain.get_uv_rect(a->get_path()).size));
	CHECK(many->get_multimesh() != multimesh);
	CHECK(Ref<ArrayMesh>(many->get_multimesh()->get_mesh()) != mesh);
	CHECK(multimesh->get_mesh() == mesh); // The original multimesh as it was.
	CHECK(plain.is_kept(overridden->get_mesh()));
	CHECK(uvs_of(overridden->get_mesh())[1] == Vector2(1, 0));
	memdelete(root);
}

} // namespace TestTextureAtlasPlainExport

#endif // TOOLS_ENABLED
