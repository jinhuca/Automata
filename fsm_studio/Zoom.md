# Panel zoom

Independent zoom in/out for the text-heavy panels, so their content can be made
larger or smaller without touching the rest of the window or the canvas.

Two regions are zoomable, each with its own level:

1. **Left control pane** — the Build / Style / Log tabs in the FSM Studio window.
   One level is shared across all three tabs.
2. **Knowledge browser** — the master/detail view (topic list + article) in the
   Knowledge (Help) window.

Zoom scales **everything** in the region together — fonts, spacing and controls —
not just the text. Inner scroll areas keep working, so taller content still
scrolls at any level. The graph canvas keeps its own separate zoom and is not
affected.

## How to use

- **Ctrl + mouse wheel** over the panel — wheel up zooms in, down zooms out.
  Plain wheel (no Ctrl) still scrolls the panel as before, and clicks/drags on
  the controls are unaffected.
- **Ctrl + =** / **Ctrl + +** — zoom in.
- **Ctrl + -** — zoom out.
- **Ctrl + 0** — reset to 100 %.

The level is clamped to 60 %–250 % and steps by ~1.1× per notch/press. A small
percentage badge appears briefly in the corner after each change. Each region's
level is remembered across sessions.

## How it works

The feature is one reusable component, `qml/ZoomPane.qml`:

- It lays its content out in a logical area of `size / zoom` and then scales that
  up by `zoom` to fill the pane. Because the content is laid out at native
  resolution and only the result is scaled, text stays crisp and re-wraps
  naturally instead of needing a horizontal scrollbar.
- A frontmost catcher item handles **Ctrl + wheel** and lets every other wheel
  event (and all mouse/touch input) fall through to the content below, so the
  Build form's hover-scroll and all controls behave unchanged.
- Public API: `zoom`, `minZoom`, `maxZoom`, `step`, and
  `zoomIn()` / `zoomOut()` / `resetZoom()`.

Wiring:

- `qml/VisualizerWindow.qml` wraps the Build/Style/Log `StackLayout` in one
  `ZoomPane` (`leftZoomPane`); the keyboard shortcuts and the `panels` settings
  group's `leftZoom` alias live there.
- `qml/KnowledgePage.qml` wraps the master/detail `SplitView` in a `ZoomPane`
  (`kZoomPane`); its level persists through the `knowledgeFsm` settings group.

## Notes

- Because the whole Knowledge `SplitView` scales, at higher zoom the fixed-width
  topic list takes a slightly larger share of the window. Drag the split handle
  to taste; the position is persisted.
- `ZoomPane` only imports `QtQuick`, so it can be reused by the sibling
  `pda_studio` if the same feature is wanted there.
