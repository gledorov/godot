/**************************************************************************/
/*  portal_physics_3d.cpp                                                 */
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

#include "portal_physics_3d.h"

#include "scene/3d/portal_3d.h"

#include "core/object/class_db.h"
#include "scene/3d/physics/area_3d.h"
#include "scene/3d/physics/character_body_3d.h"
#include "scene/3d/physics/collision_shape_3d.h"
#include "scene/3d/physics/rigid_body_3d.h"
#include "scene/resources/3d/box_shape_3d.h"
#include "servers/physics_3d/physics_server_3d.h"

void PortalPhysics3D::_resolve_portal() {
	portal = nullptr;
	portal_id = ObjectID();
	if (!portal_path.is_empty()) {
		portal = Object::cast_to<Portal3D>(get_node_or_null(portal_path));
	}
	if (!portal) {
		// The common setup is Portal3D -> PortalPhysics3D, so fall back to the
		// parent when no explicit path is configured.
		portal = Object::cast_to<Portal3D>(get_parent());
	}
	if (portal) {
		portal_id = portal->get_instance_id();
	}
}

void PortalPhysics3D::_update_detector() {
	if (!portal) {
		return;
	}

	detector->set_global_transform(portal->get_global_transform());

	const Vector2 portal_size = portal->get_size();
	// The sensor is a slab centered on the portal plane. It is deep along the
	// normal so a fast body cannot jump over it between two physics ticks;
	// crossing detection still happens exactly at the portal plane.
	const real_t depth = MAX(0.5f, detection_depth);
	const Vector3 target_size(portal_size.x, portal_size.y, depth * 2.0f);
	if (!detector_shape->get_size().is_equal_approx(target_size)) {
		detector_shape->set_size(target_size);
	}
}

void PortalPhysics3D::_process_crossings(real_t p_delta) {
	if (!enabled) {
		return;
	}
	if (!portal || ObjectDB::get_instance(portal_id) == nullptr) {
		_resolve_portal();
	}
	if (!portal) {
		return;
	}

	_update_detector();

	HashSet<ObjectID> active_travelers;

	// Bodies: track them every tick, and when the portal reports a crossing,
	// move the body and rotate its velocities by the same mapping.
	const TypedArray<Node3D> overlapping_bodies = detector->get_overlapping_bodies();
	for (int i = 0; i < overlapping_bodies.size(); i++) {
		PhysicsBody3D *body = Object::cast_to<PhysicsBody3D>(overlapping_bodies[i]);
		if (!body) {
			continue;
		}
		if (PhysicsServer3D::get_singleton()->body_get_mode(body->get_rid()) == PS3DE::BODY_MODE_STATIC) {
			continue;
		}

		const ObjectID body_id = body->get_instance_id();
		active_travelers.insert(body_id);

		if (!portal->has_traveler(body_id)) {
			// First tick in the slab: extrapolate backwards from the velocity so
			// a body that entered and crossed in the same tick is still caught.
			Transform3D estimated_previous = body->get_global_transform();
			estimated_previous.origin -= body->get_linear_velocity() * p_delta;
			Transform3D ignored_transform;
			Transform3D ignored_mapping;
			portal->track_traveler(body_id, estimated_previous, 0.0f, ignored_transform, ignored_mapping);
		}

		Transform3D mapped_transform;
		Transform3D mapping;
		if (!portal->track_traveler(body_id, body->get_global_transform(), p_delta, mapped_transform, mapping)) {
			continue;
		}

		body->set_global_transform(mapped_transform);
		if (RigidBody3D *rigid_body = Object::cast_to<RigidBody3D>(body)) {
			rigid_body->set_linear_velocity(mapping.basis.xform(rigid_body->get_linear_velocity()));
			rigid_body->set_angular_velocity(mapping.basis.xform(rigid_body->get_angular_velocity()));
		} else if (CharacterBody3D *character_body = Object::cast_to<CharacterBody3D>(body)) {
			character_body->set_velocity(mapping.basis.xform(character_body->get_velocity()));
		}
		body->reset_physics_interpolation();
	}

	// Areas move through portals too (for example a moving damage volume or a
	// grab area attached to a traveling object).
	const TypedArray<Area3D> overlapping_areas = detector->get_overlapping_areas();
	for (int i = 0; i < overlapping_areas.size(); i++) {
		Area3D *area = Object::cast_to<Area3D>(overlapping_areas[i]);
		if (!area) {
			continue;
		}

		const ObjectID area_id = area->get_instance_id();
		active_travelers.insert(area_id);

		Transform3D mapped_transform;
		Transform3D mapping;
		if (!portal->track_traveler(area_id, area->get_global_transform(), p_delta, mapped_transform, mapping)) {
			continue;
		}

		area->set_global_transform(mapped_transform);
		area->reset_physics_interpolation();
	}

	portal->prune_travelers(active_travelers);
}

