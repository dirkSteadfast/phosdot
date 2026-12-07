extends Node
# Camera3D.pixel_aspect's test: one scene (a sphere, a cube, a lit floor with a directional light's shadows) seen by two
# cameras placed alike:
#  - A: a 512x240 viewport with pixel_aspect 0.625, so shown at 4:3 (512 / 240 * 0.625 = 4 / 3);
#  - B: a 640x480 viewport with square pixels, 4:3 too.
# In each projection mode (perspective, orthogonal, frustum with an offset) it checks that:
#  - the two cameras' projections are the same (get_camera_projection), as are their screen positions
#    (unproject_position), rays (project_ray_normal, project_ray_origin) and frustum tests (is_position_in_frustum),
#    each in the viewport's own fraction;
#  - the rendered images agree in shape: each object's and the shadows' bounding box, as a fraction of the image, within
#    2 of A's pixels, and their share of the image within 5%;
#  - B scaled down to A's size matches A but for edge pixels (under 2% more than a quarter apart), at least 4 times
#    closer than the control;
#  - and, as a control, that A drawn with pixel_aspect 1.0 does NOT agree (the sphere comes out 1.6 times as wide).
# The images go to --out (default user://). Quits with 0 when every check passes, 1 otherwise.

const MODES := ["perspective", "orthogonal", "frustum"]
var _out := "user://"
var _failed := 0


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	var at := args.find("--out")
	if at >= 0 and at + 1 < args.size():
		_out = args[at + 1]
	DirAccess.make_dir_recursive_absolute(_out)
	for mode in MODES:
		var a := _make_view(Vector2i(512, 240), 0.625, mode)
		var b := _make_view(Vector2i(640, 480), 1.0, mode)
		var control := _make_view(Vector2i(512, 240), 1.0, mode)
		for i in 6:
			await RenderingServer.frame_post_draw
		_check_queries(mode, a, b)
		var ia := _picture(a, "%s_a_512x240_pa0.625" % mode)
		var ib := _picture(b, "%s_b_640x480_square" % mode)
		var ic := _picture(control, "%s_control_512x240_pa1" % mode)
		_check_pictures(mode, ia, ib, true)
		_check_pictures(mode + " (control, pixel_aspect 1)", ic, ib, false)
		# B scaled to A's size: A should match it much more closely than the control does.
		var near := _apart(ia, ib)
		var far := _apart(ic, ib)
		_expect("%s: B scaled to 512x240 against A" % mode, near < 0.02 and near * 4.0 < far,
			"%.2f%% of pixels apart, against the control's %.2f%%" % [near * 100.0, far * 100.0])
		for v in [a, b, control]:
			v.queue_free()
		await get_tree().process_frame
	print("RESULT: %s" % ("PASS" if _failed == 0 else "FAIL (%d)" % _failed))
	get_tree().quit(0 if _failed == 0 else 1)


func _make_view(size: Vector2i, pixel_aspect: float, mode: String) -> SubViewport:
	var view := SubViewport.new()
	view.size = size
	view.own_world_3d = true
	view.msaa_3d = Viewport.MSAA_DISABLED
	view.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(view)

	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color.BLACK
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.05, 0.05, 0.05)
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	var world := WorldEnvironment.new()
	world.environment = env
	view.add_child(world)

	var light := DirectionalLight3D.new()
	light.shadow_enabled = true
	light.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL
	light.rotation_degrees = Vector3(-60, 30, 0)
	view.add_child(light)

	view.add_child(_mesh(SphereMesh.new(), Color(1, 0, 0), true, Vector3(-1.5, 1.0, 0.0)))
	var box := BoxMesh.new()
	box.size = Vector3(1.2, 1.2, 1.2)
	view.add_child(_mesh(box, Color(0, 1, 0), true, Vector3(1.5, 0.6, 0.0)))
	var floor_mesh := PlaneMesh.new()
	floor_mesh.size = Vector2(12, 12)
	view.add_child(_mesh(floor_mesh, Color(0, 0, 1), false, Vector3.ZERO))

	var camera := Camera3D.new()
	camera.pixel_aspect = pixel_aspect
	camera.near = 0.05
	camera.far = 100.0
	match mode:
		"perspective":
			camera.projection = Camera3D.PROJECTION_PERSPECTIVE
			camera.fov = 50.0
		"orthogonal":
			camera.projection = Camera3D.PROJECTION_ORTHOGONAL
			camera.size = 6.0
		"frustum":
			camera.projection = Camera3D.PROJECTION_FRUSTUM
			camera.size = 2.0 * 0.05 * tan(deg_to_rad(25.0))
			camera.frustum_offset = Vector2(0.008, 0.004)
	view.add_child(camera)
	camera.look_at_from_position(Vector3(0, 3, 6), Vector3(0, 0.5, 0))
	camera.make_current()
	return view


func _mesh(mesh: Mesh, colour: Color, unshaded: bool, at: Vector3) -> MeshInstance3D:
	var material := StandardMaterial3D.new()
	material.albedo_color = colour
	if unshaded:
		material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = material
	node.position = at
	return node


func _camera(view: SubViewport) -> Camera3D:
	return view.get_camera_3d()


func _expect(what: String, ok: bool, detail := "") -> void:
	print("%s %s%s" % ["ok  " if ok else "FAIL", what, (": " + detail) if detail != "" else ""])
	if not ok:
		_failed += 1


