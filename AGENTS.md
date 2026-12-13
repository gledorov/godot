# AGENTS.md

Godot Engine 4.8 source checkout (C++17, SCons), branch `portals`.
`origin` is `gledorov/godot`; `upstream` is `godotengine/godot`. Rebase/fetch from `upstream`, don't assume `origin` is canonical.

## Build, run, test

- Requires SCons >= 4.4 and Python >= 3.10. `target` defaults to `editor`; specify the platform:
  `scons platform=linuxbsd -j$(nproc)`
- An editor build already exists: `bin/godot.linuxbsd.editor.x86_64` (currently built **without** unit tests).
- Keep `bin/obj/` and the root build cache (`.sconsign5.dblite`, `.scons_env.json`, `.scons_node_count`). Deleting them forces a very expensive full rebuild.
- `dev_build=yes` adds `.dev` to the binary name, e.g. `scons platform=linuxbsd dev_build=yes` -> `bin/godot.linuxbsd.editor.dev.x86_64`.
- The Linux CI build uses `dev_mode=yes`, which is shorthand for verbose output, extra warnings, warnings-as-errors, tests, and strict checks (see `SConstruct`).
- Unit tests are compiled in only when enabled:
  `scons platform=linuxbsd tests=yes -j$(nproc)` then
  `bin/godot.linuxbsd.editor.x86_64 --headless --test`
  Enabling tests is incremental: it adds the tests library and `TESTS_ENABLED` for `main/` only.
- Doctest filters pass through after `--test`: `--test-case="[SceneTree][Camera3D]"`, `--test-suite=...`, `--list-test-cases`.
- Add `--headless` for scripts, tests, docs, and anything that does not need a window or GPU.
- After changing the scripting API, run `bin/godot.linuxbsd.editor.x86_64 --doctool --headless` from the repo root and commit the XML changes under `doc/classes/` (CI fails on uncommitted or new XML).
- Before finishing, run `pre-commit run --all-files` (or `prek`, which CI uses). Hooks cover clang-format, ruff, mypy, codespell, XML/docs, header guards, copyright headers, and whitespace.
- GDExtension API compatibility: `./misc/scripts/validate_extension_api.sh bin/godot.linuxbsd.editor.x86_64`.

## Layout and architecture

- `core/` - foundational types (`Object`, `Variant`, math, containers, OS/IO); no scene or server dependencies.
- `servers/` - RID-based engines: rendering, physics 2D/3D, audio, navigation, display, XR.
- `scene/` - scene graph: `scene/main` (`SceneTree`, `Viewport`, `Window`), `scene/3d`, `scene/2d`, `scene/gui`, `scene/resources`, `scene/animation`.
- `editor/` - editor-only code (`TOOLS_ENABLED`); `main/` - entry point (`main/main.cpp`); `platform/<os>/` - OS and windowing; `drivers/` - GPU/audio backends; `modules/` - optional built-in features; `thirdparty/` - vendored dependencies; `tests/` - unit tests.
- Register classes in `core/register_core_types.cpp`, `servers/register_server_types.cpp`, or `scene/register_scene_types.cpp` with `GDREGISTER_CLASS` / `GDREGISTER_ABSTRACT_CLASS` / `GDREGISTER_VIRTUAL_CLASS`.
- Most `SCsub` files glob `*.cpp` in their folder (e.g. `scene/3d/SCsub`), so adding a file usually needs no build-file edit. `SCsub`/`SConstruct` files import `misc.utility.scons_hints`.
- Modules are optional: `modules/<name>/{config.py,SCsub,register_types.cpp}`; toggle with `module_<name>_enabled=yes|no` or `modules_enabled_by_default=no`. Generated `modules_enabled.gen.h` and `register_module_types.gen.cpp` must not be edited.
- Physics solvers are modules (`modules/godot_physics_3d`, `modules/jolt_physics`) behind `servers/physics_3d`; ray/shape queries live in `servers/physics_3d/queries` and `direct_states`.

## C++ conventions and gotchas

- Tabs, 120 columns. `.clang-format` is authoritative; run clang-format instead of hand-aligning.
- Godot naming: `snake_case` methods, `m_` members, `p_` parameters, `r_` output parameters. Use `memnew`/`memdelete`, `ERR_FAIL_*`, `Ref<T>`, `StringName`, and the containers in `core/templates` (`HashMap`, `LocalVector`, ...).
- Headers use `#pragma once`; a hook rewrites legacy `#ifndef` guards.
- Include engine files from the repo root (`#include "scene/3d/node_3d.h"`). Relative includes are only allowed for same-named files or within the same module/platform; third-party includes use `<...>`. `misc/scripts/validate_includes.py` enforces this.
- New `.cpp`/`.h` files need the standard MIT Godot header; copy it from a neighboring file.
- Do not modify vendored `thirdparty/` code; provenance and patches are documented in `thirdparty/README.md`.
- Build outputs (`*.gen.h/cpp`, `.scu/`, `bin/obj/`, `compile_commands.json`, `.scons*`) are ignored: do not commit or hand-edit them.
- `TOOLS_ENABLED` guards editor-only code, `DEV_ENABLED` guards development-only code, and platform-specific code belongs under `platform/<os>`.
- Substantial behavior changes must be gated behind a new `ProjectSettings` entry (`GLOBAL_DEF`/`GLOBAL_GET`), defaulting to the previous behavior unless the change is clearly safe, and the setting must be documented.

