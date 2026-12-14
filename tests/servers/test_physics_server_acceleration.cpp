/**************************************************************************/
/*  test_physics_server_acceleration.cpp                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_physics_server_acceleration)

#ifndef PHYSICS_3D_DISABLED
#include "scene/3d/physics/rigid_body_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "servers/physics_3d/physics_server_3d.h"
#include "servers/physics_3d/physics_server_3d_constants.h"
#endif // PHYSICS_3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#include "servers/physics_2d/physics_server_2d.h"
#include "servers/physics_2d/physics_server_2d_constants.h"
#endif // PHYSICS_2D_DISABLED

namespace TestPhysicsServerAcceleration {

#ifndef PHYSICS_3D_DISABLED

static void step_3d(PhysicsServer3D *p_server, int p_count = 1) {
	for (int i = 0; i < p_count; i++) {
		p_server->step(1.0 / 60.0);
		p_server->flush_queries();
	}
}

TEST_CASE("[SceneTree][PhysicsServer3D] Static body reports proper acceleration opposite to gravity") {
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);
	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS3DE::BODY_MODE_STATIC);

	Vector3 acceleration;
	for (int i = 0; i < 3; i++) {
		acceleration = server->body_get_acceleration(body);
		step_3d(server);
	}

	CHECK(acceleration.x == doctest::Approx(0.0));
	CHECK(acceleration.y > 0.0);
	CHECK(acceleration.z == doctest::Approx(0.0));

	server->free_rid(body);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer3D] Static body in a gravity area reports the area's gravity") {
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);

	const RID area = server->area_create();
	server->area_set_space(area, space);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY_OVERRIDE_MODE, PS3DE::AREA_SPACE_OVERRIDE_REPLACE);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY, 3.0);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY_VECTOR, Vector3(0, -1, 0));

	const RID area_shape = server->sphere_shape_create();
	server->shape_set_data(area_shape, 10.0);
	server->area_add_shape(area, area_shape);

	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS3DE::BODY_MODE_STATIC);

	Vector3 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration(body);
		step_3d(server);
	}

	CHECK(acceleration.y == doctest::Approx(3.0).epsilon(0.01));

	server->free_rid(body);
	server->free_rid(area_shape);
	server->free_rid(area);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer3D] Point gravity is sampled at the queried position") {
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);

	const RID area = server->area_create();
	server->area_set_space(area, space);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY_OVERRIDE_MODE, PS3DE::AREA_SPACE_OVERRIDE_REPLACE);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY_IS_POINT, true);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY, 100.0);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE, 10.0);
	server->area_set_param(area, PS3DE::AREA_PARAM_GRAVITY_VECTOR, Vector3());

	const RID area_shape = server->sphere_shape_create();
	server->shape_set_data(area_shape, 100.0);
	server->area_add_shape(area, area_shape);

	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS3DE::BODY_MODE_STATIC);

	Vector3 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration_at_position(body, Vector3(10, 0, 0));
		step_3d(server);
	}

	// Point gravity of 100 at unit distance 10 is 100 m/s² at 10 m, pointing toward the center,
	// so the proper acceleration points outward.
	CHECK(acceleration.x == doctest::Approx(100.0).epsilon(0.01));
	CHECK(acceleration.y == doctest::Approx(0.0).epsilon(0.01));
	CHECK(acceleration.z == doctest::Approx(0.0).epsilon(0.01));

	server->free_rid(body);
	server->free_rid(area_shape);
	server->free_rid(area);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer3D] Free-falling body has zero proper acceleration") {
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);
	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS3DE::BODY_MODE_RIGID);
	server->body_set_state(body, PS3DE::BODY_STATE_TRANSFORM, Transform3D(Basis(), Vector3(0, 100, 0)));
	server->body_set_param(body, PS3DE::BODY_PARAM_LINEAR_DAMP_MODE, PS3DE::BODY_DAMP_MODE_REPLACE);
	server->body_set_param(body, PS3DE::BODY_PARAM_LINEAR_DAMP, 0.0);

	Vector3 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration(body);
		step_3d(server);
	}

	CHECK(acceleration.length() < 0.05);

	server->free_rid(body);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer3D] Offset point includes centripetal acceleration") {
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);
	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS3DE::BODY_MODE_RIGID);
	server->body_set_param(body, PS3DE::BODY_PARAM_GRAVITY_SCALE, 0.0);
	server->body_set_param(body, PS3DE::BODY_PARAM_ANGULAR_DAMP_MODE, PS3DE::BODY_DAMP_MODE_REPLACE);
	server->body_set_param(body, PS3DE::BODY_PARAM_ANGULAR_DAMP, 0.0);
	server->body_set_state(body, PS3DE::BODY_STATE_ANGULAR_VELOCITY, Vector3(0, 0, 3));

	Vector3 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration_at_position(body, Vector3(1, 0, 0));
		step_3d(server);
	}

	// The body spins at 3 rad/s, so a point 1 m from the center accelerates at -9 m/s² toward it.
	CHECK(acceleration.x == doctest::Approx(-9.0).epsilon(0.01));
	CHECK(acceleration.y == doctest::Approx(0.0).epsilon(0.01));
	CHECK(acceleration.z == doctest::Approx(0.0).epsilon(0.01));

	server->free_rid(body);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][RigidBody3D] Free-falling node has zero proper acceleration") {
	RigidBody3D *body = memnew(RigidBody3D);
	SceneTree::get_singleton()->get_root()->add_child(body);
	body->set_global_position(Vector3(0, 100, 0));
	body->set_linear_damp_mode(RigidBody3D::DAMP_MODE_REPLACE);
	body->set_linear_damp(0.0);

	Vector3 acceleration;
	for (int i = 0; i < 4; i++) {
		PhysicsServer3D::get_singleton()->step(1.0 / 60.0);
		PhysicsServer3D::get_singleton()->flush_queries();
		acceleration = body->get_acceleration_at_position(body->get_global_position());
	}

	CHECK(acceleration.length() < 0.1);

	body->get_parent()->remove_child(body);
	memdelete(body);
}

#endif // PHYSICS_3D_DISABLED

#ifndef PHYSICS_2D_DISABLED

static void step_2d(PhysicsServer2D *p_server, int p_count = 1) {
	for (int i = 0; i < p_count; i++) {
		p_server->step(1.0 / 60.0);
		p_server->flush_queries();
	}
}

TEST_CASE("[SceneTree][PhysicsServer2D] Static body reports proper acceleration opposite to gravity") {
	PhysicsServer2D *server = PhysicsServer2D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);
	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS2DE::BODY_MODE_STATIC);

	Vector2 acceleration;
	for (int i = 0; i < 3; i++) {
		acceleration = server->body_get_acceleration(body);
		step_2d(server);
	}

	CHECK(acceleration.x == doctest::Approx(0.0));
	// 2D gravity points along +Y, so the proper acceleration of a supported body points up (-Y).
	CHECK(acceleration.y < 0.0);

	server->free_rid(body);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer2D] Static body in a gravity area reports the area's gravity") {
	PhysicsServer2D *server = PhysicsServer2D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);

	const RID area = server->area_create();
	server->area_set_space(area, space);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY_OVERRIDE_MODE, PS2DE::AREA_SPACE_OVERRIDE_REPLACE);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY, 3.0);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY_VECTOR, Vector2(0, -1));

	const RID area_shape = server->circle_shape_create();
	server->shape_set_data(area_shape, 10.0);
	server->area_add_shape(area, area_shape);

	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS2DE::BODY_MODE_STATIC);

	Vector2 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration(body);
		step_2d(server);
	}

	CHECK(acceleration.y == doctest::Approx(3.0).epsilon(0.01));

	server->free_rid(body);
	server->free_rid(area_shape);
	server->free_rid(area);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer2D] Point gravity is sampled at the queried position") {
	PhysicsServer2D *server = PhysicsServer2D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);

	const RID area = server->area_create();
	server->area_set_space(area, space);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY_OVERRIDE_MODE, PS2DE::AREA_SPACE_OVERRIDE_REPLACE);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY_IS_POINT, true);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY, 100.0);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE, 10.0);
	server->area_set_param(area, PS2DE::AREA_PARAM_GRAVITY_VECTOR, Vector2());

	const RID area_shape = server->circle_shape_create();
	server->shape_set_data(area_shape, 100.0);
	server->area_add_shape(area, area_shape);

	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS2DE::BODY_MODE_STATIC);

	Vector2 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration_at_position(body, Vector2(10, 0));
		step_2d(server);
	}

	// Point gravity of 100 at unit distance 10 is 100 m/s² at 10 m, pointing toward the center,
	// so the proper acceleration points outward.
	CHECK(acceleration.x == doctest::Approx(100.0).epsilon(0.01));
	CHECK(acceleration.y == doctest::Approx(0.0).epsilon(0.01));

	server->free_rid(body);
	server->free_rid(area_shape);
	server->free_rid(area);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer2D] Free-falling body has zero proper acceleration") {
	PhysicsServer2D *server = PhysicsServer2D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);
	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS2DE::BODY_MODE_RIGID);
	server->body_set_state(body, PS2DE::BODY_STATE_TRANSFORM, Transform2D(0.0, Vector2(0, 100)));
	server->body_set_param(body, PS2DE::BODY_PARAM_LINEAR_DAMP_MODE, PS2DE::BODY_DAMP_MODE_REPLACE);
	server->body_set_param(body, PS2DE::BODY_PARAM_LINEAR_DAMP, 0.0);

	Vector2 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration(body);
		step_2d(server);
	}

	CHECK(acceleration.length() < 0.5);

	server->free_rid(body);
	server->free_rid(space);
}

TEST_CASE("[SceneTree][PhysicsServer2D] Offset point includes centripetal acceleration") {
	PhysicsServer2D *server = PhysicsServer2D::get_singleton();
	const RID space = server->space_create();
	server->space_set_active(space, true);
	const RID body = server->body_create();
	server->body_set_space(body, space);
	server->body_set_mode(body, PS2DE::BODY_MODE_RIGID);
	server->body_set_param(body, PS2DE::BODY_PARAM_GRAVITY_SCALE, 0.0);
	server->body_set_param(body, PS2DE::BODY_PARAM_ANGULAR_DAMP_MODE, PS2DE::BODY_DAMP_MODE_REPLACE);
	server->body_set_param(body, PS2DE::BODY_PARAM_ANGULAR_DAMP, 0.0);
	server->body_set_state(body, PS2DE::BODY_STATE_ANGULAR_VELOCITY, 3.0);

	Vector2 acceleration;
	for (int i = 0; i < 4; i++) {
		acceleration = server->body_get_acceleration_at_position(body, Vector2(1, 0));
		step_2d(server);
	}

	// The body spins at 3 rad/s, so a point 1 m from the center accelerates at -9 m/s² toward it.
	CHECK(acceleration.x == doctest::Approx(-9.0).epsilon(0.01));
	CHECK(acceleration.y == doctest::Approx(0.0).epsilon(0.01));

	server->free_rid(body);
	server->free_rid(space);
}

#endif // PHYSICS_2D_DISABLED

} // namespace TestPhysicsServerAcceleration
