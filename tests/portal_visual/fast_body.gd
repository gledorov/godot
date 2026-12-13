extends SceneTree

var body: RigidBody3D
var frames := 0

func _initialize():
	var a := Portal3D.new()
	a.name = "A"
	root.add_child(a)
	var b := Portal3D.new()
	b.name = "B"
	b.position = Vector3(5, 0, 0)
	root.add_child(b)
	a.destination = a.get_path_to(b)
	b.destination = b.get_path_to(a)

	body = RigidBody3D.new()
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = Vector3(0.2, 0.2, 0.2)
	cs.shape = shape
	body.add_child(cs)
	body.position = Vector3(0, 0, -2)
	body.linear_velocity = Vector3(0, 0, 500)
	body.gravity_scale = 0.0
	root.add_child(body)

func _physics_process(_delta):
	frames += 1
	if frames == 20:
		print("fast body pos=", body.position, " vel=", body.linear_velocity)
		quit()
	return false
