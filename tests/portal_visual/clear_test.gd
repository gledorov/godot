extends Node3D

# Clear test: a portal view must not keep the previous frame's content.
#
# A red marker is placed on the virtual camera's center ray. After capturing
# red, the marker is hidden and the same pixel is captured again. If the portal
# render target is not cleared, the old red survives and the second capture
# still reads red (a smear).

const OUT_DIR := "user://clear"

var a: Portal3D
var b: Portal3D
var cam: Camera3D
var marker: MeshInstance3D
var frames := 0
var stage := 0
var first_color := Color()
var failures := 0

func _sphere(color: Color) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var mesh := SphereMesh.new()
	mesh.radius = 0.7
	mesh.height = 1.4
	mi.mesh = mesh
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = color
	mi.material_override = mat
	add_child(mi)
	return mi

func _ready():
	ProjectSettings.set_setting("rendering/portals/max_recursion_depth", 0)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))

	a = Portal3D.new()
	a.name = "A"
	add_child(a)
	b = Portal3D.new()
	b.name = "B"
	b.position = Vector3(10, 0, 0)
	add_child(b)
	a.destination = a.get_path_to(b)
	b.destination = b.get_path_to(a)

	cam = Camera3D.new()
	cam.position = Vector3(0, 0, 4)
	add_child(cam)
	cam.current = true
	cam.look_at(Vector3.ZERO, Vector3.UP)

	marker = _sphere(Color(1, 0, 0))
	marker.position = Vector3(10, 0, -2)

func _center(image: Image) -> Color:
	return image.get_pixel(image.get_width() / 2, image.get_height() / 2)

func _process(_delta):
	frames += 1
	if frames < 8:
		return

	if stage == 0:
		var image := get_viewport().get_texture().get_image()
		first_color = _center(image)
		image.save_png(OUT_DIR + "/before.png")
		print("before marker hidden: ", first_color)
		marker.visible = false
		stage = 1
		frames = 0
	elif stage == 1 && frames > 5:
		var image := get_viewport().get_texture().get_image()
		var second_color := _center(image)
		image.save_png(OUT_DIR + "/after.png")
		print("after marker hidden: ", second_color)
		if first_color.r < 0.5:
			failures += 1
			print("FAIL: marker was not visible in the first capture")
		if second_color.r > 0.3 && second_color.r > second_color.g * 2.0:
			failures += 1
			print("FAIL: stale red remained (clear did not happen)")
		print("FAILURES: %d" % failures)
		get_tree().quit(1 if failures > 0 else 0)
