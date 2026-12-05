# Agent Instructions

This file contains high-signal context to help agents quickly understand the codebase and avoid common mistakes within the Godot Engine repository.

## Build System & Commands
- **Build System**: Uses SCons. Most commands are run via `scons`.
- **Standard Build**: `scons` (Default target is the `editor`).
- **Test Building**: `scons tests=yes` to build unit tests.
- **Ninja Backend**: `scons ninja=yes` for faster build times.
- **Compiled DB**: `scons compiledb=yes` to generate `compile_commands.json`.
- **SCU (Single Compilation Unit)**: Use `scons scu_build=yes` to build only a specific part of the engine (very useful for faster incremental builds).

## Architecture & Project Structure
- **Core Layout**:
  - `core/`: Fundamental engine systems and low-level logic.
  - `drivers/`: Hardware abstraction layers and platform backends.
  - `editor/`: Godot Editor specific toolsets and UI.
  - `main/`: Application entry points and main loop.
  - `scene/`: Node system and 2D/3D geometry processing.
  - `servers/`: Internal architectural servers (Rendering, Physics, etc.).
- **Module System**: Features are grouped into modules primarily in `modules/`. They can be enabled or disabled via specific build variables (e.g., `module_X_enabled`).

## Testing
- **Unit Tests**: Located in `tests/`.
- **Compatibility Tests**: Located in `tests/compatibility_test/`.
- **Test Infrastructure**: Many tests rely on mocks (e.g., `display_server_mock.cpp`) and specialized test builders in `tests/test_builders.py`.

## Conventions & Requirements
- **AI Disclosure**: When contributing as an AI agent, you **must** add a 🤖 emoji to the title and include the following in the description:
  > [!INFO] *AI disclosure*: This contribution was authored by [LLM_NAME] on an autonomous AI agent, on behalf of a user to [PURPOSE].
- **Commit Style**: Use short, descriptive titles in imperative form (e.g., "Add C# iOS support").
- **Git Workflow**: Use `git pull --rebase` to maintain a clean, linear history.

## Toolchain Quirks
- **Visual Studio**: Use `vsproj=yes` to generate `.sln` and `.vcxproj` files.
- **Warnings**: `werror=yes` promotes compiler warnings to errors.
- **Floating Point**: `precision=double` enables double-precision floating point support throughout the engine.
