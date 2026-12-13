# Portal3D design notes

Status: v2 prototype in the working tree. The portal renders a view through its
destination (recursively, up to a depth limit), transports bodies/areas that
cross it, and continues physics ray queries through the aperture. Two-sided
collision duplication and shape/motion query continuation are designed below
but not implemented yet.

## Scene classes

- `Portal3D` (`scene/3d/portal_3d.*`) is a `Node3D`, not a `MeshInstance3D`. It
  owns a RenderingServer geometry instance directly, plus the destination link,
  the portal-to-portal mapping, and the traveler registry.
- `PortalPhysics3D` (`scene/3d/portal_physics_3d.*`) is the physics mediator. It
  owns the sensor volume and applies transforms and velocities. It never decides
  whether a crossing happened; it asks the portal.
- Keeping these separate means a portal can exist without physics, and the
  transport policy can be disabled or replaced without touching rendering.
  `Portal3D` creates the mediator by default (`physics_enabled`), so a scene only
  needs the portal node; setting `physics_enabled = false` allows a custom one.

## Algorithms

### 1. Portal mapping

Given the source portal transform `A` and destination transform `B`, a point `p`
maps to:

```
M = B * A^-1
p' = M * p
```

The frames are identified directly, like a doorway: a traveler entering from
`-Z` leaves through `+Z` with the same direction, and coincident transforms give
the identity mapping. A direction `v` maps with `M.basis * v` (the linear
velocity of a rigid body, for example). An earlier draft rotated 180 degrees
around the portal's up axis (the "enter front, leave front" convention); the
doorway convention above is the one this implementation uses.

### 2. Crossing test

The traveler's previous and current origins are transformed into the portal's
local frame. A crossing happened when the local Z sign changed. The intersection
parameter is:

```
t = z_prev / (z_prev - z_curr)
p_cross = lerp(p_prev, p_curr, t)
```

The crossing counts only when `|p_cross.x| <= size.x / 2` and
`|p_cross.y| <= size.y / 2`. Testing the origin is cheap and works for the
prototype; a production version should test the shape's support points or AABB
corners so a large body cannot straddle the plane with its origin outside the
aperture.

### 3. Traveler bookkeeping

`Portal3D` stores `ObjectID -> { last_transform, cooldown }`. On every tick:

1. A new object is recorded and produces no crossing.
2. The segment from `last_transform` to the current transform is tested.
3. On a crossing, `last_transform` becomes the *exit* pose and a short cooldown
   starts. The exit pose prevents an object that is still inside the sensor from
   crossing back on the next tick; the cooldown covers bodies that are pushed
   back across the plane by contacts.

Objects that stop overlapping the sensor are pruned by `PortalPhysics3D`.

### 4. Physics transport

The mediator keeps an `Area3D` slab centered on the portal plane. The slab is
deep along the portal normal (`detection_depth`, 16 units by default) so a fast
body cannot jump over it between two ticks; the crossing itself is still tested
exactly at the plane. Each physics tick it:

- copies the portal's global transform to the sensor and resizes the slab from
  the portal size;
- collects overlapping bodies and areas, skipping static bodies;
- on the first tick an object is seen, extrapolates its previous transform from
  its velocity, so an object that entered and crossed in the same tick is not
  missed;
- calls `Portal3D::track_traveler()`;
- on a crossing, sets the mapped transform, rotates linear/angular velocity (or
  `CharacterBody3D` velocity) by `M.basis`, and resets physics interpolation.

### 5. Rendering

The renderer hook is `RenderingServer::instance_geometry_set_portal(instance,
target, shader)`. `RendererSceneCull::_render_portal_views()` runs before the
main scene render and, for each visible portal and each view/eye:

1. Builds the virtual camera `M * camera_transform` (same `M` as above).
2. Builds an oblique near plane from the destination portal plane, so geometry
   between the virtual camera and the destination is clipped instead of leaking
   into the view. The implementation is the standard reverse-projection
   near-plane replacement in `_portal_set_oblique_near_plane()`. The result is
   validated (the far side must be visible, the near side must not); when the
   plane is nearly edge-on or the frustum degenerates, the near plane is clamped
   to the portal distance instead.
3. Renders the scene into a per-portal, per-eye render target with the same
   projection as the main camera.
4. Binds the render target textures to the portal material as
   `portal_view_0` / `portal_view_1`.

The portal surface shader samples the result in screen space (`SCREEN_UV`).
Because the virtual camera has the same projection as the main camera, the pixel
under the aperture corresponds to the same pixel in the portal texture.

Portal render targets are created as HDR/linear targets and portal cameras skip
tonemapping (linear tone mapper, identity exposure, no glow/DoF/color
correction). The destination view is therefore stored as linear scene color, and
the main view applies tonemapping, glow and the other screen-space effects
exactly once when the quad is composited. The quad stays opaque so it still
writes depth and occludes geometry behind it.

