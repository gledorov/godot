/**************************************************************************/
/*  portal_3d.cpp                                                         */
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

#include "portal_3d.h"

#include "portal_physics_3d.h"

#include "core/config/project_settings.h"
#include "core/math/math_funcs.h"
#include "core/object/class_db.h"
#include "scene/resources/3d/primitive_meshes.h"
#include "scene/resources/3d/world_3d.h"
#include "scene/resources/shader.h"
#include "servers/physics_3d/portal_direct_space_state_3d.h"
#include "servers/rendering/rendering_server.h"

// The portal surface samples the view that the renderer produced for this
// portal. Both eye textures are bound; in multiview each eye picks its own.
// Three variants are generated so the compositing mode can be switched at
// runtime: opaque (default), transparent (drawn after screen-space effects),
// and depth-cleared (writes far depth so SSAO/SSIL/SDFGI skip the quad).
static String _portal_shader_code(bool p_transparent, bool p_clear_depth, bool p_nearest) {
	String code;
	code += "shader_type spatial;\n";
	code += "render_mode unshaded, cull_disabled, depth_draw_always, shadows_disabled";
	if (p_transparent) {
		code += ", blend_mix";
	}
	code += ";\n\n";
	code += p_nearest ? "uniform sampler2D portal_view_0 : filter_nearest, repeat_disable;\n" : "uniform sampler2D portal_view_0 : filter_linear, repeat_disable;\n";
	code += p_nearest ? "uniform sampler2D portal_view_1 : filter_nearest, repeat_disable;\n" : "uniform sampler2D portal_view_1 : filter_linear, repeat_disable;\n";
	code += "uniform vec4 portal_rect_0 = vec4(0.0, 0.0, 1.0, 1.0);\n";
	code += "uniform vec4 portal_rect_1 = vec4(0.0, 0.0, 1.0, 1.0);\n";
	code += "uniform bool portal_view_enabled = true;\n";
	code += "uniform bool portal_view_fallback = false;\n";
	code += "uniform vec3 portal_fallback_color = vec3(0.0);\n";
	code += "uniform int portal_debug_mode = 0;\n";
	code += "uniform int portal_debug_ring = 0;\n";
	code += "uniform vec3 portal_debug_color = vec3(1.0);\n\n";
	code += "void fragment() {\n";
	code += "\tif (portal_view_fallback) {\n";
	code += "\t\t// End of the recursive tunnel: a deliberate dark surface instead of\n";
	code += "\t\t// a hole that would show the clear color.\n";
	code += "\t\tALBEDO = portal_fallback_color;\n";
	code += "\t} else if (!portal_view_enabled) {\n";
	code += "\t\tdiscard;\n";
	code += "\t} else {\n";
	code += "\t\tvec2 screen_uv = SCREEN_UV;\n";
	code += "\t\tvec4 portal_rect = (IS_MULTIVIEW && VIEW_INDEX == VIEW_RIGHT) ? portal_rect_1 : portal_rect_0;\n";
	code += "\t\tvec2 portal_uv = clamp((screen_uv - portal_rect.xy) / portal_rect.zw, vec2(0.0), vec2(1.0));\n";
	code += "\t\tvec3 view_color = texture(portal_view_0, portal_uv).rgb;\n";
	code += "\t\tif (IS_MULTIVIEW && VIEW_INDEX == VIEW_RIGHT) {\n";
	code += "\t\t\tview_color = texture(portal_view_1, portal_uv).rgb;\n";
	code += "\t\t}\n";
	code += "\t\t// Debug mode paints one ring per recursion layer at a depth-dependent\n";
	code += "\t\t// radius, so aligned nested portals remain distinguishable.\n";
	code += "\t\tfloat ring_radius = 0.15 + 0.06 * float(portal_debug_ring);\n";
	code += "\t\tbool debug_ring = portal_debug_mode == 1 && abs(length(UV - vec2(0.5)) - ring_radius) < 0.012;\n";
	code += "\t\tALBEDO = debug_ring ? portal_debug_color : view_color;\n";
	code += "\t}\n";
	if (p_clear_depth) {
		code += "\t// The view already contains the scene behind the quad, so keep the\n";
		code += "\t// screen-space effects from processing it again.\n";
		code += "\tDEPTH = 0.0;\n";
		code += "\tNORMAL = vec3(0.0);\n";
	}
	code += "}\n";
	return code;
}

