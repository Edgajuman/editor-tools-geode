# Editor Tools for Geometry Dash

Pick pixels, reduce decorative builds, align and duplicate structures, animate with native keyframes, inspect selections in batches, manage reference layers, and preview your level with a camera you control. Editor Tools keeps the existing Color Picker palette and settings when you update.

## Download

Download **Editor Tools v2.3.3** in [Releases](https://github.com/Edgajuman/editor-tools-geode/releases) and choose the Windows x64 build that matches your game:

- Geometry Dash **2.2091** with **Geode 6.1.0 or newer compatible 6.x**.
- Geometry Dash **2.2081** with **Geode 5.x**.

Put the matching `.geode` file in `geode/mods` and restart the game. Replace the old Color Picker package if you had it installed; don't keep both files. Your saved palettes, settings and local art stay in place.

## Use the eyedroppers

1. Open **Editor Tools** with **F7** or the four-square button near the editor's utility controls, then choose **Color Picker**. F7 in a game menu opens the picker directly. Hover over the editor button to see your pinned tools; edit the pins in the main panel.
2. Choose **Gotero del juego** to temporarily hide the panel and pick a pixel in Geometry Dash. Choose **Gotero de Windows** to pick a visible window, then click a color inside that window. Both eyedroppers show a magnified pixel grid and mark the exact pixel beneath the cursor. Press **Space** to pick anywhere on the visible desktop, or **Esc** / right-click to cancel. The magnifier can be turned off in the mod settings. Exclusive fullscreen can hide the Windows overlay; use windowed or borderless mode if that happens.
3. The panel shows the sampled HEX and RGB. Select objects in the editor, choose **Base** or **Detalle**, and press **Aplicar**:
   - **Canal RGB** creates a new unused native color channel with the sampled RGB, and assigns it only to the chosen part of the selection.
   - **HSV** keeps each object's existing channel and fits the native HSV values to that channel's current color. It reports when the underlying color is approximate.

The last sample remains available when moving from a menu into the editor. **Revertir** restores the latest change to objects still in the editor that have not since had their color changed. It does not delete the recorded channel.

## Color library and selection preview

Every capture goes to **Biblioteca → Recientes**. **Fijar** or **Favorito +** saves a color separately from the rotating history. Click any swatch in the library to load it and reuse it in RGB or HSV. The library is stored locally.

The selection viewport shows the editor sprites before and after applying a color. Drag to pan; use **−**, **+**, and **Ajustar** to zoom or refit. Large selections show a partial preview; editor changes still act on the entire selection. The preview does not simulate gameplay, shaders, or active triggers.

## Optimize a copy

Select a structure and open **Optimizar**. Enter a reduction target and compare **Original** and **Resultado**. The optimizer inspects the selected sprites, rather than requiring a list of Pixel IDs. **Modo fiel** can merge matching filled rectangles, remove exact opaque duplicates, and drop a filled round piece fully covered by another compatible piece. A protected object, an active group, differently colored pieces or a potential draw-order change can prevent a merge.

**Modo ajuste visual** can additionally combine overlapping decorative shapes with a closely matching sampled silhouette. It is approximate and never used for collision. A solid block keeps its native object type; rectangular solids are merged only when their visible and collision rectangles coincide. Other gameplay objects are copied without reshaping, and triggers are omitted with a notice.

The percentage is a goal, not a guarantee. **Reducir** replaces only verified merges in place and cannot increase the object count. GD must create the full replacement before removing any originals. **Crear copia** adds a separate copy on the right and intentionally increases the level total. Undo with **Ctrl+Z**; replacing originals may take two native undo steps.

The strip and rectangle planner includes [Paimbnails' editor optimizer](https://github.com/FlozWerDev/Paimbnails/tree/8eafb63714a6b7d558b884a109c44b824554c189/src/features/editor-optimizer) by FlozWerDev under the [MIT license](resources/Paimbnails-MIT.txt). Only the geometry planner is included; the editor adapter and commit workflow belong to Editor Tools.

## Animate and simulate

1. Select the objects and press **F6** to capture the first pose. Move, rotate or scale them with the standard editor, then press F6 again. The recorded markers stay where you captured them. The record button next to Editor Tools also captures a pose once a take is open.
2. Open **Keyframe Studio** to change duration or easing, add signed full turns to a segment, preview, or close the path. The familiar pose list remains the default. Choose **Linea de tiempo** for the optional advanced timeline and select poses by time; the duration editor still controls the selected segment. Turn on **Editar curvas** and drag the green handles. **Ctrl + click** the path to split a segment in place, then drag its gold point or either pair of handles. **Ctrl + Shift + click** a gold point to rejoin its segments. Splits change the path controls without adding poses or changing timing. **Poses fantasma** shows neighboring poses and is off by default.
3. Choose **Crear triggers** to restore the actors to the initial pose and place native keyframes and a Keyframe Animation trigger in the level. The starting trigger must be crossed by the player or activated through native triggers. The animation itself does not require the mod. See the [Geometry Dash Editor Guide](https://www.robtopgames.com/files/GDEditor.pdf#page=92) for native trigger options.

In **Physics Studio**, set gravity, launch velocity, bounce, friction, and duration. Ground, blocks and native ramps can each be enabled or disabled. **Giro** adds angular motion and changes the rebound on impact. **Vuelco** is off by default: enable it to have a body tip and keep falling when its center of mass extends past its support. The simulator estimates each piece's weight from its hitbox area and treats the selection as one rectangular rigid body, so irregular silhouettes are approximate. Moving obstacles and live physics are not simulated.

Export uses native keyframes for translation and native Rotate triggers for each change in angle, with a shared start trigger and an invisible center marker (hidden by an Alpha trigger). Use the generated Spawn trigger to start the complete animation. Rotating animations previously exported as keyframes alone need to be generated again from the original selection.

## Patterns, beat guides and templates

- **Generador de patrones:** repeat a selection around its center or a point you mark in the editor. Change the start/end radii to make a spiral, or choose **Animar órbita** to prepare a native keyframe take. **Repetir sobre una curva** places evenly spaced copies along the current take, with optional tangent orientation. **Cuadricula** creates a centered row/column pattern with adjustable spacing. Compare the layout first; creating copies is undoable.
- **Marcadores de ritmo:** enter the BPM, first beat time and subdivisions. Show beat guides at the song positions in a classic level, and optionally quantize new pose timings. The BPM is entered manually.
- **Plantillas:** save curves, timing, turns and transforms as a named local template. Select matching objects in another level and load it as a new animation draft, without reusing group IDs.
- **Inspector de triggers:** open the log next to the amber controls or from the tools panel. Filter recent activations by name, ID or group. Select an event to center the editor on it.
- **Inspeccion por lotes:** summarize selected object IDs, native editor layers, group counts, bounds, rotation and scale, updating live as the selection changes. **Distribuir objetos** also includes one-click alignment of object centers on either axis.
- **Curvar objetos:** select a row of blocks, spikes or decorations, then click **Tomar selección**. Use **Ctrl + click** on the curve for extra segments and drag the gold points or green handles to shape it. Return to the panel to apply. Use **Orientar con la curva** to turn pieces along the curve. The tool moves the originals; Ctrl+Z undoes the operation.

## Local objects and editor playback

- In **Objetos locales**, import PNG, JPEG or animated GIF up to 2048 × 2048 and 5 MB (up to 180 GIF frames). GIFs with transparency are supported. The separate **Assets Reference** tool also imports image/GIF guides and sampled video frames; these reference layers are visible in the editor only and do not become gameplay art. **Capas de referencia** manages each reference's visibility, opacity and stacking order. **Capas onion** docks a strip of per-layer opacity bars on the left edge of the editor, as a temporary preview; it restores original opacity on playtest and when leaving the editor, and never writes those preview values into the level. Edit, move, resize or delete placed pieces independently; use the editor's normal save to keep them with the level. Art and animations stay on your PC and do not ship with the level, even though native collision objects do.
- During a playtest, click the lock beside the playtest controls for a camera that doesn't follow the player. Drag the canvas with the left mouse button or use the editor's original position slider. Zoom with the wheel, **Ctrl +/−**, or the on-screen **+/−** controls.
- The amber preview button runs the level with the editor open. It uses the native song time-to-position mapping in classic levels, skips hazards, gravity/vehicle portals and orbs, and supports pause and stop. Use its separate time slider to seek; the preview rebuilds trigger state before resuming. Platformer levels do not have a fixed song route and do not support time seeking. Events that require input or skipped gameplay interactions will not fire.
- While previewing the song in the editor, click the pause button near the music control. Resume there without starting the song over.
- To see only one trigger, open its settings and click **Probar trigger**. The isolated test does not activate other triggers. Pause, resume, or stop using the purple bar; stopping restores the editor scene. Use the full preview for dependencies, checkpoints, or end-of-level triggers.
- **Distribuir objetos** is not a window any more: turn it on from the editor dock and two native sliders appear over the selection, so spacing changes live while you drag. It also aligns selection centers on X or Y. **Generador de curvas** stamps a decorative selection along an editable Bezier path with a density control; the originals are preserved. Curve and keyframe paths support additional split points with Ctrl-click and handle edits; use Ctrl+Shift-click on a knot to join segments. Press **?** in Editor Tools for short guides. UI layout editing and audio pulse are provided separately by [Interface Studio](https://github.com/Edgajuman/interface-studio-geode).

The eyedropper samples the displayed pixel, including its blending and effects. The applied channel is the exact recorded RGB; a sprite's texture, blending, transparency and level effects can make its final appearance differ. The Windows picker can't sample content hidden behind other windows or protected by Windows. There is no background recording, screenshot storage, network access, or telemetry.
