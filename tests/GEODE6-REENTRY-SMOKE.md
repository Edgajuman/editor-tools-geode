# Editor Tools 4.2.1 — in-game check

Use a copy of a level and one Editor Tools package at a time. Windows uses Geode 6.1+ and Android ARM64 uses Geode 6.2+; both target GD 2.2091. Do not test on an unsaved build.

## Re-entry and input

1. On Windows first test Editor Tools by itself, then with Editor Touch API v1.0.0-beta.12 + Tinker. Finally try with the original combination of mods. Note which combination reproduces a failure; do not change several mods between tests.
2. Edit a small level, save and exit, reopen it, then open a different level. Repeat at least ten times. On every entry click or box-select as soon as the editor is visible. Try Save and Play, followed by re-entering the editor. Mouse wheel zoom should still work with the compatibility setting enabled.
3. Repeat with a level containing animated references, many objects and Start Positions. The editor should respond before the reference pictures appear; the first reference refresh may come slightly later. If Windows is already under memory pressure, new editor reference previews can remain on the first frame. Saved reference files must not change.
4. Leave during an active curve drag and while a reference or prism preview is open. Verify that selection in the next editor works without restarting. On Android, verify native pinch and ordinary touch selection.

The two supplied reports hit near the same Editor Touch API beta.12 pinch code from the input dispatcher, with Tinker in both. The null read and invalid jump are not proof of an out-of-memory event. Windows compatibility mode suppresses the affected beta's legacy pinch callbacks; it does not modify or disable any other installed mod. Windows touchscreen users can turn this mode off in Editor Tools' Geode settings.

## Selection filter

- In editor pause, open **Filtro de selección**. Enter several object IDs, or temporarily deactivate the filter, select examples, and press **Coger tipos**. Resume the editor; test click, swipe box and Select All.
- Set RGB to a six-digit hex color or pick one object and press **Coger color**. For HSV capture an object with a known adjustment. Try base versus detail, additive versus multiplier, an ID plus color, and a filter that matches nothing. Disable it and confirm that the editor's original filter still behaves as before.
- Verify that applying an empty or invalid filter leaves the previous rule intact. Open a different level and confirm that the filter does not carry over.
- Enable the right-click menu in Editor Tools' settings. Select two distinct types and use **Filtrar por tipos seleccionados**, then box-select. Pick a single colored object and test **Tomar RGB** and **Tomar HSV** separately. A quick action replaces the previous rule; **Ajustar filtro** still allows combining criteria. With an active filter, deselect everything and open the context menu over the canvas to turn it off.

## Undo in menus

- Ctrl+Z steps back; Ctrl+Shift+Z or Ctrl+Y steps forward. Try Move, Rotate, Toggle, Alpha, Pulse, a color panel, object HSV, Edit Group, and level settings. Scrub a slider and verify one undo restores the value from before the drag. Check the fields in the popup and the saved level after reopening.
- For Edit Group, try adding/removing a group, Editor Layer 1/2, Z layer and Z order. For level settings, change mode/speed and a background, ground or font; test from the parent settings panel after closing a nested picker.
- Change a value in one menu, close it and open another. Ctrl+Z must not change the closed panel; on the canvas, native undo must still work. Heterogeneous trigger values, large group selections and menus without a supported state adapter are not recorded.
- In native **Edit Object**, switch between two color channels for the same part, then undo/redo and verify both the game object and palette reflect the change. Try color wheel, typed hex and opacity in the native Color and Alpha popups.
- Regression: open a native RGB channel from **Level Settings → Select Color** (no fade-time input). Change hue and press Ctrl+Z, Ctrl+Y, then Ctrl+Z again before accepting. Repeat from **Edit Object → Edit Color**. Compare with a **Color trigger** that does show a duration field: its fade time, opacity and RGB must undo separately and the result must persist after reopening.
- In **Ajustes**, **Bordes**, and **Botones rápidos**, drag an opacity slider twice and check two undo/redo steps. Also test color picker hex entry and undo inside the picker before confirming, then undo the accepted color from its parent settings menu. To undo an opacity change from the bar beneath the layer selector, move the pointer onto that bar; Ctrl+Z away from it must still be native canvas undo.
