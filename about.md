# Editor Tools 3.1.1

An in-editor toolkit for building Geometry Dash levels. Open it with **F7** or the workspace icon. Pin your most-used tools for quick access and press **?** for in-game guides.

**Art optimizer and converter (BETA):** Fit native circles, angled pieces, and other decorative silhouettes where they reduce the object count. Preview before exporting from a transparent selection or a local PNG/JPEG. The result is editable Geometry Dash geometry.

**Production workspace:** Animate native objects with draggable clips, an isolated preview, and Toggle or Alpha export. Combine keyframe takes on a multitrack timeline, trace trigger connections in a visual tree, and bookmark places in a level. Animated objects get a floating Single Frame control, and Color and Alpha reveal the canvas while you adjust them.

**Object palette preview:** Right-click a stock or saved object to zoom in and play supported trigger effects in a separate, read-only viewer.

**Detail, appearance and search:** Inspect saved objects with a richer renderer, adjust panel background opacity from **Ajustes**, or filter **Downloaded Songs** by title, artist or ID.

### Layout and construction

- **Spacing and grid packing:** Floating controls follow the selected objects as you pan and zoom. Distribute on X or Y, or pack objects into a straight row or column. Larger and rotated pieces reserve the grid cells they need.
- **Patterns and group bundles:** Fill arcs, grids and editable paths, or fill the gap between two matching objects. Bundle native groups without replacing their existing memberships.
- **Object curves and curve generator:** Bend objects or draw decorative strokes. Select among several curve drafts, split with **Ctrl+click**, or select a knot and remove it. Change tangent alignment, quality, thickness and end caps on the canvas.
- **Optimizer:** Compare a structure with a reduced result. Merge compatible decorations, remove duplicates and, where safe, merge matching rectangular solids. Keep the original as a separate copy or apply verified reductions in place.
- **Batch inspector:** Read object types, IDs, layers, groups, bounds, scale and rotation for the current selection.

### Color and references

- **Eyedroppers:** Sample pixels in the game or in another Windows window. Use the magnifier, read HEX/RGB, and apply an RGB channel or HSV adjustment to the base or detail of your selection. Keep a local history, pinned colors and favorites.
- **Local objects and Assets Reference:** Import PNG, JPEG, GIF or a video Windows can decode. Choose up to 45 sampled frames for GIF/video. Select placed art to change its opacity, step frames or play and pause. Use editor-only guides for tracing, or local art with native collision or a music pulse. Media remains on your PC.
- **Native layer opacity:** Temporarily dim the numbered editor layer without modifying saved object opacity or gameplay.

### Animation and preview

- **Keyframes:** Capture poses with **F6**, edit timing and easing, rotate through full turns, and shape paths with Bézier controls. Use the classic pose list or optional timeline, with optional ghost poses. Export to native Geometry Dash triggers.
- **Physics:** Simulate falls, rebounds, friction, ramps, rotation and optional tipping. Turn the simulated path into native triggers; it is not a live physics engine.
- **Beat markers and animation templates:** View the waveform of the local song, add BPM guides, snap new poses to beats, and reuse named takes. **Spectrum generator (BETA)** previews eight bands and exports short sections to native move triggers.
- **Trigger inspector and isolated tests:** See which triggers fired, filter by name, ID or group, and jump to the event. Test a single trigger with pause, resume and stop.
- **Playtest and music controls:** Preview triggers without a visible player, seek in classic levels, use the free camera, or pause editor music separately.

### Installation and upgrades

This build targets **Windows x64 / Geometry Dash 2.2091 / Geode 6.1.0**. The Geode 5 build stays on 3.0.0.

Version 3.0 uses **`akiomae.editor-tools`**. Remove the old `akiomae.color-picker` package **without deleting its saved data** before starting 3.0. On first launch, the new ID copies missing settings, palettes, templates, local placements and imported media from the old save folder without modifying that folder.
