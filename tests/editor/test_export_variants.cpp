/**************************************************************************/
/*  test_export_variants.cpp                                              */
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

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_export_variants)

#ifdef TOOLS_ENABLED

#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "editor/export/editor_export_platform.h"
#include "tests/test_utils.h"

namespace TestExportVariants {

TEST_CASE("[Editor][Export] Variant file names") {
	CHECK(EditorExportPlatform::get_variant_path("res://boss.gd", "low") == "res://boss.low.gd");
	CHECK(EditorExportPlatform::get_variant_path("res://levels/v1.2/tree.tscn", "retro") == "res://levels/v1.2/tree.retro.tscn");
	CHECK_MESSAGE(EditorExportPlatform::get_variant_path("res://LICENSE", "low").is_empty(), "A file without an extension has no variants.");

	const HashSet<String> tags = { "low", "retro" };
	CHECK(EditorExportPlatform::get_variant_base_path("res://boss.low.gd", tags) == "res://boss.gd");
	CHECK(EditorExportPlatform::get_variant_base_path("res://levels/v1.2/tree.retro.tscn", tags) == "res://levels/v1.2/tree.tscn");
	CHECK_MESSAGE(EditorExportPlatform::get_variant_base_path("res://boss.gd", tags).is_empty(), "A file without a tag isn't a variant.");
	CHECK_MESSAGE(EditorExportPlatform::get_variant_base_path("res://boss.mobile.gd", tags).is_empty(), "A tag no preset lists doesn't make a variant.");
	CHECK_MESSAGE(EditorExportPlatform::get_variant_base_path("res://v1.2/boss.gd", { "2" }).is_empty(), "Dots in folder names aren't tags.");
	CHECK_MESSAGE(EditorExportPlatform::get_variant_base_path("res://.low.gd", tags).is_empty(), "A variant needs a name before its tag.");
}

TEST_CASE("[Editor][Export] Variants are found in the order of the tags") {
	const String dir = TestUtils::get_temp_path("export_variants");
	DirAccess::make_dir_recursive_absolute(dir);
	const String base = dir.path_join("boss.gd");
	for (const String &file : { String("boss.gd"), String("boss.low.gd"), String("boss.retro.gd") }) {
		Ref<FileAccess> f = FileAccess::open(dir.path_join(file), FileAccess::WRITE);
		REQUIRE(f.is_valid());
		f->store_string("extends Node\n");
	}

	CHECK(EditorExportPlatform::find_variant(base, { "retro", "low" }) == dir.path_join("boss.retro.gd"));
	CHECK(EditorExportPlatform::find_variant(base, { "mobile", "low" }) == dir.path_join("boss.low.gd"));
	CHECK_MESSAGE(EditorExportPlatform::find_variant(base, { "mobile" }).is_empty(), "Without a matching variant the file itself is used.");
	CHECK(EditorExportPlatform::find_variant(base, {}).is_empty());

	for (const String &file : { String("boss.gd"), String("boss.low.gd"), String("boss.retro.gd") }) {
		DirAccess::remove_absolute(dir.path_join(file));
	}
	DirAccess::remove_absolute(dir);
}

} // namespace TestExportVariants

#endif // TOOLS_ENABLED
