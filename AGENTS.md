# Godot Engine (this worktree)

## Build & test

- Configure/build with SCons. Windows editor build:
  `scons platform=windows target=editor`
- Enable unit tests: add `tests=yes` (and usually `dev_mode=yes`).
  `scons platform=windows target=editor tests=yes dev_mode=yes`
- Run tests: `bin\godot.windows.editor.x86_64.exe --test`
  Doctest filters work, e.g. `--test "[rendering]"`.
- Single focused rebuilds of a module are not supported; SCons handles incremental builds. Re-run the same command.

## Layout

- `core/` engine core, `servers/` (rendering, physics, audio), `scene/` nodes/resources, `editor/`, `modules/` (optional modules incl. visual_shader), `drivers/` (Vulkan/D3D12/Metal/GLES3), `platform/`, `tests/`.
- Rendering entrypoints: `servers/rendering/rendering_device*.h`, `servers/rendering/shader_language.*`, `servers/rendering/shader_compiler.*`, `servers/rendering/shader_types.*`.

## Stencil shader modes

- Spatial shader stencil modes are declared in `servers/rendering/shader_types.cpp` (`stencil_modes`).
- Mode names map to compile-time flags/ops in:
  - `servers/rendering/renderer_rd/forward_clustered/scene_shader_forward_clustered.cpp`
  - `servers/rendering/renderer_rd/forward_mobile/scene_shader_forward_mobile.cpp`
  - `drivers/gles3/storage/material_storage.cpp`
- Stencil write operations (increment/decrement wrap+clamp, and invert) are exposed as shader stencil modes and map to `RD::StencilOperation` values; keep the numeric mapping consistent across all three files. Invert is bitwise (no wrap/clamp variant).
- `STENCIL_WRITE_USED` define must be registered for every write-type mode in each renderer file.

## Conventions

- Indentation uses tabs; match surrounding style.
- Do not edit generated files (`*.gen.h`, `modules/modules_tests.gen.h`).
- Docs/class reference XML lives in `doc/classes/`; translations in `doc/translations/`.
- If changing an enum exposed to scripting, update `doc/classes/*.xml` and `VARIANT_ENUM_CAST`/bind calls.