extends Node3D

# Measures sub-pixel alignment between the portal image and a direct view from
# the virtual camera. A fine checkerboard is placed beyond the destination, the
# destination quad is hidden, and the captured portal center is correlated
# against the reference view shifted by -2..2 pixels. The best shift must be
# (0, 0); a one-pixel bias shows up as (+-1, 0) or (0, +-1).

const PATCH_RADIUS := 32
const MAX_SHIFT := 2
const OUT_DIR := "user://alignment"

var a: Portal3D
var b: Portal3D
var cam: Camera3D
var ref_viewport: SubViewport
var ref_cam: Camera3D
var frames := 0
var done := false

func _checker_texture(size: int, square: int) -> ImageTexture:
	var image := Image.create(size, size, false, Image.FORMAT_RGB8)
	for y in size:
		for x in size:
			var on := ((x / square) + (y / square)) % 2 == 0
			image.set_pixel(x, y, Color.WHITE if on else Color.BLACK)
	return ImageTexture.create_from_image(image)

func _ready():
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))
	ProjectSettings.set_setting("rendering/portals/max_recursion_depth", 0)
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("scale="):
			ProjectSettings.set_setting("rendering/portals/resolution_scale", float(arg.trim_prefix("scale=")))

	a = Portal3D.new()
	a.name = "A"
	add_child(a)
	b = Portal3D.new()
	b.name = "B"
	b.position = Vector3(10, 0, 0)
	add_child(b)
	a.destination = a.get_path_to(b)
	b.destination = b.get_path_to(a)
	# The reference camera looks straight at B; hide its quad so it does not
	# cover the checkerboard.
	b.visible = false

	var plane := MeshInstance3D.new()
	var mesh := QuadMesh.new()
	mesh.size = Vector2(10, 10)
	plane.mesh = mesh
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_texture = _checker_texture(512, 8)
	material.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	plane.material_override = material
	plane.position = Vector3(10, 0, -3)
	add_child(plane)

	cam = Camera3D.new()
	cam.position = Vector3(0, 0, 4)
	add_child(cam)
	cam.current = true
	cam.look_at(Vector3.ZERO, Vector3.UP)

	ref_viewport = SubViewport.new()
	ref_viewport.size = Vector2i(640, 360)
	ref_viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(ref_viewport)
	ref_cam = Camera3D.new()
	ref_viewport.add_child(ref_cam)
	ref_cam.current = true
	ref_cam.global_transform = b.global_transform * a.global_transform.affine_inverse() * cam.global_transform
	ref_cam.fov = cam.fov
	ref_cam.near = cam.near
	ref_cam.far = cam.far
	ref_cam.keep_aspect = cam.keep_aspect

func _luma(image: Image, x: int, y: int) -> float:
	var color := image.get_pixel(x, y)
	return (color.r + color.g + color.b) / 3.0

func _correlation(main_image: Image, ref_image: Image, shift: Vector2i) -> float:
	var center := Vector2i(main_image.get_width() / 2, main_image.get_height() / 2)
	var main_values := PackedFloat32Array()
	var ref_values := PackedFloat32Array()
	for y in range(center.y - PATCH_RADIUS, center.y + PATCH_RADIUS):
		for x in range(center.x - PATCH_RADIUS, center.x + PATCH_RADIUS):
			main_values.append(_luma(main_image, x, y))
			ref_values.append(_luma(ref_image, x + shift.x, y + shift.y))

	var main_mean := 0.0
	var ref_mean := 0.0
	for i in main_values.size():
		main_mean += main_values[i]
		ref_mean += ref_values[i]
	main_mean /= main_values.size()
	ref_mean /= main_values.size()

	var covariance := 0.0
	var main_variance := 0.0
	var ref_variance := 0.0
	for i in main_values.size():
		var m := main_values[i] - main_mean
		var r := ref_values[i] - ref_mean
		covariance += m * r
		main_variance += m * m
		ref_variance += r * r
	if main_variance <= 0.0 or ref_variance <= 0.0:
		return 0.0
	return covariance / sqrt(main_variance * ref_variance)

func _process(_delta):
	frames += 1
	if frames < 8 or done:
		return
	done = true

	var main_image := get_viewport().get_texture().get_image()
	var ref_image := ref_viewport.get_texture().get_image()
	main_image.save_png(OUT_DIR + "/portal.png")
	ref_image.save_png(OUT_DIR + "/reference.png")

	var best_shift := Vector2i()
	var best_score := -2.0
	for dy in range(-MAX_SHIFT, MAX_SHIFT + 1):
		for dx in range(-MAX_SHIFT, MAX_SHIFT + 1):
			var score := _correlation(main_image, ref_image, Vector2i(dx, dy))
			print("shift %s correlation %.5f" % [Vector2i(dx, dy), score])
			if score > best_score:
				best_score = score
				best_shift = Vector2i(dx, dy)

	print("BEST SHIFT: ", best_shift, " (correlation %.5f)" % best_score)
	print("RESULT: ", "PASS" if best_shift == Vector2i() else "FAIL")
	get_tree().quit(0 if best_shift == Vector2i() else 1)