Portal cameras do not inherit the main view's TAA jitter, and portal render
buffers disable TAA entirely because the virtual camera has no stable history.
Orthogonal views (common in the 3D editor) skip the oblique near-plane
replacement, which only makes sense for a perspective frustum. Portal views are
recursive: a portal seen inside another portal renders its own view first, and
each level has its own render target and per-eye material. Recursion stops at a
depth limit (and a per-frame render budget). One level deep the nested portal is
hidden, which correctly reveals the scene behind it. Deeper in a tunnel a hole
would expose the clear color, so the limit is drawn as a dark fallback surface
instead.

`tests/portal_visual/` is a manual GPU test that looks at a portal from 100
random positions/orientations. A red marker beyond the destination and a magenta
blocker before it make the center pixel a state indicator: red works, magenta
means the blocker leaked, grey means the view was empty.

### 6. Multiview / stereo

`SubViewport::set_view_count()` and `Viewport::set_use_xr()` make multiview a
viewport property. Spatial shaders have `IS_MULTIVIEW`, `VIEW_INDEX`,
`VIEW_MONO_LEFT`, and `VIEW_RIGHT` built-ins. The portal shader therefore picks
`portal_view_1` when `IS_MULTIVIEW && VIEW_INDEX == VIEW_RIGHT`, instead of
requiring a different material per view. The renderer still allocates one render
target per eye, so the cost is two scene renders per visible portal in stereo.
That is the first place to optimize (shared culling, half-rate updates, or a
single multiview render target).

## Physics on both sides (next step)

Three levels of increasing correctness:

1. **Teleport only (implemented).** Objects crossing the aperture are moved.
   Both sides already exist in the same `World3D`, so the object collides
   normally after it arrives. Straddling objects pop, and contacts across the
   plane are one-sided.
2. **Kinematic proxies.** `PortalPhysics3D` creates a duplicate body/area per
   overlapping object at the mapped pose and frees it when the object leaves.
   Other objects collide with the proxy, but forces on the proxy do not feed
   back to the original. Good for visual continuity and area overlaps.
3. **Solver-level pairing.** The broadphase treats the two sides as adjacent, or
   shapes are duplicated onto the same body RID with mapped transforms. The
   latter applies forces to the same body, but the inertia tensor and center of
   mass are not duplicated, so contact torques are wrong. A correct version
   needs portal-aware contact generation in each solver (`godot_physics_3d`,
   `jolt_physics`).

The mediator is the right place to own option 2/3 state, while `Portal3D` keeps
the traveler list and the mapping.

## Ray and shape queries

`World3D::get_direct_space_state()` now returns a
`PortalDirectSpaceState3D` decorator, so every C++ and script query that goes
through the world (`RayCast3D`, `SpringArm3D`, `intersect_ray`, ...) sees the
same behavior. Portals are registered as pure geometry per space; they are not
physics objects, so they never block movement.

Ray continuation:

1. Find the nearest portal quad intersected by the ray segment (aperture test
   in portal-local space).
2. Run the solver query only up to that point. A real hit before the portal
   wins.
3. If nothing was hit, map the remaining origin/direction through the portal,
   mark both ends of the pair visited, and repeat (depth-capped).

The returned hit is the real hit in the space where it occurred. `intersect_shape`,
`cast_motion`, `collide_shape`, `get_rest_info`, and `intersect_point` still
forward to the solver; they need result merging (or motion splitting) in the
decorator. `body_test_motion` uses a body direct state and needs a separate hook.
Both solvers are covered for rays because the decorator sits above them.

## Performance notes

- Portal views are full scene renders. Cull with the portal frustum, update only
  when the camera or portal moves, and cap the number of active portals.
- `rendering/portals/dynamic_resolution` sizes each target to the portal's
  screen-space rectangle and windows the projection to match (enabled by
  default). Projecting the portal AABB must use the inverse camera transform;
  using the camera transform itself put the window in the wrong place.
- Cache render targets and materials per portal and eye; the current prototype
  already keeps them in `PortalRenderContext`.
- Avoid material swaps inside the render loop when possible; they dirty
  instances and break batching.
- Physics proxies should be pooled and updated on the physics tick, not the
  render tick.

## Remaining work

- Collision/body/area availability on both sides of a portal.
- Portal-aware shape, motion, and rest-info queries (rays are done).
- Verified stereo/multiview rendering (the shader selection exists, but has not
  been tested on an XR device).
- Recursive portal views and stencil/depth handling.
- Editor tooling and C++ unit tests for the mapping, crossing, and query math.
- TAA motion vectors for portal content (the main view can still ghost when the portal image changes).
