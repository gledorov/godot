extends SceneTree

const SEGMENTS := 50

var frames := 0
var blocker: StaticBody3D
var expected_wall_z := 0.0

func _make_box(pos: Vector3, size: Vector3) -> StaticBody3D:
	var body := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	body.add_child(cs)
	body.position = pos
	root.add_child(body)
	return body

func _cast(from: Vector3, to: Vector3) -> Dictionary:
	return root.world_3d.direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(from, to))

func _initialize():
	var z := 0.0
	for i in SEGMENTS:
		var a := Portal3D.new()
		a.position = Vector3(0, 0, z)
		root.add_child(a)
		var b := Portal3D.new()
		b.position = Vector3(0, 0, z + 10.0)
		root.add_child(b)
		a.destination = a.get_path_to(b)
		b.destination = b.get_path_to(a)

		# Off-axis clutter, so the ray has to wade through a populated broadphase.
		_make_box(Vector3(4.0 + (i % 5), 0, z + 5.0), Vector3(1, 1, 1))
		z += 12.0

	expected_wall_z = z + 8.0
	_make_box(Vector3(0, 0, expected_wall_z), Vector3(6, 6, 0.5))
	blocker = _make_box(Vector3(0, 0, 11.0), Vector3(2, 2, 0.5))
	blocker.collision_layer = 0

func _physics_process(_delta):
	frames += 1
	if frames == 10:
		print("through chain: ", _cast(Vector3(0, 0, -1), Vector3(0, 0, expected_wall_z + 50.0)))
		blocker.collision_layer = 1
	elif frames == 14:
		print("blocked mid-chain: ", _cast(Vector3(0, 0, -1), Vector3(0, 0, expected_wall_z + 50.0)))
		quit()
	return false
