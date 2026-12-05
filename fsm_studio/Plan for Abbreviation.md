# Implementation Plan — State & Symbol Abbreviations (display aliases)

Implements the feature described in [`Abbreviation.md`](Abbreviation.md): let users give
states and edge symbols short **display aliases** that replace the full text **on the canvas
only**, with the full↔abbrev key shown under the legend (same toggle as the legend).

Confirmed scope decisions:
- **UI-only.** No change to `FsmDefinition`, `FsmMachine`, or the `fsm::dfa`/NFA backend. The
  automaton's identity stays the full name/symbol everywhere (run logic, C++/DOT export, build).
- **Both states and edge symbols** get abbreviations.
- **Two editing surfaces:** a text area in the Build panel (creation-time) **and** inline fields
  on the on-canvas selection panes (modify). Both edit the same source-of-truth maps.

---

## 1. Data model (single source of truth on the 2D `GraphView`)

All view-state overrides already live on `graph` (the 2D `GraphView`) and are serialized through
`exportState()`/`importState()` — e.g. `stateColors`, `stateSizes`, `actionAngle`
([`qml/GraphView.qml`](fsm_visualizer/qml/GraphView.qml#L336-L377), `#L671-L741`). Add two
parallel maps there, keyed by the **canonical full name/symbol**:

```qml
property var stateAbbrev: ({})    // full state name  -> abbreviation (non-empty)
property var symbolAbbrev: ({})   // full symbol       -> abbreviation (non-empty)
```

These are plain JS objects (not QVariantMap Q_PROPERTYs), so there is no getter-storm concern —
mutate by **reassigning** the property and bumping `rev` (the existing pattern used by
`setSelectedStateSize`/`applySelectedStateColor`, `#L353-L362`).

Why on `graph` and not per-view or in the backend: abbreviations are view-agnostic document data,
and the session autosave already persists `graph.exportState()` (see §6). The 3D view **reads**
these same maps rather than keeping its own copy (§5.4).

### Helpers to add on `gv`

```qml
// Display text (abbrev if defined & non-empty, else the full identity).
function stateLabel(name) { var a = stateAbbrev[name];  return (a && a.length) ? a : name; }
function symbolLabel(sym) { var a = symbolAbbrev[sym];  return (a && a.length) ? a : sym; }

// Legend rows: [{ abbrev, full }], sorted by abbrev. Depend on rev for reactivity.
function stateAbbrevList()  { /* iterate stateAbbrev, keep non-empty, sort */ }
function symbolAbbrevList() { /* iterate symbolAbbrev, keep non-empty, sort */ }
```

**Reactivity note:** bindings that must refresh when a map changes should read `gv.rev` as a
dependency, matching the rest of the file, e.g. `text: (gv.rev, gv.stateLabel(name))`. Every setter
does `rev++` so labels, legend, and the text areas all re-evaluate.

### Setters with uniqueness validation (requirement 4)

```qml
// Returns "" on success, or an error string the caller surfaces.
function setStateAbbrev(name, abbrev) { … }
function setSymbolAbbrev(sym, abbrev) { … }
```

Rules:
- Empty/whitespace → **clear** the entry (fall back to full name).
- Abbrev equal to the full name → treat as clear (no-op alias).
- **Unique within its kind:** reject if another state (resp. symbol) already uses that abbrev.
- Trim surrounding whitespace; keep it short but do not hard-cap length (the label already elides).
- On reassign: build a fresh object copy, set/delete the key, assign, `rev++`.

Cross-kind collisions (a state abbrev equal to a symbol abbrev, or an abbrev equal to some *full*
name) are allowed but worth a soft warning (§4) — they don't break identity, only readability.

---

## 2. On-canvas display (2D)

1. **State node label** — [`qml/GraphNodes2D.qml`](fsm_visualizer/qml/GraphNodes2D.qml#L67-L76),
   change `text: nodeItem.model.name` → `text: (nodes.gv.rev, nodes.gv.stateLabel(nodeItem.model.name))`.
   Keep the existing `width`/`elide` so a long abbrev still stays inside the circle. Selection,
   active-highlight, drag, accept-ring all key off `model.name` (identity) and are untouched.
   The hover banner already shows the **full** name (`hoverInfo = model.name`, `#L85-L92`), so the
   full text stays one hover away — satisfies "display-only."

2. **Transition symbol label** —
   [`qml/GraphEdgeLabels2D.qml`](fsm_visualizer/qml/GraphEdgeLabels2D.qml#L31-L38), change
   `text: lblBox.modelData.symbol` → `text: (labels.gv.rev, labels.gv.symbolLabel(lblBox.modelData.symbol))`.
   The hover info string (`#L42-L43`) keeps the full `from —symbol→ to`.

3. **Label de-overlap width** — `labelLayout()` in
   [`qml/GraphView.qml`](fsm_visualizer/qml/GraphView.qml#L838-L839) estimates each chip's width
   from `t.symbol` length. Use the **displayed** length (`symbolLabel(t.symbol)`) so spacing matches
   what's drawn.

4. **SVG export** — `exportSvg()` draws node/edge text from `e.name` / `td.symbol`
   ([`qml/GraphView.qml`](fsm_visualizer/qml/GraphView.qml#L1024-L1041)). It should match the
   canvas → use `stateLabel`/`symbolLabel` there too. (PNG export is a live grab, so it already
   reflects abbreviations.)
5. **C++/DOT export** (`FsmViewModel::exportCpp/exportDot`) must stay on full names — they operate
   on the definition and never see these maps, so **no change** is correct.

---

## 3. Legend section (requirement 3 — under the legend, same toggle)

The legend lives in the already-toggled `legendPane`
([`qml/Overlay2D.qml`](fsm_visualizer/qml/Overlay2D.qml#L120-L149)); anything added inside it is
automatically gated by `gv.showLegend`. After the four fixed rows, append an abbreviations block
that is `visible` only when entries exist:

```
──────────────                (thin separator, only if any abbrevs)
AC  –  Ablation Completion     }  Repeater over gv.stateAbbrevList()
CD  –  Cool Down               }
tOK –  temperature OK          }  Repeater over gv.symbolAbbrevList() (optional subtle tag/heading)
```

Match the mockup in [`DesignMockup/Abbreviation.png`](fsm_visualizer/../DesignMockup/Abbreviation.png):
monospace-ish `ABBR - Full Name`, muted colour (`gv.paneTextMuted`), 12px, same `legendCol` spacing.
Because `legendPane` sizes to `legendCol`, it grows to fit automatically. Consider distinguishing
state vs symbol rows with a tiny trailing tag or a one-line sub-heading.

---

## 4. Build-panel text areas (creation-time entry)

In the Build tab form ([`qml/VisualizerWindow.qml`](fsm_visualizer/qml/VisualizerWindow.qml#L695-L712),
right after "State actions"), add **two** `TextArea`s styled exactly like the existing ones
(Frame + ScrollView + TextArea):

- **"State abbreviations  (full name = abbrev — one per line)"**
- **"Symbol abbreviations  (symbol = abbrev — one per line)"**

Two separate boxes (not one) so parsing is unambiguous when a state and a symbol share text.

**Critical wiring difference from the other form fields:** these are **not** passed to
`ctl.build(...)` and are **not** part of `documentData().definition`. They are the editable
projection of `graph.stateAbbrev` / `graph.symbolAbbrev`. This needs **two-way sync** (the other
boxes are one-way form→build), so:

- `TextArea.text` binds to a serializer that depends on `rev`, e.g.
  `text: (graph.rev, graph.stateAbbrevText())` where `stateAbbrevText()` renders
  `full = abbrev\n…`. So inline edits (§5) re-render the box.
- Parse back on **`editingFinished`** (focus loss), not per-keystroke, to avoid fighting the user.
  Parse each `full = abbrev` line, call `setStateAbbrev/ setSymbolAbbrev`, and collect any
  validation errors.
- Guard with a `_abbrevSyncing` flag so re-serialization after a parse doesn't loop.

**Validation feedback:** reuse the existing warnings affordance. Either append to the build
warnings strip or show a small red hint line under the box listing rejected entries
("duplicate abbrev 'AC' — ignored"; "unknown state 'Foo' — ignored"). Unknown left-hand names
(not in `ctl.states`/`ctl.symbols`) are ignored with a note.

Do **not** route these through `markModified()` via `onTextChanged` the way the definition fields
do; instead the maps live in `exportState()`, whose changes already fire `graph.changed()` →
modified/autosave. (Verify no double-prompt.)

---

## 5. Inline editing on the selection panes (modify path)

### 5.1 State — extend the existing selection pane
`selPane` ([`qml/Overlay2D.qml`](fsm_visualizer/qml/Overlay2D.qml#L213-L242)) already appears when
`gv.selectedState !== ""`. Add a compact `TextField` row: label `abbrev`, bound to
`gv.stateAbbrev[gv.selectedState]`, committing via `gv.setStateAbbrev(selectedState, text)` on
`editingFinished`. Red border + tooltip if the setter returns an error; revert on reject.

### 5.2 Symbol — new minimal pane for a selected edge
There is currently **no** edge selection pane — selecting an edge only reveals drag handles
(`selectedKey`, [`qml/GraphView.qml`](fsm_visualizer/qml/GraphView.qml#L327-L331)). Add a small pane
mirroring `selPane`, `visible` when `gv.selectedKey !== "" && gv.selectedKey !== gv.startKey`,
showing the edge's **symbol** and an abbrev `TextField` bound to `gv.symbolAbbrev[symbol]`.
Editing it updates the alias for that symbol **everywhere** it appears (correct — abbrev is
per-symbol, not per-edge). Derive the symbol from `selectedKey` (format `from\u001fsymbol\u001fto`)
or track a `selectedSymbol`.

### 5.3 Selection is already mutually exclusive
`selectState()` clears `selectedKey` and vice-versa (`#L350`, labels `onClicked` `#L57`), so the two
panes never show together. No extra work.

### 5.4 3D parity
3D has its own node labels ([`qml/GraphNodes3D.qml`](fsm_visualizer/qml/GraphNodes3D.qml#L57)),
edge labels, and a parallel legend ([`qml/Overlay3D.qml`](fsm_visualizer/qml/Overlay3D.qml#L120-L131),
toggle `showLegend3d`). Keep one source of truth: expose a reference so the 3D view reads the 2D
maps, wired in [`qml/VisualizerWindow.qml`](fsm_visualizer/qml/VisualizerWindow.qml) where both
`graph` and `graph3d` are created (e.g. `graph3d.abbrevSource: graph`, then
`stateLabel`/`symbolLabel` helpers on the 3D side delegate to it). Then:
- 3D node label `text: node.modelData` → `stateLabel(node.modelData)`.
- 3D edge labels → `symbolLabel(...)`.
- Add the same abbreviations block to the 3D legend.

If 3D parity risks scope creep, ship 2D first (§2–§5.2) and do 3D as a fast follow — the shared-map
design makes it additive.

---

## 6. Persistence

- **Document + session:** add `stateAbbrev` and `symbolAbbrev` to `exportState()` and
  `importState()` ([`qml/GraphView.qml`](fsm_visualizer/qml/GraphView.qml#L671-L741)). This single
  change covers **both** paths: `documentData().view` (file save/load,
  [`VisualizerWindow.qml`](fsm_visualizer/qml/VisualizerWindow.qml#L296-L338)) **and**
  `autosaveSession()` which stores `graph.exportState()` as `v2` (`#L426-L441`). No new top-level
  document block needed. Bump nothing else; `version: 1` stays (additive, backward compatible —
  older files simply have no maps → empty).
- **Reset/replace flows** must clear or reconcile the maps:
  - `clearDocument()` (`#L353`) → clear both maps.
  - `convertToDfa()` (`#L100-L113`) renames states to `{q0|q1}` subset names → the old state keys no
    longer match; clear `stateAbbrev` (symbols survive, so keep `symbolAbbrev`).
  - `openDefinition()` / examples (`#L117-L123`) → clear both (examples may later ship their own).
- **Rename handling / orphan pruning:** these maps are keyed by full name, exactly like
  `stateColors`/`stateSizes`, which silently orphan a key when a state is renamed in the form.
  Match that behaviour (orphans never match, so they're harmless), and optionally prune on rebuild:
  in `rebuildNodes()` (`#L648`) / `refreshTransList()` drop `stateAbbrev` keys not in `ctl.states`
  and `symbolAbbrev` keys not in `ctl.symbols`, so the text areas stay tidy. Keep pruning behind the
  same `changed()` suppression used during `_applying`/reflow to avoid spurious "modified".

---

## 7. Build order & verification

1. **Model + helpers** (§1) and **persistence** (§6 exportState/importState) — nothing visible yet.
2. **2D display** (§2): node + edge labels, de-overlap width, SVG. Smoke test: add a map entry via
   console/temporary button → canvas shows abbrev, hover shows full name.
3. **Legend** (§3).
4. **Inline panes** (§5.1, §5.2).
5. **Build-form text areas** (§4) with two-way sync + validation.
6. **Reset/convert/examples reconciliation** (§6).
7. **3D parity** (§5.4).
8. Build (Qt 6 MinGW + Ninja per repo setup) and manual pass:
   - Define abbrevs both ways; confirm they agree.
   - Duplicate abbrev rejected with a message.
   - Save → reload file; restart app (session) → abbrevs persist.
   - C++/DOT export still emit **full** names; PNG/SVG show abbrevs.
   - Rename a state → its abbrev orphans/prunes without error.
   - Toggle legend (`◉`) hides/shows the abbrev block.

## Out of scope (per spec: "keep it on UI side for now")
- No `FsmDefinition`/`FsmMachine`/backend changes.
- Abbreviations never affect run logic, matching, or code/DOT export.
- Not a uniqueness constraint on the automaton itself — only on the display aliases within each kind.
