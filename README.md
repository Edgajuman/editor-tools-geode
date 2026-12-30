# Editor Tools 4.2.1

![Editor Tools](logo.png)

An in-editor toolkit for Geometry Dash. Arrange objects on the grid, draw curves, animate and inspect triggers, optimize decorative builds, and keep image references beside the work. Press **F7** or click the workspace icon to open it.

## Download

Get the stable package and full changelog from [Editor Tools 4.2.1](https://github.com/Edgajuman/editor-tools-geode/releases/tag/v4.2.1).

Choose **Windows x64 (Geode 6.1.0+)** or **Android ARM64 (Geode 6.2.0+)** for **Geometry Dash 2.2091**. Android support begins with 4.1.1. Geode 5 users can still find the older 3.0.0 package in [Releases](https://github.com/Edgajuman/editor-tools-geode/releases).

On Android, use the editor's workspace button. The game eyedropper is touch-based, the art converter uses Raster, and local references accept PNG/JPEG. The desktop eyedropper, OpenVector SVG tracing and direct GIF/video import still require Windows.

Put the matching `.geode` file in `geode/mods` and restart the game. Version 3.0 uses the ID `akiomae.editor-tools`. When upgrading from 2.x, remove the old package (`akiomae.color-picker`) **without deleting its saved data**. On first launch, 3.0 imports missing palettes, settings, animation templates, local placements and media. It leaves the original files untouched. Do not enable both packages.

## What's new in 4.2.1

- **Selection filters:** combine object types with exact RGB or HSV. Open **Filtro de selección** from the editor pause menu, or enable **Clic derecho** in Editor Tools' settings to capture criteria directly from selected objects. An active rule can be disabled from the canvas with nothing selected.
- **Undo in menus:** use **Ctrl+Z** and **Ctrl+Y** or **Ctrl+Shift+Z** in supported trigger, color, group and level settings dialogs, and in Editor Tools' appearance settings. Hover over the layer opacity bar to undo its changes. Native color dialogs without a duration field no longer try to update that field when undoing.
- **Editor re-entry:** local references load after the editor becomes active, and gesture controls are detached when leaving. Windows has a compatibility guard for the old Editor Touch API beta.12 pinch path.

## What's new in 4.2.0

- Copy, paste or reset a supported trigger's values directly in its dialog. The fields refresh without closing it; destinations, groups, positions and activation wiring stay intact. The buttons remain together, and the isolated trigger preview has a separate eye button with a native base.
- Compatibility with NinKaz's Editor Utils: closed trigger dialogs no longer retain their hooks, and only one **Hide UI** toggle is kept. The **Editor Tools** button in the pause menu aligns below its right-side settings controls.
- **Iconos** offers Clásico, Contorno, Duotono, Sólido and Técnico. **Botones rápidos** lets you style or hide the trigger controls, pinned tools and more. The eye beside the workspace button can hide or restore **Single Frame** controls.
- The editor pause menu opens bilingual credits. Optional GitHub checks notify once per newer stable version and leave a direct link to its release in the pause menu. The mod does not download or install updates automatically.

## If Save and Play gets stuck

Editor Tools retries a missed loading callback once the old editor has shut down. If the **Loading…** scene stays open for eight seconds or a new scene fails to initialize, it offers **Reintentar**, **Volver al editor** and **Salir al menú**. Reopening or retrying uses the level already saved by Geometry Dash, and waits for the old game layer to finish shutting down. This cannot act while the game's main thread is fully frozen.

The local level details screen shows the same three actions if **Play** fails to create gameplay or returns to the details before gameplay has started. The existing platformer checkpoint is passed only to an initialized Play layer.

## Arrange objects on the grid

Select two or more objects, then click the two-block **Distribuir objetos** icon next to the editor's Swipe/Rotate controls. The floating panel follows the bounds of your selection as you pan and zoom. Change **X** or **Y** to distribute centers on that axis, or click the grid icon beside that row to pack the selection into a row or column. A 1×1 block reserves one grid cell; larger or rotated pieces reserve more space so they do not overlap. The operation keeps the original objects, rotations and scales and can be undone with **Ctrl+Z**.

## Use the eyedroppers

1. Open **Editor Tools** with **F7** or the four-square button near the editor's utility controls, then choose **Color Picker**. F7 in a game menu opens the picker directly. Hover over the editor button to see your pinned tools; edit the pins in the main panel.
2. Choose **Gotero del juego** to temporarily hide the panel and pick a pixel in Geometry Dash. Choose **Gotero de Windows** to pick a visible window, then click a color inside that window. Both eyedroppers show a magnified pixel grid and mark the exact pixel beneath the cursor. Press **Space** to pick anywhere on the visible desktop, or **Esc** / right-click to cancel. The magnifier can be turned off in the mod settings. Exclusive fullscreen can hide the Windows overlay; use windowed or borderless mode if that happens.
3. The panel shows the sampled HEX and RGB. Select objects in the editor, choose **Base** or **Detalle**, and press **Aplicar**:
   - **Canal RGB** creates a new unused native color channel with the sampled RGB, and assigns it only to the chosen part of the selection. Pure white uses Geometry Dash's built-in default white (channel 1011) instead of creating a custom channel.
   - **HSV** keeps each object's existing color channel and fits native HSV values to that channel's current color; pure white is the built-in white exception. It reports when the underlying color is approximate.
   - **Trigger** creates an undoable native Color or HSV trigger just past the selected objects, assigns the selection to its new channel, and places the sampled color in that channel.


The eyedropper samples the displayed pixel, including its blending and effects. The applied channel is the exact recorded RGB; a sprite's texture, blending, transparency and level effects can make its final appearance differ. The Windows picker can't sample content hidden behind other windows or protected by Windows. The eyedropper does not record in the background, store screenshots, use the network, or upload samples.

## Color library and selection preview

Every capture goes to **Biblioteca → Recientes**. **Fijar** or **Favorito +** saves a color separately from the rotating history. Click any swatch in the library to load it and reuse it in RGB or HSV. The library is stored locally.

The selection viewport shows the editor sprites before and after applying a color. Drag to pan; use **−**, **+**, and **Ajustar** to zoom or refit. Large selections show a partial preview; editor changes still act on the entire selection. The preview does not simulate gameplay, shaders, or active triggers.

## Optimize a copy

Select a structure and open **Optimizar**. Enter a reduction target and compare **Original** and **Resultado**. The optimizer inspects the selected sprites, rather than requiring a list of Pixel IDs. **Modo fiel** can merge matching filled rectangles, remove exact opaque duplicates, and drop a filled round piece fully covered by another compatible piece. A protected object, an active group, differently colored pieces or a potential draw-order change can prevent a merge.

**Modo ajuste visual** can additionally combine overlapping decorative shapes with a closely matching sampled silhouette. It is approximate and never used for collision. A solid block keeps its native object type; rectangular solids are merged only when their visible and collision rectangles coincide. Other gameplay objects are copied without reshaping, and triggers are omitted with a notice.

The percentage is a goal, not a guarantee. **Reducir** replaces only verified merges in place and cannot increase the object count. GD must create the full replacement before removing any originals. **Crear copia** adds a separate copy on the right and intentionally increases the level total. Undo with **Ctrl+Z**; replacing originals may take two native undo steps.

**Optimizar arte** captures selected sprites against transparency, with no grid or background. Its **Ruta: SVG** traces the image into vector paths, plans native Geometry Dash shapes, and previews the editable result before export. Adjust detail and palette; optimization removes low-impact regions and simplifies geometry while preserving the original selection. Optimization only exports when the native result is smaller than the captured selection. **Convertir arte** uses the same SVG-to-native pipeline for a selection or a local PNG/JPEG, and can also switch to the original **Raster** route. It has no plugin-defined object-count cap; the game's own level, object, color-channel and memory limits still apply. Large imports ask for confirmation, are created in batches, and are rolled back if Geometry Dash rejects any batch.

The SVG route requires the Windows x64 [OpenVector 0.1.6](https://github.com/Microck/openvector) engine. Click **Instalar SVG** in either tool to download its pinned [npm package](https://www.npmjs.com/package/openvector/v/0.1.6) once; the installer verifies the published SHA-512 integrity before extracting the executable to the mod's save directory. The download requires an internet connection. After installation, source images are processed locally; temporary PNG, SVG and job files are removed after each conversion. The SVG planner and native serializer are derived from [Paimbnails' GIF importer](https://github.com/FlozWerDev/Paimbnails/tree/main/src/features/gif-import) under MIT; attribution and license are included in the mod package. See [`src/vendor/paim/svg/NOTICE.txt`](src/vendor/paim/svg/NOTICE.txt) and [`resources/Paimbnails-MIT.txt`](resources/Paimbnails-MIT.txt).

Native conversion is still an approximation: source textures, fine gradients, shaders, collision, triggers and animation do not transfer to ordinary editor geometry. The source preview is retained so you can compare the traced plan before insertion. To display a PNG/JPEG at original resolution without palette reduction, use **Imagen local**. It stores the image as local decorative artwork with linear filtering, so other players will not see it unless they have the original local asset and placement data.

Use **A/B · Comparar** to sweep between the original and the reconstruction. **Mapa** shows a heatmap for color and coverage changes, while the object count shows whether optimization reduced the selection. Export colors as **RGB** channels or **HSV**, and put the output on one editor layer, split it by color, or reuse the source layers where they can be mapped.

The strip and rectangle planner includes [Paimbnails' editor optimizer](https://github.com/FlozWerDev/Paimbnails/tree/8eafb63714a6b7d558b884a109c44b824554c189/src/features/editor-optimizer) by FlozWerDev under the [MIT license](resources/Paimbnails-MIT.txt). Only the geometry planner is included; the editor adapter and commit workflow belong to Editor Tools.

## Animate and simulate

1. Select the objects and press **F6** to capture the first pose. Move, rotate or scale them with the standard editor, then press F6 again. The recorded markers stay where you captured them. The record button next to Editor Tools also captures a pose once a take is open.
2. Open **Keyframe Studio** to change duration or easing, add signed full turns to a segment, preview, or close the path. The familiar pose list remains the default. Choose **Linea de tiempo** for the optional advanced timeline and select poses by time; the duration editor still controls the selected segment. Turn on **Editar curvas** and drag the green handles. **Ctrl + click** the path to split a segment in place, then drag its gold point or either pair of handles. **Ctrl + Shift + click** a gold point to rejoin its segments. Splits change the path controls without adding poses or changing timing. **Poses fantasma** shows neighboring poses and is off by default.
3. Choose **Crear triggers** to restore the actors to the initial pose and place native keyframes and a Keyframe Animation trigger in the level. The starting trigger must be crossed by the player or activated through native triggers. The animation itself does not require the mod. See the [Geometry Dash Editor Guide](https://www.robtopgames.com/files/GDEditor.pdf#page=92) for native trigger options.

In **Physics Studio**, set gravity, launch velocity, bounce, friction, and duration. Ground, blocks and native ramps can each be enabled or disabled. **Giro** adds angular motion and changes the rebound on impact. **Vuelco** is off by default: enable it to have a body tip and keep falling when its center of mass extends past its support. The simulator estimates each piece's weight from its hitbox area and treats the selection as one rectangular rigid body, so irregular silhouettes are approximate. Moving obstacles and live physics are not simulated.

Export uses native keyframes for translation and native Rotate triggers for each change in angle, with a shared start trigger and an invisible center marker (hidden by an Alpha trigger). Use the generated Spawn trigger to start the complete animation. Rotating animations previously exported as keyframes alone need to be generated again from the original selection.

## Patterns, beat guides and templates

- **Generador de patrones:** choose an angle (such as 90°, 180°, or 360°), change the radii to make a spiral, or select a curve draft on the canvas and repeat objects along it. Select two identical decorations and use **Unir dos objetos** to adjust a path between them before filling it, without duplicating the endpoints. **Cuadrícula** offers centered rows and columns.
- **Curve drafts:** click a draft to select it. **Ctrl + click** splits a span; select a gold knot and click the trash icon to remove it. Canvas icons generate decoration, toggle tangent alignment, change quality and width, and switch between flat and rounded ends. Drafts stay editable in the current editor session, including after you generate a copy. In **Keyframes**, the canvas controls preview the take, adjust alignment and quality for the selected segment, or remove a knot. Save takes in **Plantillas** to reuse them across sessions.
- **Marcadores de ritmo:** analyze the downloaded level song locally to show its waveform along the bottom of the classic-level canvas. Adjust the waveform opacity, or continue using manual BPM, subdivisions and optional pose snapping. It does not download tracks or analyze audio streamed by other apps.
- **Generador de espectros (BETA):** open it from **Marcadores de ritmo**. Pick bars, circle or line, preview eight frequency bands, choose a palette, and select a visible decoration as the template. It exports native Spawn/Move triggers, with optional Rotate triggers for the circular preset. Export works on intervals of up to 30 seconds in classic levels. The start Spawn must be reached during gameplay. A palette may reserve new color channels.
- **Grupos de grupos:** the dock beside the native links adds one new native group to the members of the chosen groups. Dissolving the container removes only that extra membership; original groups remain.

The same buttons also recognize the editor's chain links. Bundling two or more sets makes their members select together; dissolving the bundle restores their earlier links. Bundles reserve one temporary Group ID per original link and need one spare group slot on each object. Generated curves and patterns are linked for selection without linking their animation triggers.
- **Plantillas:** save curves, timing, turns and transforms as a named local template. Select matching objects in another level and load it as a new animation draft, without reusing group IDs.
- **Inspector de triggers:** browse recent activations grouped by trigger type, with icons and counts. Open a type and select an event to center the editor on it. The small eye button is reserved for supported single-trigger dialogs.
- **Inspeccion por lotes:** summarize selected object IDs, native editor layers, group counts, bounds, rotation and scale, updating live as the selection changes.
- **Curvar objetos:** select a row of blocks, spikes or decorations, then click **Tomar selección**. Use **Ctrl + click** on the curve for extra segments and drag the gold points or green handles to shape it. Return to the panel to apply. Use **Orientar con la curva** to turn pieces along the curve. The tool moves the originals; Ctrl+Z undoes the operation.

## Local objects and editor playback

- **Objetos locales** and **Assets Reference** are separate libraries. References are editor-only and draw behind level objects; the eye beside the opacity gear moves them behind the grid. Set the frame limit (1–45) before importing a GIF or supported Windows video. Art stays on your PC and is not uploaded with the level.
- Video import samples silent frames in the background and fits resolution changes to one canvas. If Windows does not support the codec, try an H.264 MP4. Reference videos play a sampled sequence, not the full-resolution stream.
- Both local libraries have an **Eliminar** button with confirmation. Unused files are removed from disk. Entries with recorded placements disappear from the list without breaking the levels that use them.
- Curve controls follow the selected knot, handle, or endpoint while you move and zoom. Close to the screen edge, the tray wraps onto more rows and opens above or below the point.
- Save and Play retains the game's native save. Editor Tools defers its own asset refresh during that transition and retries a missed transition step without starting another save.
- The waveform sits behind the editor UI; warm accents show bass and cool tips show highs. In **Espectros BETA → Editar en lienzo**, drag the frame to move it. Purple adjusts size, green adjusts duration, and orange adjusts bass. Play on the frame exports native objects; Stop leaves the level unchanged.
- The opacity slider under the native layer selector follows any numbered layer, including 100 and above. It previews opacity in the editor only; original object opacity is restored for playtests and when you leave.
- During a playtest, click the lock beside the playtest controls for a camera that doesn't follow the player. Drag the canvas with the left mouse button or use the editor's original position slider. Zoom with the wheel, **Ctrl +/−**, or the on-screen **+/−** controls.
- The amber preview button runs the level with the editor open. It uses the native song time-to-position mapping in classic levels, skips hazards, gravity/vehicle portals and orbs, and supports pause and stop. Use its separate time slider to seek; the preview rebuilds trigger state before resuming. Platformer levels do not have a fixed song route and do not support time seeking. Events that require input or skipped gameplay interactions will not fire.
- While previewing the song in the editor, click the pause button near the music control. Resume there without starting the song over.
- To see only one trigger, open its settings and click **Probar trigger**. The isolated test does not activate other triggers. Pause, resume, or stop using the purple bar; stopping restores the editor scene. Use the full preview for dependencies, checkpoints, or end-of-level triggers.
- **Generador de curvas** stamps decorative pieces along an editable Bézier path. With one piece and tangent alignment, it stretches short segments and adapts their lengths around tighter turns. Lower quality produces fewer objects; the originals are preserved. Curve and keyframe paths support extra points with **Ctrl+click** and rejoin them with **Ctrl+Shift+click**. Press **?** in Editor Tools for short guides.

## Production workspace

- **Frame by Frame:** activate it from **Producción** and select native objects to show the collapsible timeline above the game's toolbar. **+ Frame** captures the current geometry, **Editar** reselects a clip's source objects, and **Actualizar** replaces its snapshot. Drag a clip to reposition it, drag either edge to adjust its length, or enter an exact duration. Scrub or play the preview, and open the isolated canvas for a larger view without changing the level.
- **Speed curves:** enable **Curva** and drag the control points above a clip to retime it. **Ctrl+click** a point to reset that clip to 1×. Later clips shift with the resulting duration while keeping their gaps. The monitor and exported triggers use the same timing.
- **Native frame export:** Toggle disables objects and collision; Alpha changes only opacity. Choose whether the first frame is visible before the launcher and whether the last one holds or hides. **Capas** and **Loop** are off by default. Enable **Capas** to place frames on separate editor layers or **Loop** to repeat the whole sequence indefinitely in the preview and the export. Export creates an undoable copy with a Spawn launcher and native delays. Original objects remain untouched.
- **Trigger Rotate 3D:** use horizontal or vertical Scale around a common pivot, or **Prisma · Gradient** to extrude a selected silhouette into projected native faces. Customize the front, back and sides, or use colors sampled from the art. The prism renders next to the selection; fine details depend on the silhouette resolution and native trigger budget.
- **Selection quick menu:** enable the right-click menu in **Ajustes** for shortcuts to native transforms and a grouped object inspector. Select an object type to see its instances, then jump to one in the editor.
- **Trigger values:** use the aligned Copy, Paste and Reset buttons next to supported trigger dialogs. The values refresh immediately, including for multi-edit of the same trigger type, without changing groups, targets, placement or activation wiring. Color and Pulse keep their original controls.
- **3D poses on the level:** in **Prisma · Poses 3D → Editar en lienzo**, or after **Importar malla** (OBJ, GLB or STL), use **+ Pose** or **Ctrl+click** to put a time marker on the level. Click a marker to recall its pose, or drag it to retime it. Move, rotate and scale the mesh separately. Native Gradient, Move and Spawn triggers start the sequence at the first pose.
- **Object exchange:** use **Compartir objetos** or the selection context menu to export .gdobj. Imports appear in the native Custom Objects tab. Include relevant triggers and gradient anchors, and check that group IDs don't collide in the destination level.
- **Shortcuts and last layer:** assign tool shortcuts from their gear buttons and bind native transformations in **Atajos nativos** or by right-clicking their buttons. Editor Tools remembers the active layer for each level.
- **Multitrack timeline:** capture keyframe takes with F6 and add them as separate tracks from **Producción**. Drag clips or resize their edges to adjust timing. Tracks support mute and edit lock, with a separate song waveform when local audio is available in a classic level. **Editar poses** opens the existing pose editor; use **Actualizar pista** to import an updated take. Preview the tracks together or export native triggers. Drafts belong to the current editor session; two active tracks cannot control the same object.
- **Trigger connections:** open a group from the selection or enter its ID. Follow the branches for activation, contained triggers, modifications, references and member objects. Click a card to center the editor, or **> G** to follow a connection. The tree shows static relationships; it does not evaluate conditional triggers.
- **Work bookmarks:** name the current camera and zoom, then return to it from the same level. Bookmarks are stored locally, never as objects in the level.
- **Native dialogs:** Color and Alpha make the panel translucent while you drag to preview supported visible objects. The temporary visual changes are restored on release or closure. The optional floating **Single Frame** control appears only for native objects with animation frames; **A** returns to automatic playback. Both behaviors can be disabled in mod settings.
- **Canvas controls:** the small eye above the Editor Tools button toggles the floating **Single Frame** controls without changing object animation settings. The layer opacity slider is narrower and aligned farther right beneath the native layer selector.
- **Object palette preview:** right-click a stock or saved object to inspect it in a larger, read-only viewer. Pan, zoom, and play, pause or scrub supported effects such as Color, Move, Rotate, Alpha and Toggle without running triggers in your level. Effects that require external groups or unsupported gameplay logic may be omitted.
- **Detail mode:** while inspecting a saved object, use **Detalle** to render its color layers, HSV, glow, particles and background in an isolated view. Supported shader effects are approximated on the viewer only; some gameplay-dependent effects are omitted. Closing the viewer releases its temporary render resources without writing files.
- **Selection inspector:** select one trigger or object, then open **Inspector por selección** in **Producción**. Browse targets, triggers that act on the selection, and group or color references without entering playtest. Click a result to inspect its group, layer and position before jumping to it or exploring its own links.
- **Panel appearance:** open **Ajustes** for live samples, color pickers, opacity, visibility and individual resets. **Bordes** adjusts outline color and transparency. In **Botones rápidos**, customize each background, icon, border and its opacity independently.
- **Downloaded Songs:** filter the native downloads browser by title, song ID or artist. The filter does not download anything and keeps the game's original song buttons.
