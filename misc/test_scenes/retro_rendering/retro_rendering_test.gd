extends Node
# Retro rendering's test (Viewport.retro_*, ProjectSettings rendering/retro_rendering/enabled). Each check renders a small scene in its own
# SubViewport and reads the picture back:
#  - vertex snapping: a face-on quad at a position off the grid, with a 64x48 grid over a 512x384 viewport, has every edge on a multiple of
#    8 pixels; without snapping (the control) it doesn't;
#  - affine texture mapping: a textured plane at a grazing angle drawn with a StandardMaterial3D matches the same plane drawn with a shader
#    whose UV varying is declared noperspective by hand, and differs from it with the setting off; PERSPECTIVE_UV gives back the
#    perspective-correct picture with the setting on; a material with the affine_texture_mapping_disabled render mode keeps perspective;
#  - color depth: a gray ramp cut to 3 bits has exactly 8 levels; dithering a flat gray between two levels gives exactly two
#    levels in a pattern that repeats every 4 pixels; a fragment that writes RETRO_DITHER = false stays flat;
#  - switching: affine texture mapping toggled every frame gives pictures that alternate frame by frame (no shader recompiled);
#  - names: a shader with its own DITHER constant (a name a user shader may well have) still compiles and draws.
# Run with --expect-off (and the project setting off) to check that the properties then change nothing.
# The pictures go to --out (default user://). Quits with 0 when every check passes, 1 otherwise.

const SIZE := Vector2i(512, 384)
var _out := "user://"
var _failed := 0
var _expect_off := false
var _checker: ImageTexture


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	var at := args.find("--out")
	if at >= 0 and at + 1 < args.size():
		_out = args[at + 1]
	_expect_off = args.has("--expect-off")
	DirAccess.make_dir_recursive_absolute(_out)
	var setting: bool = ProjectSettings.get_setting("rendering/retro_rendering/enabled", false)
	print("renderer: %s, rendering/retro_rendering/enabled: %s" % [RenderingServer.get_current_rendering_method(), setting])
	_checker = _make_checker()
	await _check_names()
	await _check_snap()
	await _check_affine()
	await _check_color_depth()
	await _check_switching()
	print("RESULT: %s" % ("PASS" if _failed == 0 else "FAIL (%d)" % _failed))
	get_tree().quit(0 if _failed == 0 else 1)


func _expect(what: String, ok: bool, detail := "") -> void:
	print("%s %s%s" % ["ok  " if ok else "FAIL", what, (": " + detail) if detail != "" else ""])
	if not ok:
		_failed += 1


# With --expect-off a retro check must find the setting's effect absent: the "on" pictures equal the "off" ones.
func _expect_retro(what: String, on_effect: bool, detail := "") -> void:
	if _expect_off:
		_expect(what + " (setting off: no effect)", not on_effect, detail)
	else:
		_expect(what, on_effect, detail)


func _view() -> SubViewport:
	var view := SubViewport.new()
	view.size = SIZE
	view.own_world_3d = true
	view.msaa_3d = Viewport.MSAA_DISABLED
	view.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(view)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color.BLACK
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	var world := WorldEnvironment.new()
	world.environment = env
	view.add_child(world)
	return view


func _camera(view: SubViewport, orthogonal: bool, from: Vector3, to: Vector3) -> Camera3D:
	var camera := Camera3D.new()
	if orthogonal:
		camera.projection = Camera3D.PROJECTION_ORTHOGONAL
		camera.size = 6.0
	else:
		camera.fov = 60.0
	view.add_child(camera)
	camera.look_at_from_position(from, to, Vector3.UP)
	camera.make_current()
	return camera


