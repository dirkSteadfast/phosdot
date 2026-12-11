# Texture atlases built at export

Textures stay separate files while a project is made. A project's **atlas table** (`TextureAtlasTable`, a committed `.tres` at
`rendering/textures/atlas/table_path`, `res://texture_atlases.tres` by default) gives some of them an atlas, an order in it and the settings
they are packed with. Exporting the project, with `rendering/textures/atlas/build_at_export` on, packs each atlas's textures into one
texture. With the setting off (the default), exports are unchanged.

The table never changes a texture's import: the editor shows and samples each texture as before.

## What is here

| Piece | Built in | What |
|---|---|---|
| `TextureAtlasTable`, `TextureAtlasEntry`, `TextureAtlasDefinition` | Editor and export templates | The table: one entry per texture (its UID and path, its atlas, its order, repeat, colour depth, palette, page, place) and one definition per atlas (its name, layout and padding) |
| `TextureAtlasEditorPlugin` (`editor/`) | Editor | Keeps the table in step with the FileSystem dock: a moved or renamed texture's entry follows it; a removed one is kept and marked missing |
| `TextureAtlasDock` (`editor/`) | Editor | The "Texture Atlases" dock: the atlases and their textures in order. Drop textures from the FileSystem dock onto an atlas or between its textures, drag them to reorder or to another atlas, add and remove atlases; a picked atlas or texture is edited in the Inspector. Each change is to the table only, saved at once, and can be undone |
| `TextureAtlasBuilder` (`editor/`) | Editor | Packs an atlas's textures: the plain layout (RGBA8, in the list's order or tight, edge padding, a width cap) and the paged layout (pages, 4-, 8- and 16-bit, palettes) |
| `TextureAtlasExportPlugin` (`editor/`) | Editor | Builds the atlases at export: a paged atlas into a `TextureAtlasMap`; a plain one into a texture and a map, with the meshes that use it changed to sample it (`TextureAtlasPlainExport`, below) |
| `TextureAtlasPlainExport` (`editor/`) | Editor | The plain layout at export: which textures go in, the meshes' UVs mapped and their materials swapped and shared |
| `TextureAtlasMap` | Editor and export templates | An atlas's picture and each texture's place in it, for run time |
| `tests/` | Tests (`tests=yes`) | Unit tests, run with `--test --test-case="*TextureAtlas*"` |

In the paged layout, an entry set to Repeat is placed at a multiple of its own size inside its page, with a texture window in its place
(`window_mask`, `window_offset`) for `paged_window()` in `shaders/paged_texture.gdshaderinc`; its sides must be powers of two from 8 to
256, or it's left out with a warning. Auto and Clamp entries are packed as before: the paged layout changes no mesh, so which textures
repeat is the entry's to say.

## The plain layout at export

With `rendering/textures/atlas/build_at_export` on, each plain atlas's textures are packed into one RGBA8 texture, exported at
`TextureAtlasMap.get_texture_path()` with its map. Then each mesh surface that samples one of them is changed in the export only:
its UVs are mapped into the texture's rectangle and its material is swapped for one that samples the atlas, materials alike but for
the texture becoming one. The project's own files are never changed, and every texture's own file stays in the export, so anything
else that uses it still works.

A surface is changed only when it's safe to:
- its own material (on the mesh) is a `StandardMaterial3D` or `ORMMaterial3D` whose only texture is the albedo, with UV1's scale and
  offset as they are by default, no triplanar mapping and no next pass;
- its UVs stay within 0-1. A texture whose entry is set to Auto and that repeats across a face of any mesh in the project is left out
  of the atlas, with a line naming it and the mesh; Repeat always leaves it out, Clamp always puts it in (its UVs clamped);
- its node doesn't override the mesh's materials (`material_override`, a surface override): such a node gets its own copy of the mesh,
  left as it was.

Finding repeats means loading the project's scenes and meshes once at the start of the export. Changing a material or mesh at run
time is the project's own business: `TextureAtlasMap.get_place()` gives a texture's place in the atlas.

## Finding a texture's entry

Entries are found by the texture's UID first, then by its path. A texture moved or renamed in the FileSystem dock keeps its UID (its
`.import` and `.uid` files move with it), and the editor plugin updates the entry's path. If the UID no longer leads to the entry's
path, the path wins when its file exists, and the UID's path is taken when only that one does; the entry's path and UID are then written
back. An entry whose texture can't be found either way is kept and listed as missing, so it can be fixed by hand rather than lost.

The module touches no file outside this folder.
