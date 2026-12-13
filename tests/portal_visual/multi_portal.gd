extends Node3D

# Manual GPU test with several portal pairs in the same world.
#
# Four source portals are visible at once, each linked to its own destination
# far away. Every destination has a uniquely colored marker beyond it and a
# magenta blocker in front of it. The test samples the screen-space center of
# each source portal: it must match that pair's marker color. Grey means an
# empty view, magenta means the blocker leaked or materials got mixed up.
#
# Run with `-- taa=1` to exercise temporal anti-aliasing.

const PAIRS := 4
const CAPTURES := 24
const OUT_DIR := "user://multi"
const MARKER_COLORS := [Color(1, 0, 0), Color(0, 1, 0), Color(0, 0, 1), Color(1, 1, 0)]
const MARKER_NAMES := ["red", "green", "blue", "yellow"]

var sources: Array[Portal3D] = []
var destinations: Array[Portal3D] = []
var markers: Array[MeshInstance3D] = []
var blockers: Array[MeshInstance3D] = []
var cam: Camera3D
var rng := RandomNumberGenerator.new()
var frames := 0
var captures := 0
var failures := 0
var busy := false
var use_taa := false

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
		if arg == "taa=1":
			use_taa = true
	get_viewport().use_taa = use_taa
	ProjectSettings.set_setting("rendering/portals/max_recursion_depth", 0)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))
	rng.seed = 1234567

	for i in PAIRS:
		var source := Portal3D.new()
		source.position = Vector3((i - (PAIRS - 1) * 0.5) * 3.0, 0, 0)
		add_child(source)
		sources.append(source)

		var destination := Portal3D.new()
		destination.position = source.position + Vector3(0, 0, -50)
		add_child(destination)
		destinations.append(destination)

		source.destination = source.get_path_to(destination)
		destination.destination = destination.get_path_to(source)

		markers.append(_unshaded_sphere(MARKER_COLORS[i], 1.5))
		blockers.append(_unshaded_sphere(Color(1, 0, 1), 1.0))

	cam = Camera3D.new()
	add_child(cam)
	cam.current = true

func _nearest_name(color: Color) -> String:
	var names := ["red", "green", "blue", "yellow", "magenta", "grey"]
	var values := [Color(1, 0, 0), Color(0, 1, 0), Color(0, 0, 1), Color(1, 1, 0), Color(1, 0, 1), Color(76.0 / 255.0, 76.0 / 255.0, 76.0 / 255.0)]
	var best := 0
	var best_distance := INF
	for i in values.size():
		var delta := Vector3(color.r - values[i].r, color.g - values[i].g, color.b - values[i].b)
		if delta.length_squared() < best_distance:
			best_distance = delta.length_squared()
			best = i
	return names[best]

func _process(_delta):
	frames += 1
	if frames < 10 or busy:
		return
	if captures >= CAPTURES:
		print("FAILURES: %d / %d" % [failures, CAPTURES * PAIRS])
		get_tree().quit(1 if failures > 0 else 0)
		return

	busy = true
	var yaw := rng.randf_range(-0.25, 0.25)
	var pitch := rng.randf_range(-0.2, 0.2)
	var dist := rng.randf_range(8.0, 12.0)
	var dir := Vector3(sin(yaw) * cos(pitch), sin(pitch), cos(yaw) * cos(pitch))
	cam.position = Vector3(0, 0, 0) + dir * dist
	cam.look_at(Vector3.ZERO, Vector3.UP)

	# Keep every marker/blocker on its portal's virtual center ray.
	for i in PAIRS:
		var source_position := sources[i].global_position
		var destination_position := destinations[i].global_position
		var virtual_camera := destination_position + (cam.global_position - source_position)
		var center_dir := (destination_position - virtual_camera).normalized()
		markers[i].global_position = destination_position + center_dir * 3.0
		blockers[i].global_position = destination_position - center_dir * 1.5

	await RenderingServer.frame_post_draw
	var image := get_viewport().get_texture().get_image()
	var line := ""
	for i in PAIRS:
		var screen := cam.unproject_position(sources[i].global_position)
		var color := image.get_pixel(clampi(int(screen.x), 0, image.get_width() - 1), clampi(int(screen.y), 0, image.get_height() - 1))
		var kind := _nearest_name(color)
		if kind != MARKER_NAMES[i]:
			failures += 1
		line += "%s:%s " % [MARKER_NAMES[i], kind]
	print("%03d %s" % [captures, line])
	image.save_png("%s/frame_%03d.png" % [OUT_DIR, captures])
	captures += 1
	busy = false