func _unshaded(color: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.albedo_color = color
	return m


func _quad(view: SubViewport, size: Vector2, material: Material, at: Vector3, rotation := Vector3.ZERO) -> MeshInstance3D:
	var mesh := QuadMesh.new()
	mesh.size = size
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = material
	node.position = at
	node.rotation_degrees = rotation
	view.add_child(node)
	return node


func _picture(view: SubViewport, name: String) -> Image:
	await RenderingServer.frame_post_draw
	await RenderingServer.frame_post_draw
	var image := view.get_texture().get_image()
	image.convert(Image.FORMAT_RGBA8)
	image.save_png(_out.path_join(name + ".png"))
	return image


func _make_checker() -> ImageTexture:
	var image := Image.create(64, 64, false, Image.FORMAT_RGBA8)
	for y in 64:
		for x in 64:
			image.set_pixel(x, y, Color.WHITE if ((x >> 3) + (y >> 3)) % 2 == 0 else Color(0.1, 0.3, 0.9))
	return ImageTexture.create_from_image(image)


func _textured_standard() -> StandardMaterial3D:
	var m := _unshaded(Color.WHITE)
	m.albedo_texture = _checker
	m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	m.uv1_scale = Vector3(4, 4, 1)
	return m


func _shader(code: String) -> ShaderMaterial:
	var shader := Shader.new()
	shader.code = code
	var m := ShaderMaterial.new()
	m.shader = shader
	m.set_shader_parameter("tex", _checker)
	return m


func _differing(a: Image, b: Image) -> int:
	var n := 0
	for y in a.get_height():
		for x in a.get_width():
			if a.get_pixel(x, y) != b.get_pixel(x, y):
				n += 1
	return n


func _check_names() -> void:
	var own := _shader("""shader_type spatial;
render_mode unshaded;
const float DITHER = 1.0;
void fragment() { ALBEDO = vec3(DITHER); }
""")
	var view := _view()
	_camera(view, true, Vector3(0, 0, 5), Vector3.ZERO)
	_quad(view, Vector2(2, 2), own, Vector3.ZERO)
	var image: Image = await _picture(view, "names")
	var centre := image.get_pixel(SIZE.x / 2, SIZE.y / 2)
	_expect("names: a shader's own DITHER constant compiles and draws", centre.r > 0.9, "centre %s" % centre)
	view.queue_free()


func _check_snap() -> void:
	var results := {}
	for snap in [false, true]:
		var view := _view()
		view.retro_resolution = Vector2i(64, 48)
		view.retro_vertex_snap = snap
		_camera(view, true, Vector3(0, 0, 5), Vector3.ZERO)
		_quad(view, Vector2(1.37, 1.13), _unshaded(Color.WHITE), Vector3(0.211, -0.173, 0))
		var image: Image = await _picture(view, "snap_%s" % snap)
		# Every column and row where the picture changes from black to white or back.
		var off_grid := 0
		var edges := 0
		for y in SIZE.y:
			for x in range(1, SIZE.x):
				if (image.get_pixel(x, y).r > 0.5) != (image.get_pixel(x - 1, y).r > 0.5):
					edges += 1
					if x % 8 != 0:
						off_grid += 1
		for x in SIZE.x:
			for y in range(1, SIZE.y):
				if (image.get_pixel(x, y).r > 0.5) != (image.get_pixel(x, y - 1).r > 0.5):
					edges += 1
					if y % 8 != 0:
						off_grid += 1
		results[snap] = [edges, off_grid]
		view.queue_free()
	_expect("snap: the quad has edges", results[true][0] > 0 and results[false][0] > 0)
	_expect_retro("snap: every edge on the 64x48 grid with snapping", results[true][1] == 0,
		"%d of %d edge pixels off the grid (without snapping: %d of %d)" % [results[true][1], results[true][0], results[false][1], results[false][0]])
	_expect("snap: the control (no snapping) has edges off the grid", results[false][1] > 0)


func _plane_view(affine: bool, material: Material) -> SubViewport:
	var view := _view()
	view.retro_affine_texture_mapping = affine
	_camera(view, false, Vector3(0, 0.6, 3), Vector3(0, 0, -2))
	_quad(view, Vector2(4, 12), material, Vector3(0, 0, -3), Vector3(-90, 0, 0))
	return view


func _check_affine() -> void:
	var by_hand := _shader("""shader_type spatial;
render_mode unshaded;
uniform sampler2D tex : source_color, filter_nearest, repeat_enable;
varying noperspective vec2 affine_uv;
void vertex() { affine_uv = UV * vec2(4.0, 4.0); }
void fragment() { ALBEDO = texture(tex, affine_uv).rgb; }
""")
	var perspective_uv := _shader("""shader_type spatial;
render_mode unshaded;
uniform sampler2D tex : source_color, filter_nearest, repeat_enable;
void vertex() { UV = UV * vec2(4.0, 4.0); }
void fragment() { ALBEDO = texture(tex, PERSPECTIVE_UV).rgb; }
""")
	var opted_out := _textured_standard()
	opted_out.disable_retro_rendering = true

	var pictures := {}
	for item in [["standard_on", true, _textured_standard()], ["standard_off", false, _textured_standard()], ["by_hand", false, by_hand],
			["perspective_uv_on", true, perspective_uv], ["opted_out_on", true, opted_out]]:
		var view := _plane_view(item[1], item[2])
		pictures[item[0]] = await _picture(view, "affine_" + item[0])
		view.queue_free()
	var on_vs_hand := _differing(pictures["standard_on"], pictures["by_hand"])
	var off_vs_hand := _differing(pictures["standard_off"], pictures["by_hand"])
	_expect("affine: the noperspective qualifier (by hand) differs from perspective", off_vs_hand > 1000, "%d pixels" % off_vs_hand)
	_expect_retro("affine: a StandardMaterial3D with the setting matches noperspective by hand", on_vs_hand * 200 < off_vs_hand,
		"%d pixels apart, against %d without the setting" % [on_vs_hand, off_vs_hand])
	var p := _differing(pictures["perspective_uv_on"], pictures["standard_off"])
	_expect("affine: PERSPECTIVE_UV with the setting is the perspective picture", p * 200 < off_vs_hand, "%d pixels apart" % p)
	var o := _differing(pictures["opted_out_on"], pictures["standard_off"])
	_expect("affine: disable_retro_rendering keeps perspective", o * 200 < off_vs_hand, "%d pixels apart" % o)


func _levels(image: Image, column: int) -> Array:
	var seen := {}
	for y in image.get_height():
		for x in range(column if column >= 0 else 0, column + 1 if column >= 0 else image.get_width()):
			seen[image.get_pixel(x, y).to_rgba32()] = true
	return seen.keys()


func _check_color_depth() -> void:
	# A ramp across the picture, its value the screen position (no texture), cut to 3 bits.
	var ramp := _shader("""shader_type spatial;
render_mode unshaded;
void fragment() { ALBEDO = vec3((FRAGCOORD.x - 0.5) / (VIEWPORT_SIZE.x - 1.0)); } // 0 to 1 across, both ends included
""")
	var flat := _shader("""shader_type spatial;
render_mode unshaded;
uniform float value = 0.5;
uniform bool dithers = true;
void fragment() { ALBEDO = vec3(value); RETRO_DITHER = dithers; }
""")
	var images := {}
	for item in [["ramp", ramp, false], ["flat_dither", flat, true]]:
		var view := _view()
		view.retro_color_depth = 3
		view.retro_dither = item[2]
		_camera(view, true, Vector3(0, 0, 5), Vector3.ZERO)
		_quad(view, Vector2(20, 20), item[1], Vector3.ZERO)
		images[item[0]] = await _picture(view, "color_" + item[0])
		view.queue_free()
	# Value 0.5 is 3.5 of 3 bits' 7 levels: truncated it's 3/7, and the dither (0 to 1 level) puts it on 3/7 or 4/7.
	flat.set_shader_parameter("dithers", false)
	var view := _view()
	view.retro_color_depth = 3
	view.retro_dither = true
	_camera(view, true, Vector3(0, 0, 5), Vector3.ZERO)
	_quad(view, Vector2(20, 20), flat, Vector3.ZERO)
	images["flat_no_dither"] = await _picture(view, "color_flat_no_dither")
	view.queue_free()

	var ramp_levels := _levels(images["ramp"], -1).size()
	_expect_retro("color depth: a ramp cut to 3 bits has 8 levels", ramp_levels == 8, "%d levels" % ramp_levels)
	var dithered: Image = images["flat_dither"]
	var levels := _levels(dithered, -1).size()
	var periodic := true
	for y in range(0, SIZE.y - 4):
		for x in range(0, SIZE.x - 4):
			if dithered.get_pixel(x, y) != dithered.get_pixel(x + 4, y) or dithered.get_pixel(x, y) != dithered.get_pixel(x, y + 4):
				periodic = false
	_expect_retro("color depth: a dithered flat gray takes two levels, repeating every 4 pixels", levels == 2 and periodic,
		"%d levels, periodic %s" % [levels, periodic])
	var flat_levels := _levels(images["flat_no_dither"], -1).size()
	_expect("color depth: RETRO_DITHER = false stays flat", flat_levels == 1, "%d levels" % flat_levels)


func _check_switching() -> void:
	var view := _plane_view(false, _textured_standard())
	await _picture(view, "switch_warmup")
	var frames := []
	for i in 6:
		view.retro_affine_texture_mapping = i % 2 == 1
		await RenderingServer.frame_post_draw
		var image := view.get_texture().get_image()
		frames.append(image)
	var alternates := true
	for i in range(2, 6):
		if _differing(frames[i], frames[i - 2]) != 0:
			alternates = false
	var changes := _differing(frames[4], frames[5])
	_expect("switching: the same setting gives the same picture every other frame", alternates)
	_expect_retro("switching: affine toggled every frame changes the picture every frame", changes > 1000, "%d pixels between two frames" % changes)
	view.queue_free()
