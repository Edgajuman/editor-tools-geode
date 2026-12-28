# Editor Tools 4.2.0 — manual regression checklist

## Dialog isolation

- On Windows, open Icon Gallery and Online Guide dialogs outside the editor. Repeat after playing a level and after opening and closing an editor. Editor Tools trigger buttons must never appear there.
- On Windows with NinKaz's Editor Utils 1.6.2 enabled, open and close Move or Rotate at least 20 times, using OK and Escape. There should be only one Hide UI toggle per popup and it must still work when dragging a slider. Open a text dialog or Icon Gallery afterward to make sure no trigger controls appear there.
- Select multiple Move triggers with different targets. Copy from a single Move and paste into the selection. Check numbers, sliders, checkbox state and easing before closing. Reopen to verify the saved settings and original targets. Repeat with Rotate, Alpha and Reset; check Color and Pulse still have their native clipboard actions.
- Test from the main Edit Object button and through other editor entry points. The clipboard is one aligned Copy, Paste, Reset strip, never three independently placed controls. At a very short resolution it may become a horizontal strip. The eye remains separate.

## Appearance, credits and updates

- Select animated water and hide and show the Single Frame control with the small eye beside the workspace button. Reopen the editor and check the setting persists.
- Switch Clásico, Contorno, Duotono, Sólido and Técnico. Check the canvas, workspace and trigger action icons after reopening a trigger. Compare Eye, Copy and 3D to confirm the atlas renders the correct tile. In Botones rápidos, edit Probar este trigger and independently edit a pinned tool.
- Pause without waiting for an editor timer. The credits button should be visible beneath the right-side column, aligned to Settings and below Tinker if installed. The update icon is present only when the API reports a version newer than the one installed.
- Open Editor Tools from editor pause with vanilla settings and with Tinker. Check it does not cover a pause action, that all five cards have the correct name and link, and that the native profiles open by account ID. If the game has not loaded a profile yet, the card shows an initial instead of a guessed avatar.
- In a build older than the latest public release, open an editor and verify the notice appears once, the pause link opens the exact tag, and reentering does not repeat the notice. With a higher tag, verify the notice reappears. Check that muting popups leaves the pause link, turning off checks disables the indicator, and no popup appears in gameplay, a native modal or an editor playtest.
- Recheck on Android ARM64 (Geode 6.2.0 or newer), including touch activation and external links.