func _check_queries(mode: String, a: SubViewport, b: SubViewport) -> void:
	var ca := _camera(a)
	var cb := _camera(b)
	var pa := ca.get_camera_projection()
	var pb := cb.get_camera_projection()
	var worst := 0.0
	for c in 4:
		for r in 4:
			worst = maxf(worst, absf(pa[c][r] - pb[c][r]))
	_expect("%s: the projections the same" % mode, worst < 1e-5, "largest difference %.7f" % worst)

	var points := [Vector3(-1.5, 1.0, 0.0), Vector3(1.5, 0.6, 0.0), Vector3(2.9, 0.0, 1.0), Vector3(-3.4, 0.2, -0.5)]
	var apart := 0.0
	for p in points:
		var sa: Vector2 = ca.unproject_position(p) / Vector2(a.size)
		var sb: Vector2 = cb.unproject_position(p) / Vector2(b.size)
		apart = maxf(apart, (sa - sb).length())
	_expect("%s: unproject_position the same" % mode, apart < 1e-5, "largest difference %.7f of the image" % apart)

	var rays := 0.0
	for f in [Vector2(0.1, 0.2), Vector2(0.5, 0.5), Vector2(0.93, 0.71)]:
		rays = maxf(rays, (ca.project_ray_normal(f * Vector2(a.size)) - cb.project_ray_normal(f * Vector2(b.size))).length())
		rays = maxf(rays, (ca.project_ray_origin(f * Vector2(a.size)) - cb.project_ray_origin(f * Vector2(b.size))).length())
	_expect("%s: the rays the same" % mode, rays < 1e-4, "largest difference %.7f" % rays)

	# Points just inside and just outside the shown image's left and right edges, at the sphere's depth.
	var same := true
	for f in [0.02, 0.98, -0.02, 1.02]:
		var p := cb.project_position(Vector2(f * b.size.x, 0.5 * b.size.y), 5.0)
		if ca.is_position_in_frustum(p) != cb.is_position_in_frustum(p):
			same = false
	_expect("%s: is_position_in_frustum the same at the edges" % mode, same)


func _picture(view: SubViewport, name: String) -> Image:
	var image := view.get_texture().get_image()
	image.save_png(_out.path_join(name + ".png"))
	return image


# The share of pixels where b, scaled to a's size, is more than a quarter apart from a in some channel.
func _apart(a: Image, b: Image) -> float:
	var scaled := b.duplicate() as Image
	scaled.resize(a.get_width(), a.get_height(), Image.INTERPOLATE_LANCZOS)
	var n := 0
	for y in a.get_height():
		for x in a.get_width():
			var p := a.get_pixel(x, y)
			var q := scaled.get_pixel(x, y)
			if maxf(absf(p.r - q.r), maxf(absf(p.g - q.g), absf(p.b - q.b))) > 0.25:
				n += 1
	return float(n) / (a.get_width() * a.get_height())


# Each part's bounding box as fractions of the image (x0, y0, x1, y1), and its share of the image.
func _parts(image: Image) -> Dictionary:
	var w := image.get_width()
	var h := image.get_height()
	var boxes := {}
	var counts := {}
	for y in h:
		for x in w:
			var c := image.get_pixel(x, y)
			var part := ""
			if c.r > 0.5 and c.g < 0.3 and c.b < 0.3:
				part = "sphere"
			elif c.g > 0.5 and c.r < 0.3 and c.b < 0.3:
				part = "cube"
			elif c.b > 0.6 and c.r < 0.3 and c.g < 0.3:
				part = "lit floor"
			# The floor in shadow is lit by the ambient light alone (blue about 0.05); the sky is black (0).
			elif c.b > 0.03 and c.b < 0.45 and c.r < 0.2 and c.g < 0.2:
				part = "shadow"
			if part == "":
				continue
			var r: Rect2i = boxes.get(part, Rect2i(x, y, 0, 0))
			boxes[part] = r.expand(Vector2i(x, y)).expand(Vector2i(x + 1, y + 1))
			counts[part] = counts.get(part, 0) + 1
	var parts := {}
	for part in boxes:
		var r: Rect2i = boxes[part]
		parts[part] = [Vector4(float(r.position.x) / w, float(r.position.y) / h, float(r.end.x) / w, float(r.end.y) / h), float(counts[part]) / (w * h)]
	return parts


func _check_pictures(what: String, ia: Image, ib: Image, should_agree: bool) -> void:
	var pa := _parts(ia)
	var pb := _parts(ib)
	var tol := Vector2(2.0 / ia.get_width(), 2.0 / ia.get_height())
	var agree := true
	var lines := []
	for part in ["sphere", "cube", "shadow", "lit floor"]:
		if not pa.has(part) or not pb.has(part):
			lines.append("%s missing (%s, %s)" % [part, pa.has(part), pb.has(part)])
			agree = false
			continue
		var ba: Vector4 = pa[part][0]
		var bb: Vector4 = pb[part][0]
		var ok := absf(ba.x - bb.x) <= tol.x and absf(ba.z - bb.z) <= tol.x and absf(ba.y - bb.y) <= tol.y and absf(ba.w - bb.w) <= tol.y
		var share := absf(pa[part][1] - pb[part][1]) / maxf(pb[part][1], 1e-6)
		ok = ok and share <= 0.05
		lines.append("%s %s box %.4f..%.4f x %.4f..%.4f against %.4f..%.4f x %.4f..%.4f, share %.2f%% apart" % [
			part, "agrees" if ok else "differs", ba.x, ba.z, ba.y, ba.w, bb.x, bb.z, bb.y, bb.w, share * 100.0])
		agree = agree and ok
	if should_agree:
		_expect("%s: the images agree" % what, agree, "; ".join(lines))
	else:
		_expect("%s: the images differ" % what, not agree, "; ".join(lines))
