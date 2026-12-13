/**************************************************************************/
/*  portal_physics_3d.h                                                   */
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

#pragma once

#include "scene/3d/node_3d.h"

class Area3D;
class BoxShape3D;
class CollisionShape3D;
class Portal3D;

/**
 * PortalPhysics3D is the physics mediator for a Portal3D.
 *
 * The portal node only knows about geometry and travelers. This node owns the
 * sensor volume that notices bodies and areas near the aperture, asks the
 * portal whether a crossing happened, and applies the resulting transform and
 * velocity changes. Keeping this separate means the visual portal stays usable
 * without physics, and the physics policy can be swapped or duplicated.
 */
class PortalPhysics3D : public Node3D {
	GDCLASS(PortalPhysics3D, Node3D);

private:
	NodePath portal_path;
	Portal3D *portal = nullptr;
	ObjectID portal_id;

	Area3D *detector = nullptr;
	CollisionShape3D *detector_shape_node = nullptr;
	Ref<BoxShape3D> detector_shape;

	uint32_t collision_mask = 0xFFFFFFFF;
	bool enabled = true;
	real_t detection_depth = 16.0;

	void _resolve_portal();
	void _update_detector();
	void _process_crossings(real_t p_delta);

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_portal_path(const NodePath &p_path);
	NodePath get_portal_path() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_detection_depth(real_t p_depth);
	real_t get_detection_depth() const;

	PortalPhysics3D();
};
