extends Node3D

# Manual GPU test for Portal3D rendering.
#
# It places one portal pair, a red marker beyond the destination and a magenta
# blocker between the virtual camera and the destination, then looks at the
# source portal from 100 random positions/orientations. The portal must show
# the red marker at the screen center (the blocker must be clipped). A grey
# center means the portal view rendered nothing; magenta means the blocker
# leaked through.
#
# Run from the repository root:
#   bin/godot.linuxbsd.editor.x86_64 --path tests/portal_visual res://orbit.tscn
# Images are written to the user://orbit directory; the global path is printed.

const CAPTURES := 100
const OUT_DIR := "user://orbit"

var a: Portal3D
var b: Portal3D
var cam: Camera3D
var ref_viewport: SubViewport
var ref_cam: Camera3D
var marker: MeshInstance3D
var blocker: MeshInstance3D
var rng := RandomNumberGenerator.new()
var frames := 0
var captures := 0
var failures := 0
var busy := false
var recursion_depth := 0

func _unshaded_sphere(color: Color, radius: float) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var mesh := SphereMesh.new()
	mesh.radius = radius
	mesh.height = radius * 2.0
	mi.mesh = mesh
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = color
	mi.material_override = mat
	add_child(mi)
	return mi

func _ready():
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("depth="):
			recursion_depth = int(arg.trim_prefix("depth="))
		elif arg == "debug=1":
			ProjectSettings.set_setting("rendering/portals/debug_colors", true)
		elif arg.begins_with("scale="):
			ProjectSettings.set_setting("rendering/portals/resolution_scale", float(arg.trim_prefix("scale=")))
		elif arg.begins_with("mode="):
			ProjectSettings.set_setting("rendering/portals/composite_mode", int(arg.trim_prefix("mode=")))
		elif arg == "dynres=0":
			ProjectSettings.set_setting("rendering/portals/dynamic_resolution", false)
		elif arg == "dynres=1":
			ProjectSettings.set_setting("rendering/portals/dynamic_resolution", true)
	ProjectSettings.set_setting("rendering/portals/max_recursion_depth", recursion_depth)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))
	print("Writing captures to: ", ProjectSettings.globalize_path(OUT_DIR))
	rng.seed = 987654321

	a = Portal3D.new()
	a.name = "A"
	add_child(a)

	b = Portal3D.new()
	b.name = "B"
	b.position = Vector3(10, 0, 0)
	add_child(b)

	a.destination = a.get_path_to(b)
	b.destination = b.get_path_to(a)

	marker = _unshaded_sphere(Color(1, 0, 0), 0.5)
	blocker = _unshaded_sphere(Color(1, 0, 1), 0.5)

	cam = Camera3D.new()
	add_child(cam)
	cam.current = true

	# A plain camera at the virtual transform gives a reference image without
	# oblique clipping. It should always show the magenta blocker.
	ref_viewport = SubViewport.new()
	ref_viewport.size = Vector2i(640, 360)
	ref_viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(ref_viewport)
	ref_cam = Camera3D.new()
	ref_viewport.add_child(ref_cam)
	ref_cam.current = true

func _classify(image: Image) -> String:
	var color := image.get_pixel(image.get_width() / 2, image.get_height() / 2)
	if color.r < 0.2 and color.g < 0.2 and color.b < 0.25:
		return "fallback"
	if color.r > 0.15 and color.r > 1.5 * color.g and color.r > 1.5 * color.b:
		return "red"
	if color.r > 0.15 and color.b > 0.15 and color.g < minf(color.r, color.b) * 0.6:
		return "magenta"
	if absf(color.r - color.g) < 0.08 and absf(color.g - color.b) < 0.08:
		return "grey"
	return "other"

func _process(_delta):
	frames += 1
	if frames < 3 or busy:
		return
	if captures >= CAPTURES:
		print("FAILURES: %d / %d" % [failures, CAPTURES])
		get_tree().quit(1 if failures > 0 else 0)
		return

	busy = true
	var dist := rng.randf_range(0.2, 8.0)
	if rng.randf() < 0.4:
		# Also approach from behind / cross the plane.
		dist = -rng.randf_range(0.5, 6.0)
	var dir := Vector3(rng.randfn(), rng.randfn(), rng.randfn()).normalized()
	if absf(dir.z) < 0.02:
		dir.z = 0.02
		dir = dir.normalized()
	cam.position = a.global_position + dir * dist
	cam.look_at(a.global_position, Vector3.UP)

	b.rotation = Vector3(rng.randf_range(-PI, PI), rng.randf_range(-PI, PI), rng.randf_range(-PI, PI))

	# On the virtual camera's center ray: marker beyond B, blocker between the
	# camera and B. The offset is rotated by B, because the virtual camera is
	# B * A^-1 * cam.
	var dir_b := b.global_transform.basis * dir
	var side := signf(dist)
	marker.global_position = b.global_position - dir_b * 2.0 * side
	blocker.global_position = b.global_position + dir_b * (dist * 0.5)

	var mapping := b.global_transform * a.global_transform.affine_inverse()
	ref_cam.global_transform = mapping * cam.global_transform
	ref_cam.fov = cam.fov
	ref_cam.near = cam.near
	ref_cam.far = cam.far
	ref_cam.keep_aspect = cam.keep_aspect

	# Let the reference SubViewport and the portal render targets settle on the
	# new configuration before reading them back.
	for i in 3:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var main_image := get_viewport().get_texture().get_image()
	var ref_image := ref_viewport.get_texture().get_image()
	var kind := _classify(main_image)
	var ref_kind := _classify(ref_image)
	if kind != "red" and not (recursion_depth > 0 and kind == "fallback"):
		failures += 1
	print("%03d portal=%s ref=%s dist=%.2f" % [captures, kind, ref_kind, dist])
	main_image.save_png("%s/frame_%03d_f%05d.png" % [OUT_DIR, captures, Engine.get_frames_drawn()])
	ref_image.save_png("%s/ref_%03d.png" % [OUT_DIR, captures])
	captures += 1
	busy = false
