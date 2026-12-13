/**************************************************************************/
/*  portal_direct_space_state_3d.h                                        */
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

#include "servers/physics_3d/direct_states/physics_direct_space_state_3d.h"

/**
 * Decorates a solver's direct space state with portal continuation.
 *
 * Portals are registered per space as pure geometry (a quad and a mapping),
 * so they never participate in the physics broadphase and never block normal
 * movement. Queries that would cross the quad are split at the aperture and
 * continued in the linked space.
 */
class PortalDirectSpaceState3D : public PhysicsDirectSpaceState3D {
public:
	struct PortalData {
		ObjectID id;
		ObjectID destination_id;
		Transform3D transform;
		Transform3D mapping;
		Vector2 size;
	};

	static void register_portal(RID p_space, const PortalData &p_data);
	static void update_portal(RID p_space, const PortalData &p_data);
	static void unregister_portal(RID p_space, ObjectID p_id);

private:
	PhysicsDirectSpaceState3D *base = nullptr;
	RID space;

	struct PortalHit {
		bool hit = false;
		ObjectID id;
		ObjectID destination_id;
		Vector3 position;
		Transform3D mapping;
	};

	PortalHit _find_portal_hit(const PS3DT::RayParameters &p_parameters, const HashSet<ObjectID> &p_visited) const;

public:
	virtual bool intersect_ray(const PS3DT::RayParameters &p_parameters, PS3DT::RayResult &r_result) override;
	virtual int intersect_point(const PS3DT::PointParameters &p_parameters, PS3DT::ShapeResult *r_results, int p_result_max) override;
	virtual int intersect_shape(const PS3DT::ShapeParameters &p_parameters, PS3DT::ShapeResult *r_results, int p_result_max) override;
	virtual bool cast_motion(const PS3DT::ShapeParameters &p_parameters, real_t &p_closest_safe, real_t &p_closest_unsafe, PS3DT::ShapeRestInfo *r_info = nullptr) override;
	virtual bool collide_shape(const PS3DT::ShapeParameters &p_parameters, Vector3 *r_results, int p_result_max, int &r_result_count) override;
	virtual bool rest_info(const PS3DT::ShapeParameters &p_parameters, PS3DT::ShapeRestInfo *r_info) override;
	virtual Vector3 get_closest_point_to_object_volume(RID p_object, const Vector3 p_point) const override;

	PortalDirectSpaceState3D(PhysicsDirectSpaceState3D *p_base, RID p_space);
};