void PortalPhysics3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_resolve_portal();
			set_physics_process(true);
		} break;
		case NOTIFICATION_EXIT_TREE: {
			set_physics_process(false);
			if (portal && ObjectDB::get_instance(portal_id) != nullptr) {
				portal->clear_travelers();
			}
			portal = nullptr;
			portal_id = ObjectID();
		} break;
		case NOTIFICATION_PHYSICS_PROCESS: {
			_process_crossings(get_physics_process_delta_time());
		} break;
	}
	Node3D::_notification(p_what);
}

void PortalPhysics3D::set_portal_path(const NodePath &p_path) {
	if (portal_path == p_path) {
		return;
	}
	portal_path = p_path;
	if (is_inside_tree()) {
		_resolve_portal();
	}
}

NodePath PortalPhysics3D::get_portal_path() const {
	return portal_path;
}

void PortalPhysics3D::set_collision_mask(uint32_t p_mask) {
	if (collision_mask == p_mask) {
		return;
	}
	collision_mask = p_mask;
	if (detector) {
		detector->set_collision_mask(p_mask);
	}
}

uint32_t PortalPhysics3D::get_collision_mask() const {
	return collision_mask;
}

void PortalPhysics3D::set_enabled(bool p_enabled) {
	enabled = p_enabled;
}

bool PortalPhysics3D::is_enabled() const {
	return enabled;
}

void PortalPhysics3D::set_detection_depth(real_t p_depth) {
	p_depth = MAX(0.5f, p_depth);
	if (Math::is_equal_approx(detection_depth, p_depth)) {
		return;
	}
	detection_depth = p_depth;
}

real_t PortalPhysics3D::get_detection_depth() const {
	return detection_depth;
}

void PortalPhysics3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_portal_path", "portal_path"), &PortalPhysics3D::set_portal_path);
	ClassDB::bind_method(D_METHOD("get_portal_path"), &PortalPhysics3D::get_portal_path);
	ClassDB::bind_method(D_METHOD("set_collision_mask", "collision_mask"), &PortalPhysics3D::set_collision_mask);
	ClassDB::bind_method(D_METHOD("get_collision_mask"), &PortalPhysics3D::get_collision_mask);
	ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &PortalPhysics3D::set_enabled);
	ClassDB::bind_method(D_METHOD("is_enabled"), &PortalPhysics3D::is_enabled);
	ClassDB::bind_method(D_METHOD("set_detection_depth", "depth"), &PortalPhysics3D::set_detection_depth);
	ClassDB::bind_method(D_METHOD("get_detection_depth"), &PortalPhysics3D::get_detection_depth);

	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "portal_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Portal3D"), "set_portal_path", "get_portal_path");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collision_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_collision_mask", "get_collision_mask");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "detection_depth", PROPERTY_HINT_RANGE, "0.5,1024,0.1,or_greater"), "set_detection_depth", "get_detection_depth");
}

PortalPhysics3D::PortalPhysics3D() {
	detector = memnew(Area3D);
	detector->set_collision_layer(0);
	detector->set_collision_mask(collision_mask);
	detector->set_monitoring(true);
	detector->set_monitorable(false);
	add_child(detector, false, INTERNAL_MODE_BACK);

	detector_shape.instantiate();
	detector_shape_node = memnew(CollisionShape3D);
	detector_shape_node->set_shape(detector_shape);
	detector->add_child(detector_shape_node, false, INTERNAL_MODE_BACK);
}
