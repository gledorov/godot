/**************************************************************************/
/*  portal_3d.h                                                           */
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
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,    */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "scene/3d/node_3d.h"

class PortalPhysics3D;
class QuadMesh;
class Shader;

/**
 * Portal3D is the visual and bookkeeping half of a portal pair.
 *
 * It is a plain Node3D that owns a RenderingServer geometry instance, so the
 * visual representation does not force a MeshInstance3D inheritance chain.
 * Physics is delegated to a PortalPhysics3D mediator (created automatically by
 * default), which keeps the two concerns separate while sharing this node's
 * properties.
 */
class Portal3D : public Node3D {
	GDCLASS(Portal3D, Node3D);

public:
	// Per-object state used to detect a crossing exactly once.
	struct TravelerState {
		Transform3D last_transform;
		real_t cooldown = 0.0;
	};

private:
	NodePath destination;
	Vector2 size = Vector2(2.0f, 2.0f);

	RID portal_instance;
	Ref<QuadMesh> portal_mesh;
	// [composite mode][0 = linear, 1 = nearest]
	Ref<Shader> portal_shaders[3][2];
	int registered_composite_mode = -1;
	bool registered_nearest = false;

	HashMap<ObjectID, TravelerState> travelers;
	RID registered_space;

	// Physics is part of the portal by default, but the implementation stays in
	// PortalPhysics3D. Set physics_enabled to false to plug in a custom one.
	bool physics_enabled = true;
	uint32_t collision_mask = 0xFFFFFFFF;
	PortalPhysics3D *internal_physics = nullptr;

	Portal3D *_get_destination_portal() const;
	int _get_composite_mode() const;
	real_t _get_resolution_scale() const;
	Ref<Shader> _get_active_portal_shader() const;
	void _update_portal_registration();
	void _update_portal_query();
	void _sync_destination_size();
	void _ensure_physics_mediator();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_destination(const NodePath &p_destination);
	NodePath get_destination() const;

	void set_size(const Vector2 &p_size);
	Vector2 get_size() const;

	// Maps a point from this portal's frame to the destination portal's frame.
	// The frames are identified directly, doorway-style: entering from -Z
	// leaves through +Z with the same direction, and coincident transforms map
	// to identity.
	Transform3D get_portal_mapping() const;

	// Returns true when the object crossed the aperture between the previous
	// tracked transform and p_transform. r_mapped_transform is the transform
	// after the crossing, r_mapping can be used to rotate velocities.
	bool track_traveler(ObjectID p_id, const Transform3D &p_transform, real_t p_delta, Transform3D &r_mapped_transform, Transform3D &r_mapping);

	void untrack_traveler(ObjectID p_id);
	void prune_travelers(const HashSet<ObjectID> &p_active_travelers);
	void clear_travelers();
	bool has_traveler(ObjectID p_id) const;
	int get_traveler_count() const;

	void set_physics_enabled(bool p_enabled);
	bool is_physics_enabled() const;
	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	// Convenience used by the editor camera and by tests.
	bool get_crossing_transform(const Transform3D &p_previous_transform, const Transform3D &p_current_transform, Transform3D &r_transform) const;

	virtual PackedStringArray get_configuration_warnings() const override;

	Portal3D();
	~Portal3D();
};
