extends Node3D

# The portal quad must follow Node3D.visible even though it is a manually
# managed RenderingServer instance.

var a: Portal3D
var b: Portal3D
var cam: Camera3D
var marker: MeshInstance3D
var frames := 0
var stage := 0
var failures := 0

func _center() -> Color:
	var image := get_viewport().get_texture().get_image()
	return image.get_pixel(image.get_width() / 2, image.get_height() / 2)

func _ready():
	ProjectSettings.set_setting("rendering/portals/max_recursion_depth", 0)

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

	marker = MeshInstance3D.new()
	var mesh := SphereMesh.new()
	mesh.radius = 0.7
	mesh.height = 1.4
	marker.mesh = mesh
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1, 0, 0)
	marker.material_override = mat
	marker.position = Vector3(10, 0, -2)
	add_child(marker)

func _process(_delta):
	frames += 1
	if frames < 8:
		return
	var color := _center()
	match stage:
		0:
			print("visible: ", color)
			if color.r < 0.5:
				failures += 1
				print("FAIL: portal was not rendered")
			a.visible = false
			stage = 1
			frames = 0
		1:
			print("hidden: ", color)
			if color.r > 0.3 and color.r > color.g * 2.0:
				failures += 1
				print("FAIL: portal still rendered while hidden")
			a.visible = true
			stage = 2
			frames = 0
		2:
			print("visible again: ", color)
			if color.r < 0.5:
				failures += 1
				print("FAIL: portal did not come back")
			print("FAILURES: %d" % failures)
			get_tree().quit(1 if failures > 0 else 0)
