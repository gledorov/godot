/**************************************************************************/
/*  portal_direct_space_state_3d.cpp                                      */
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

#include "portal_direct_space_state_3d.h"

#include "core/math/math_funcs.h"
#include "core/os/mutex.h"

// Function-local statics avoid initialization order problems between
// translation units.
static HashMap<RID, Vector<PortalDirectSpaceState3D::PortalData>> &_portal_data() {
	static HashMap<RID, Vector<PortalDirectSpaceState3D::PortalData>> data;
	return data;
}

static Mutex &_portal_mutex() {
	static Mutex mutex;
	return mutex;
}

void PortalDirectSpaceState3D::register_portal(RID p_space, const PortalData &p_data) {
	MutexLock lock(_portal_mutex());
	Vector<PortalData> &portals = _portal_data()[p_space];
	for (int i = 0; i < portals.size(); i++) {
		if (portals[i].id == p_data.id) {
			portals.remove_at(i);
			portals.insert(i, p_data);
			return;
		}
	}
	portals.push_back(p_data);
}

void PortalDirectSpaceState3D::update_portal(RID p_space, const PortalData &p_data) {
	MutexLock lock(_portal_mutex());
	Vector<PortalData> &portals = _portal_data()[p_space];
	for (int i = 0; i < portals.size(); i++) {
		if (portals[i].id == p_data.id) {
			portals.remove_at(i);
			portals.insert(i, p_data);
			return;
		}
	}
	portals.push_back(p_data);
}

void PortalDirectSpaceState3D::unregister_portal(RID p_space, ObjectID p_id) {
	MutexLock lock(_portal_mutex());
	HashMap<RID, Vector<PortalData>> &data = _portal_data();
	Vector<PortalData> *portals = data.getptr(p_space);
	if (!portals) {
		return;
	}
	for (int i = 0; i < portals->size(); i++) {
		if ((*portals)[i].id == p_id) {
			portals->remove_at(i);
			break;
		}
	}
	if (portals->is_empty()) {
		data.erase(p_space);
	}
}

PortalDirectSpaceState3D::PortalHit PortalDirectSpaceState3D::_find_portal_hit(const PS3DT::RayParameters &p_parameters, const HashSet<ObjectID> &p_visited) const {
	PortalHit hit;
	const Vector3 segment = p_parameters.to - p_parameters.from;
	real_t best_fraction = 1.0;

	MutexLock lock(_portal_mutex());
	const Vector<PortalData> *portals = _portal_data().getptr(space);
	if (!portals) {
		return hit;
	}

	for (const PortalData &portal : *portals) {
		// A visited portal (either end of the pair) must not be entered again,
		// otherwise two facing portals could bounce a query forever.
		if (p_visited.has(portal.id) || p_visited.has(portal.destination_id)) {
			continue;
		}

		const Transform3D portal_inverse = portal.transform.affine_inverse();
		const Vector3 local_from = portal_inverse.xform(p_parameters.from);
		const Vector3 local_segment = portal_inverse.basis.xform(segment);
		if (Math::abs(local_segment.z) < CMP_EPSILON) {
			continue;
		}

		const real_t fraction = -local_from.z / local_segment.z;
		if (fraction <= CMP_EPSILON || fraction >= best_fraction) {
			continue;
		}

		const Vector3 local_crossing = local_from + local_segment * fraction;
		if (Math::abs(local_crossing.x) > portal.size.x * 0.5f || Math::abs(local_crossing.y) > portal.size.y * 0.5f) {
			continue;
		}

		best_fraction = fraction;
		hit.hit = true;
		hit.id = portal.id;
		hit.destination_id = portal.destination_id;
		hit.position = p_parameters.from + segment * fraction;
		hit.mapping = portal.mapping;
	}

	return hit;
}

bool PortalDirectSpaceState3D::intersect_ray(const PS3DT::RayParameters &p_parameters, PS3DT::RayResult &r_result) {
	PS3DT::RayParameters parameters = p_parameters;
	HashSet<ObjectID> visited;

	// Each iteration consumes one portal. The visited set already bounds this
	// by the number of registered portals; the large cap is only a safety net.
	for (int depth = 0; depth < 1024; depth++) {
		const PortalHit portal_hit = _find_portal_hit(parameters, visited);

		PS3DT::RayParameters segment = parameters;
		if (portal_hit.hit) {
			segment.to = portal_hit.position;
		}

		PS3DT::RayResult result;
		if (base->intersect_ray(segment, result)) {
			r_result = result;
			return true;
		}

		if (!portal_hit.hit) {
			return false;
		}

		visited.insert(portal_hit.id);
		if (portal_hit.destination_id.is_valid()) {
			visited.insert(portal_hit.destination_id);
		}

		const Vector3 remaining = parameters.to - portal_hit.position;
		if (remaining.length_squared() < CMP_EPSILON) {
			return false;
		}
		parameters.from = portal_hit.mapping.xform(portal_hit.position);
		parameters.to = parameters.from + portal_hit.mapping.basis.xform(remaining);
	}

	return false;
}

int PortalDirectSpaceState3D::intersect_point(const PS3DT::PointParameters &p_parameters, PS3DT::ShapeResult *r_results, int p_result_max) {
	return base->intersect_point(p_parameters, r_results, p_result_max);
}

int PortalDirectSpaceState3D::intersect_shape(const PS3DT::ShapeParameters &p_parameters, PS3DT::ShapeResult *r_results, int p_result_max) {
	return base->intersect_shape(p_parameters, r_results, p_result_max);
}

bool PortalDirectSpaceState3D::cast_motion(const PS3DT::ShapeParameters &p_parameters, real_t &p_closest_safe, real_t &p_closest_unsafe, PS3DT::ShapeRestInfo *r_info) {
	return base->cast_motion(p_parameters, p_closest_safe, p_closest_unsafe, r_info);
}

bool PortalDirectSpaceState3D::collide_shape(const PS3DT::ShapeParameters &p_parameters, Vector3 *r_results, int p_result_max, int &r_result_count) {
	return base->collide_shape(p_parameters, r_results, p_result_max, r_result_count);
}

bool PortalDirectSpaceState3D::rest_info(const PS3DT::ShapeParameters &p_parameters, PS3DT::ShapeRestInfo *r_info) {
	return base->rest_info(p_parameters, r_info);
}

Vector3 PortalDirectSpaceState3D::get_closest_point_to_object_volume(RID p_object, const Vector3 p_point) const {
	return base->get_closest_point_to_object_volume(p_object, p_point);
}

PortalDirectSpaceState3D::PortalDirectSpaceState3D(PhysicsDirectSpaceState3D *p_base, RID p_space) :
		base(p_base), space(p_space) {
}
