# AGENTS.md

Godot Engine (4.9 dev) - a full C++ game engine built with SCons. The repo root is the engine itself, not a game project. This checkout is configured for Windows/MSVC (see `.scons_env.json`).

## Build and run

- Incremental editor build: `scons` (reuses `bin/obj` and the saved options; SCons defaults to all CPU cores). Explicit form: `scons platform=windows target=editor`.
- `dev_mode=yes` expands to `verbose=yes warnings=extra werror=yes tests=yes strict_checks=yes`.
- Run the engine with the console wrapper: `.\bin\godot.windows.editor.x86_64.console.exe`. Without `.console.exe`, Windows runs a GUI-subsystem binary and stdout/stderr are not visible.
- Headless project run: `.\bin\godot.windows.editor.x86_64.console.exe --headless --path <project> --quit-after <frames>`.
- The existing binary can be stale relative to the source: compare `--version` with `version.py` before trusting runtime behavior.
- A near-full editor rebuild takes roughly two hours on this 12-core machine; incremental builds reuse `bin/obj`. Avoid SCons option changes you don't need.
- Changing SCons options (`tests=yes`, `dev_build=yes`, `target=...`) invalidates the object cache and triggers a near-full rebuild.

## Tests

- Unit tests are doctest-based and only exist in a `tests=yes` build: `scons tests=yes`, then from the repo root run `.\bin\godot.windows.editor.x86_64.console.exe --test`.
- Tests that need the `SceneTree` or a physics server must include `[SceneTree]` in the test case name - the harness only creates those for tests tagged that way.
- Run a subset with `--test --test-case="*RigidBody*"` or `--test --test-suite="<suite>"`; `--test --help` lists the doctest options.
- Always run tests from the repo root: `tests/data` is resolved relative to the working directory.

## Docs and API surface

- Every scripting-exposed method, property, or signal needs a matching entry in `doc/classes/<Class>.xml`; CI checks documentation.
- `--doctool` (run from the repo root) regenerates and merges class XML; `--dump-extension-api` writes `extension_api.json`.
- Bind APIs in `_bind_methods()` with `ClassDB::bind_method`. Virtual/extension APIs also need `GDVIRTUAL_BIND` and the matching `*Extension` class.
- Removing or changing GDExtension API requires an entry under `misc/extension_api_validation/<version>/`, checked with `--validate-extension-api`.

## Layout

- `core/` - foundation (math, Variant, Object, IO); must not depend on scene or server code.
- `scene/` - high-level nodes and resources, e.g. `scene/3d/physics/rigid_body_3d.cpp`.
- `servers/` - abstract low-level server APIs and direct-state objects (physics_3d, rendering, audio, navigation).
- `modules/` - optional middleware; the 3D physics backends are `modules/godot_physics_3d` (default) and `modules/jolt_physics`.
- `platform/` - OS/windowing per platform; `editor/`, `main/`, `drivers/`, `thirdparty/`, and `tests/` complete the tree.
- Physics changes often span the node (`scene/`), the server interface (`servers/physics_3d/`), both backends, and the docs. `RigidBody3D` syncs from `PhysicsDirectBodyState3D` once per tick in `_sync_body_state()`.

## Conventions and gotchas

- C++ style is enforced by `.clang-format`: tabs, `p_` parameter prefix, `r_` output-parameter prefix, `_` private methods, `s_` statics. Python uses the ruff/mypy config in `pyproject.toml`.
- Pre-commit hooks live in `.pre-commit-config.yaml` and are run in CI with `prek`. Neither `prek` nor `clang-format` is installed in this environment.
- `thirdparty/` is vendored - do not edit it.
- `bin/`, `*.gen.*`, and `compile_commands.json` are generated and gitignored.
- Files are UTF-8 with LF line endings (`.editorconfig`, `.gitattributes`).