// A crossing is only a portal crossing when the segment between the two
// tracked positions intersects the portal plane inside the aperture rectangle.
static bool _crossing_is_inside_aperture(const Transform3D &p_portal_inverse, const Vector2 &p_size, const Transform3D &p_previous_transform, const Transform3D &p_current_transform) {
	const Vector3 previous_local_position = p_portal_inverse.xform(p_previous_transform.origin);
	const Vector3 local_position = p_portal_inverse.xform(p_current_transform.origin);
	const bool crossed_plane = (previous_local_position.z >= 0.0 && local_position.z < 0.0) || (previous_local_position.z <= 0.0 && local_position.z > 0.0);
	if (!crossed_plane) {
		return false;
	}

	const real_t denominator = previous_local_position.z - local_position.z;
	if (Math::is_zero_approx(denominator)) {
		return false;
	}
	const real_t crossing_fraction = previous_local_position.z / denominator;
	const Vector3 crossing_position = previous_local_position.lerp(local_position, crossing_fraction);
	return Math::abs(crossing_position.x) <= p_size.x * 0.5f && Math::abs(crossing_position.y) <= p_size.y * 0.5f;
}

Portal3D *Portal3D::_get_destination_portal() const {
	if (destination.is_empty()) {
		return nullptr;
	}
	return Object::cast_to<Portal3D>(get_node_or_null(destination));
}

int Portal3D::_get_composite_mode() const {
	return CLAMP((int)ProjectSettings::get_singleton()->get_setting("rendering/portals/composite_mode", 0), 0, 2);
}

real_t Portal3D::_get_resolution_scale() const {
	return CLAMP((real_t)ProjectSettings::get_singleton()->get_setting("rendering/portals/resolution_scale", 1.0), 0.125, 1.0);
}

Ref<Shader> Portal3D::_get_active_portal_shader() const {
	// At scale 1 the portal target matches the screen rectangle 1:1, so nearest
	// avoids the half-texel blur of bilinear. Lower scales need linear.
	const bool nearest = _get_resolution_scale() >= 1.0;
	return portal_shaders[_get_composite_mode()][nearest ? 1 : 0];
}

void Portal3D::_update_portal_registration() {
	if (!is_inside_tree() || !portal_instance.is_valid()) {
		return;
	}
	const int composite_mode = _get_composite_mode();
	const bool nearest = _get_resolution_scale() >= 1.0;
	Ref<Shader> shader = portal_shaders[composite_mode][nearest ? 1 : 0];
	if (shader.is_null()) {
		return;
	}
	registered_composite_mode = composite_mode;
	registered_nearest = nearest;

	Portal3D *destination_portal = _get_destination_portal();
	RID target;
	if (destination_portal && destination_portal != this) {
		target = destination_portal->portal_instance;
	}
	RS::get_singleton()->instance_geometry_set_portal(portal_instance, target, shader->get_rid());
}

void Portal3D::_update_portal_query() {
	if (!is_inside_tree()) {
		return;
	}

	Ref<World3D> world = get_world_3d();
	Portal3D *destination_portal = _get_destination_portal();
	if (world.is_null() || !destination_portal || destination_portal == this) {
		if (registered_space.is_valid()) {
			PortalDirectSpaceState3D::unregister_portal(registered_space, get_instance_id());
			registered_space = RID();
		}
		return;
	}

	const RID space = world->get_space();
	PortalDirectSpaceState3D::PortalData portal_data;
	portal_data.id = get_instance_id();
	portal_data.destination_id = destination_portal->get_instance_id();
	portal_data.transform = get_global_transform();
	portal_data.mapping = get_portal_mapping();
	portal_data.size = size;

	if (registered_space.is_valid() && registered_space != space) {
		PortalDirectSpaceState3D::unregister_portal(registered_space, portal_data.id);
		registered_space = RID();
	}
	if (registered_space.is_valid()) {
		PortalDirectSpaceState3D::update_portal(space, portal_data);
	} else {
		PortalDirectSpaceState3D::register_portal(space, portal_data);
		registered_space = space;
	}
}

void Portal3D::_sync_destination_size() {
	Portal3D *destination_portal = _get_destination_portal();
	if (destination_portal && destination_portal != this && destination_portal->size != size) {
		destination_portal->set_size(size);
	}
}

void Portal3D::_ensure_physics_mediator() {
	if (!physics_enabled) {
		if (internal_physics) {
			internal_physics->set_enabled(false);
		}
		return;
	}
	if (!internal_physics && is_inside_tree()) {
		internal_physics = memnew(PortalPhysics3D);
		internal_physics->set_collision_mask(collision_mask);
		add_child(internal_physics, false, INTERNAL_MODE_BACK);
	}
	if (internal_physics) {
		internal_physics->set_enabled(true);
	}
}

