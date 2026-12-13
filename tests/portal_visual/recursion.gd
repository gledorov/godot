extends Node3D

# Manual GPU test for recursive portal rendering.
#
# A one-way chain A -> B -> C -> D is viewed through A. A red marker sits beyond
# D and a magenta blocker sits just in front of each destination portal. With
# recursion working, the center of A's view resolves to the red marker and all
# blockers are clipped at their level. Without recursion the center is empty.

const OUT_DIR := "user://recursion"
const MAX_DEPTH := 5
const CAPTURES := 5

var portals: Array[Portal3D] = []
var cam: Camera3D
var frames := 0
var captures := 0
var failures := 0
var busy := false

func _sphere(color: Color, radius: float) -> MeshInstance3D:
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
		if arg == "debug=1":
			ProjectSettings.set_setting("rendering/portals/debug_colors", true)
	ProjectSettings.set_setting("rendering/portals/max_recursion_depth", MAX_DEPTH)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))

	var positions := [Vector3(0, 0, 0), Vector3(10, 0, 0), Vector3(20, 0, 0), Vector3(30, 0, 0)]
	for i in positions.size():
		var portal := Portal3D.new()
		portal.position = positions[i]
		add_child(portal)
		portals.append(portal)
	for i in positions.size() - 1:
		portals[i].destination = portals[i].get_path_to(portals[i + 1])
	# The last portal has no destination and must be hidden, not occlude.

	for i in range(1, positions.size()):
		var blocker := _sphere(Color(1, 0, 1), 0.5)
		blocker.position = positions[i] + Vector3(0, 0, 1.0)

	var marker := _sphere(Color(1, 0, 0), 0.7)
	marker.position = positions[3] + Vector3(0, 0, -2.0)

	cam = Camera3D.new()
	add_child(cam)
	cam.current = true

func _classify(image: Image) -> String:
	var color := image.get_pixel(image.get_width() / 2, image.get_height() / 2)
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
	var dist := 2.0 + captures
	cam.position = Vector3(0, 0, dist)
	cam.look_at(Vector3.ZERO, Vector3.UP)

	await RenderingServer.frame_post_draw
	var image := get_viewport().get_texture().get_image()
	var kind := _classify(image)
	if kind != "red":
		failures += 1
	print("%03d portal=%s dist=%.2f" % [captures, kind, dist])
	image.save_png("%s/frame_%03d.png" % [OUT_DIR, captures])
	captures += 1
	busy = false
