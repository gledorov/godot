# Portal visual test

Manual GPU test for `Portal3D` rendering. It is not part of the SCons unit test
suite because it needs a real rendering device and a display.

It creates one portal pair and looks at the source portal from 100 random
positions and orientations. A red marker is placed beyond the destination and a
magenta blocker between the virtual camera and the destination:

- center pixel red: the portal view works and the blocker is clipped;
- center pixel magenta: the blocker leaked through (oblique clipping failed);
- center pixel grey: the portal view rendered nothing.

A reference `SubViewport` camera at the virtual transform is captured too. It
has no oblique clipping, so it should show the magenta blocker.

`recursion.tscn` is the recursive variant: a one-way chain A -> B -> C -> D,
with a red marker beyond D and a magenta blocker in front of each destination.
The center of A's view must resolve to the marker at every level.

`alignment_test.tscn` measures pixel alignment: it correlates the portal image
against a reference view from the virtual camera over shifts of -2..2 pixels and
requires the best shift to be (0, 0). Pass `-- scale=0.5` to check a downscaled
target.

`multi_portal.tscn` renders four portal pairs at once and samples the screen
center of each source portal; each must show its own uniquely colored marker.
Pass `-- taa=1` to run it with temporal anti-aliasing.

`orbit.tscn` accepts `-- depth=N` to change the recursion depth, counted as
recursive bounces. With `depth=0` (the default) nested portals are hidden and
the center must be the marker; with `depth=1` the recursive tunnel may end in
the dark fallback surface.

Run from the repository root:

```sh
bin/godot.linuxbsd.editor.x86_64 --path tests/portal_visual res://orbit.tscn
bin/godot.linuxbsd.editor.x86_64 --path tests/portal_visual res://recursion.tscn
```

Two headless tests cover physics without a display:

```sh
bin/godot.linuxbsd.editor.x86_64 --headless --path tests/portal_visual --script res://ray_chain.gd
bin/godot.linuxbsd.editor.x86_64 --headless --path tests/portal_visual --script res://fast_body.gd
```

`ray_chain.gd` casts a ray through 50 chained portals with clutter around it,
then verifies a blocker placed mid-chain still stops the ray. `fast_body.gd`
checks that a body moving 500 units/second is still transported.

The graphical tests exit non-zero if any capture fails. Images are written to
the `user://` directories printed at startup.