void Portal3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			set_physics_process(true);
		} break;
		case NOTIFICATION_ENTER_WORLD: {
			RS::get_singleton()->instance_set_scenario(portal_instance, get_world_3d()->get_scenario());
			RS::get_singleton()->instance_set_transform(portal_instance, get_global_transform());
			RS::get_singleton()->instance_set_visible(portal_instance, is_visible_in_tree());
		} break;
		case NOTIFICATION_EXIT_WORLD: {
			RS::get_singleton()->instance_set_scenario(portal_instance, RID());
		} break;
		case NOTIFICATION_READY: {
			_sync_destination_size();
			_update_portal_registration();
			_update_portal_query();
			_ensure_physics_mediator();
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED: {
			RS::get_singleton()->instance_set_transform(portal_instance, get_global_transform());
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED: {
			// Portal3D is a Node3D with its own visible property, but the quad is
			// a manually managed RenderingServer instance, so it has to be
			// forwarded explicitly.
			RS::get_singleton()->instance_set_visible(portal_instance, is_visible_in_tree());
		} break;
		case NOTIFICATION_EXIT_TREE: {
			set_physics_process(false);
			clear_travelers();
			if (registered_space.is_valid()) {
				PortalDirectSpaceState3D::unregister_portal(registered_space, get_instance_id());
				registered_space = RID();
			}
			Ref<Shader> shader = _get_active_portal_shader();
			if (shader.is_valid() && portal_instance.is_valid()) {
				RS::get_singleton()->instance_geometry_set_portal(portal_instance, RID(), shader->get_rid());
			}
		} break;
		case NOTIFICATION_PHYSICS_PROCESS: {
			// Portal transforms can change every physics tick; queries need the
			// current mapping, not the one from when the portal was created.
			_update_portal_query();
			if (_get_composite_mode() != registered_composite_mode || (_get_resolution_scale() >= 1.0) != registered_nearest) {
				_update_portal_registration();
			}
		} break;
	}
	Node3D::_notification(p_what);
}

void Portal3D::set_destination(const NodePath &p_destination) {
	if (destination == p_destination) {
		return;
	}

	destination = p_destination;
	_update_portal_registration();
	_sync_destination_size();
	_update_portal_query();
	update_configuration_warnings();
}

NodePath Portal3D::get_destination() const {
	return destination;
}

void Portal3D::set_size(const Vector2 &p_size) {
	ERR_FAIL_COND_MSG(p_size.x <= 0.0f || p_size.y <= 0.0f, "Portal size components must be greater than zero.");
	if (size.is_equal_approx(p_size)) {
		return;
	}

	size = p_size;
	if (portal_mesh.is_valid()) {
		portal_mesh->set_size(size);
	}
	_sync_destination_size();
}

Vector2 Portal3D::get_size() const {
	return size;
}

Transform3D Portal3D::get_portal_mapping() const {
	Portal3D *destination_portal = _get_destination_portal();
	if (!destination_portal || destination_portal == this) {
		return Transform3D();
	}

	// The portal identifies its local frame directly with the destination
	// frame: a traveler entering from -Z leaves through +Z with the same
	// direction, exactly like walking through a doorway. With coincident
	// transforms the mapping is therefore identity, not a 180 degree turn.
	return destination_portal->get_global_transform() * get_global_transform().affine_inverse();
}

bool Portal3D::track_traveler(ObjectID p_id, const Transform3D &p_transform, real_t p_delta, Transform3D &r_mapped_transform, Transform3D &r_mapping) {
	Portal3D *destination_portal = _get_destination_portal();
	if (!destination_portal || destination_portal == this) {
		return false;
	}

	TravelerState *state = travelers.getptr(p_id);
	if (!state) {
		TravelerState new_state;
		new_state.last_transform = p_transform;
		travelers.insert(p_id, new_state);
		return false;
	}

	if (state->cooldown > 0.0f) {
		state->cooldown = MAX(0.0f, state->cooldown - p_delta);
	}

	const Transform3D previous_transform = state->last_transform;
	state->last_transform = p_transform;

	if (state->cooldown > 0.0f) {
		return false;
	}
	if (!_crossing_is_inside_aperture(get_global_transform().affine_inverse(), size, previous_transform, p_transform)) {
		return false;
	}

	r_mapping = get_portal_mapping();
	r_mapped_transform = r_mapping * p_transform;

	// Remember the exit pose, not the entry pose, so a body that remains in
	// the detector volume can't be teleported again on the next physics tick.
	state->last_transform = r_mapped_transform;
	state->cooldown = 0.2f;
	return true;
}

