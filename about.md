# Editor Tools 3.0

An in-editor toolkit for building Geometry Dash levels. Open it with **F7** or the workspace icon. Pin your most-used tools for quick access and press **?** for in-game guides.

### Layout and construction

- **Spacing and grid packing:** Floating controls follow the selected objects as you pan and zoom. Distribute on X or Y, or pack objects into a straight row or column. Larger and rotated pieces reserve the grid cells they need.
- **Patterns:** Duplicate a selection into rows and columns, rings, spirals or along an animation path. Adjust the count, spacing, orientation and shape before adding copies.
- **Object curves and curve generator:** Bend an existing line of objects or create decorative strokes from a template. Drag Bézier handles, split with **Ctrl+click**, or rejoin with **Ctrl+Shift+click**. The adjustable quality setting trades object count for a smoother stroke.
- **Optimizer:** Compare a structure with a reduced result. Merge compatible decorations, remove duplicates and, where safe, merge matching rectangular solids. Keep the original as a separate copy or apply verified reductions in place.
- **Batch inspector:** Read object types, IDs, layers, groups, bounds, scale and rotation for the current selection.

### Color and references

- **Eyedroppers:** Sample pixels in the game or in another Windows window. Use the magnifier, read HEX/RGB, and apply an RGB channel or HSV adjustment to the base or detail of your selection. Keep a local history, pinned colors and favorites.
- **Local objects and Assets Reference:** Import PNG, JPEG, GIF or a video Windows can decode. Choose up to 45 sampled frames for GIF/video. Select placed art to change its opacity, step frames or play and pause. Use editor-only guides for tracing, or local art with native collision or a music pulse. Media remains on your PC.
- **Native layer opacity:** Temporarily dim the numbered editor layer without modifying saved object opacity or gameplay.

### Animation and preview

- **Keyframes:** Capture poses with **F6**, edit timing and easing, rotate through full turns, and shape paths with Bézier controls. Use the classic pose list or optional timeline, with optional ghost poses. Export to native Geometry Dash triggers.
- **Physics:** Simulate falls, rebounds, friction, ramps, rotation and optional tipping. Turn the simulated path into native triggers; it is not a live physics engine.
- **Beat markers and animation templates:** Add BPM guides with an offset and subdivisions, snap new poses to beats, and reuse named takes across local levels.
- **Trigger inspector and isolated tests:** See which triggers fired, filter by name, ID or group, and jump to the event. Test a single trigger with pause, resume and stop.
- **Playtest and music controls:** Preview triggers without a visible player, seek in classic levels, use the free camera, or pause editor music separately.

### Installation and upgrades

Windows x64 builds are available for **Geometry Dash 2.2091 / Geode 6** and **Geometry Dash 2.2081 / Geode 5**. Install only the matching package.

Version 3.0 uses **`akiomae.editor-tools`**. Remove the old `akiomae.color-picker` package **without deleting its saved data** before starting 3.0. On first launch, the new ID copies missing settings, palettes, templates, local placements and imported media from the old save folder without modifying that folder.
