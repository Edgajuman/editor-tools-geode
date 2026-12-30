# Editor Tools

An in-editor toolkit for building Geometry Dash levels. Open it with **F7** or the workspace icon. Pin your most-used tools for quick access and press **?** for in-game guides.

**Selection filters and menu undo:** Filter by object type or exact RGB/HSV from the pause menu or the optional right-click menu. Ctrl+Z and Ctrl+Y work in supported native editing panels and Editor Tools' appearance settings.

**Art optimizer, converter and comparator:** Trace a transparent selection or local PNG/JPEG to SVG or use the raster route. Compare the original and native reconstruction with the A/B slider, heatmap and object counts. Export as editable native geometry, with channel or HSV colors and optional layer assignment. The SVG route downloads the pinned OpenVector 0.1.6 engine only when you choose **Instalar SVG**. Images are processed locally and temporary job files are removed. Conversion is approximate and respects native limits. Paimbnails-derived SVG planning and serialization are MIT-licensed; see the bundled notices.

**Production workspace:** Animate native objects with draggable clips, per-clip speed curves, an isolated preview, and Toggle or Alpha export with optional infinite Loop. Combine keyframe takes on a multitrack timeline, trace trigger connections in a visual tree, and bookmark places in a level. Animated objects get a floating Single Frame control, and Color and Alpha reveal the canvas while you adjust them.

**Trigger Rotate 3D:** Generate a projected rotation around a common pivot with Scale triggers, or extrude the selection as a native Gradient prism with customizable materials for the front, back and sides. Use a custom palette or sample colors from the source art.

**On-canvas 3D poses:** Import a static OBJ, GLB or STL or start from a prism. Edit the mesh on the canvas and place poses anywhere along the level with **+ Pose** or **Ctrl+click**. Bake the result into native triggers.

**Share structures:** Export a selection as .gdobj and import it into the native Custom Objects tab. Editor Tools also remembers the last editor layer in each level.

**Object palette preview:** Right-click a stock or saved object to zoom in and play supported trigger effects in a separate, read-only viewer.

**Detail, appearance and search:** Inspect saved objects with a richer renderer, or enable the selection quick menu for native transforms and grouped inspection. Configure native transform shortcuts and personalize colors, border opacity and visibility. Filter **Downloaded Songs** by title, artist or ID.

### Layout and construction

- **Spacing and grid packing:** Floating controls follow the selected objects as you pan and zoom. Distribute on X or Y, or pack objects into a straight row or column. Larger and rotated pieces reserve the grid cells they need.
- **Patterns and group bundles:** Fill arcs, grids and editable paths, or fill the gap between two matching objects. Bundle native groups without replacing their existing memberships.
- **Object curves and curve generator:** Bend objects or draw decorative strokes. Select among several curve drafts, split with **Ctrl+click**, or select a knot and remove it. Change tangent alignment, quality, thickness and end caps on the canvas.
- **Optimizer:** Compare a structure with a reduced result. Merge compatible decorations, remove duplicates and, where safe, merge matching rectangular solids. Keep the original as a separate copy or apply verified reductions in place.
- **Batch inspector:** Read object types, IDs, layers, groups, bounds, scale and rotation for the current selection.

### Color and references

- **Eyedroppers:** Sample pixels in the game or in another Windows window. Use the magnifier, read HEX/RGB, and apply an RGB channel or HSV adjustment to the base or detail of your selection. Keep a local history, pinned colors and favorites.
- **Local objects and Assets Reference:** Import PNG, JPEG, GIF or a video Windows can decode. Choose up to 45 sampled frames for GIF/video. Select placed art to change its opacity, step frames or play and pause. Use editor-only guides for tracing, or local art with native collision or a music pulse. Media remains on your PC.
- **Native layer opacity:** Temporarily dim any numbered editor layer, including 100 and above, without modifying saved object opacity or gameplay.

### Animation and preview

- **Keyframes:** Capture poses with **F6**, edit timing and easing, rotate through full turns, and shape paths with Bézier controls. Use the classic pose list or optional timeline, with optional ghost poses. Export to native Geometry Dash triggers.
- **Physics:** Simulate falls, rebounds, friction, ramps, rotation and optional tipping. Turn the simulated path into native triggers; it is not a live physics engine.
- **Beat markers and animation templates:** View the waveform of the local song, add BPM guides, snap new poses to beats, and reuse named takes. **Spectrum generator (BETA)** previews eight bands and exports short sections to native move triggers.
- **Trigger inspector and isolated tests:** See which triggers fired, filter by name, ID or group, and jump to the event. Test a single trigger with pause, resume and stop.
- **Trigger clipboard:** Copy, paste or reset settings directly in supported dialogs. The controls refresh in place and preserve groups, targets and activation wiring.
- **Playtest and music controls:** Preview triggers without a visible player, seek in classic levels, use the free camera, or pause editor music separately.

### Installation and upgrades

This release targets **Geometry Dash 2.2091** on **Windows x64 (Geode 6.1.0+)** and **Android ARM64 (Geode 6.2.0+)**. On Android the art converter uses Raster, and direct media import accepts PNG and JPEG. The Windows desktop eyedropper, OpenVector, and direct GIF/video import are Windows-only. The Geode 5 build stays on 3.0.0.

Choose from five icon families in **Iconos** or tune individual controls in **Botones rápidos**. The pause menu opens bilingual credits and links to newer stable GitHub releases. Update checks and one-time popups can be disabled independently.

The mod uses **`akiomae.editor-tools`**. If upgrading from 2.x, remove the old `akiomae.color-picker` package **without deleting its saved data**. On first launch, Editor Tools copies missing settings, palettes, templates, local placements and imported media without modifying the old save folder.