void Portal3D::untrack_traveler(ObjectID p_id) {
	travelers.erase(p_id);
}

void Portal3D::prune_travelers(const HashSet<ObjectID> &p_active_travelers) {
	Vector<ObjectID> stale;
	for (const KeyValue<ObjectID, TravelerState> &E : travelers) {
		if (!p_active_travelers.has(E.key)) {
			stale.push_back(E.key);
		}
	}
	for (ObjectID id : stale) {
		travelers.erase(id);
	}
}

void Portal3D::clear_travelers() {
	travelers.clear();
}

bool Portal3D::has_traveler(ObjectID p_id) const {
	return travelers.has(p_id);
}

int Portal3D::get_traveler_count() const {
	return travelers.size();
}

void Portal3D::set_physics_enabled(bool p_enabled) {
	if (physics_enabled == p_enabled) {
		return;
	}
	physics_enabled = p_enabled;
	_ensure_physics_mediator();
}

bool Portal3D::is_physics_enabled() const {
	return physics_enabled;
}

void Portal3D::set_collision_mask(uint32_t p_mask) {
	if (collision_mask == p_mask) {
		return;
	}
	collision_mask = p_mask;
	if (internal_physics) {
		internal_physics->set_collision_mask(p_mask);
	}
}

uint32_t Portal3D::get_collision_mask() const {
	return collision_mask;
}

bool Portal3D::get_crossing_transform(const Transform3D &p_previous_transform, const Transform3D &p_current_transform, Transform3D &r_transform) const {
	if (!_crossing_is_inside_aperture(get_global_transform().affine_inverse(), size, p_previous_transform, p_current_transform)) {
		return false;
	}

	const Transform3D mapping = get_portal_mapping();
	if (mapping == Transform3D()) {
		return false;
	}
	r_transform = mapping * p_current_transform;
	return true;
}

PackedStringArray Portal3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (destination.is_empty()) {
		warnings.push_back("A destination Portal3D must be set for this portal to render a view.");
	} else if (get_node_or_null(destination) == nullptr) {
		warnings.push_back("The destination path does not resolve to a node.");
	} else if (_get_destination_portal() == this) {
		warnings.push_back("A portal cannot be its own destination.");
	}
	return warnings;
}

void Portal3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_destination", "destination"), &Portal3D::set_destination);
	ClassDB::bind_method(D_METHOD("get_destination"), &Portal3D::get_destination);
	ClassDB::bind_method(D_METHOD("set_size", "size"), &Portal3D::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &Portal3D::get_size);
	ClassDB::bind_method(D_METHOD("get_traveler_count"), &Portal3D::get_traveler_count);
	ClassDB::bind_method(D_METHOD("has_traveler", "id"), &Portal3D::has_traveler);
	ClassDB::bind_method(D_METHOD("set_physics_enabled", "enabled"), &Portal3D::set_physics_enabled);
	ClassDB::bind_method(D_METHOD("is_physics_enabled"), &Portal3D::is_physics_enabled);
	ClassDB::bind_method(D_METHOD("set_collision_mask", "mask"), &Portal3D::set_collision_mask);
	ClassDB::bind_method(D_METHOD("get_collision_mask"), &Portal3D::get_collision_mask);

	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "destination", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Portal3D"), "set_destination", "get_destination");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "size", PROPERTY_HINT_LINK), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "physics_enabled"), "set_physics_enabled", "is_physics_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collision_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_collision_mask", "get_collision_mask");
}

Portal3D::Portal3D() {
	portal_mesh.instantiate();
	portal_mesh->set_size(size);

	for (int mode = 0; mode < 3; mode++) {
		for (int filter = 0; filter < 2; filter++) {
			portal_shaders[mode][filter].instantiate();
			portal_shaders[mode][filter]->set_code(_portal_shader_code(mode == 1, mode == 2, filter == 1));
		}
	}

	portal_instance = RS::get_singleton()->instance_create();
	RS::get_singleton()->instance_set_base(portal_instance, portal_mesh->get_rid());
	RS::get_singleton()->instance_attach_object_instance_id(portal_instance, get_instance_id());

	set_notify_transform(true);
}

Portal3D::~Portal3D() {
	if (portal_instance.is_valid() && RS::get_singleton()) {
		RS::get_singleton()->free_rid(portal_instance);
	}
}