## Tests

- Doctest-based, under `tests/{core,scene,servers}` and `modules/<name>/tests/*.h` (module tests are headers auto-included by the build).
- Scaffold a new test with `python tests/create_test.py Camera3D scene`.
- Test files call `TEST_FORCE_LINK(test_...)` so the linker keeps them; follow an existing file for namespace and include patterns.
- `[SceneTree]`-tagged cases get a full SceneTree and mock DisplayServer setup; `[Editor]` cases get editor setup; untagged cases run with minimal setup.
- `tests/python_build` validates build helpers (run by pre-commit); `tests/compatibility_test` is a separate SCons project run against a built binary.

## Current focus: Portal3D (branch `portals`)

A v2 prototype is in the working tree. `Portal3D` is a `Node3D` that owns its RenderingServer geometry instance and creates a `PortalPhysics3D` mediator by default (`scene/3d/portal_3d.*`, `scene/3d/portal_physics_3d.*`). Renderer hooks are `RenderingServer::instance_geometry_set_portal` and `RendererSceneCull::_render_portal_views` (oblique near-plane clipping, recursive views with a depth limit). Rays continue through portals via `PortalDirectSpaceState3D`. Known gaps: collision/body proxies available on both sides, portal-aware shape/motion queries, and verified stereo/multiview output. Algorithm notes are in `PORTAL3D.md`; `tests/portal_visual/` has GPU and headless portal tests.

Relevant subsystems:

- Viewports/world: `scene/main/viewport.*` (World3D ownership, `Viewport::set_use_xr()`, `SubViewport::set_view_count()`), `scene/resources/3d/world_3d.*`, `scene/3d/camera_3d.*`.
- Rendering: `servers/rendering/renderer_viewport.*`, `renderer_scene_cull.*`, `renderer_scene_render.*`, and the RD backends `renderer_rd/forward_clustered` / `forward_mobile`. Multiview is a viewport-level property (`view_count`) and shaders have a `VIEW_INDEX` built-in under `USE_MULTIVIEW`; check this before assuming one material per view is required.
- Physics: `servers/physics_3d/physics_server_3d.h` (`intersect_ray`/`intersect_shape`, `cast_motion`, `collide_shape`, `body_test_motion`, area/body APIs), queries in `servers/physics_3d/queries`, solvers in `modules/godot_physics_3d` and `modules/jolt_physics`. Desired behavior: areas, colliders, and bodies stay available and effective on both sides of a portal, and built-in raycasts pass through it - which likely requires query-layer work, not only a node.

## Issues (user review required)

Living list of known portal issues. Add an entry when an issue is found and remove it only after the fix has been verified - the user must review every removal.

- [x] Dynamic resolution (`rendering/portals/dynamic_resolution`): the AABB corners were projected with the camera transform instead of its inverse. Fixed; orbit passes 0/100 at full and half resolution. Pending user review before removal.
- [ ] Two-sided physics: bodies, colliders and areas are only teleported, not available on both sides of the portal. Kinematic proxies or solver-level pairing are still to do.
- [ ] Shape/motion queries: only `intersect_ray` continues through portals. `intersect_shape`, `cast_motion`, `collide_shape`, `get_rest_info` and `body_test_motion` do not yet.
- [ ] Occlusion culling: portal views are frustum-culled only; the occlusion buffer is not consulted, so hidden portals still render their views.
- [ ] Stereo/multiview: per-eye targets and `VIEW_INDEX` selection exist but have not been verified on XR hardware.
- [ ] TAA motion vectors for portal content are missing; the main view can ghost when the portal image changes quickly.
- [ ] Recursion is experimental: deep tunnels end in the dark fallback, and the default depth is 0.
- [ ] Composite mode `Transparent` can leak bloom from the main view; `Depth Cleared` writes far depth and may let later transparent objects draw over the portal.
- [ ] Editor camera transport across a portal needs manual verification after the one-frame-lag fix; inertia may still cause a visible hitch.
- [ ] Volumetric fog is skipped inside portal views (a deliberate workaround for the oblique-projection distortion), so fog only comes from the main view.
