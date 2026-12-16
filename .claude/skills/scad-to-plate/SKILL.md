---
name: scad-to-plate
description: Use when someone asks to design, model, make or tweak a printable part (a bracket, clip, hinge, button, box, knob, mount, adapter, spacer...) and see it in CrashSlicer/OrcaSlicer. Writes OpenSCAD, renders it and puts it on the running slicer's plate over MCP, then iterates on what the screenshot shows. CrashSlicer-only.
---

# Design a part with OpenSCAD and put it on the plate

The loop: write a `.scad` file, run `tools/scad/scad_to_plate.py` on it, look at the screenshot it saves,
change the file or its `-D` values, run it again. A second run with the same name reloads that object in
place, so the person keeps where they put it.

## Before the first part

1. OpenSCAD must be installed (`openscad.com` on Windows; the Nightly build, for its fast Manifold engine).
2. A slicer must be running with its MCP server on. Use the person's own app if it has
   Preferences > AI features > MCP server on; the script finds it through the normal datadir. Otherwise
   start one and pass its session file:

   ```
   set ORCA_MCP_SESSION=%TEMP%\orca_session.json
   python tools/mcp/orca_mcp.py launch --bin <path to orca-slicer.exe>
   ```
   then add `--session %TEMP%\orca_session.json` to every `scad_to_plate.py` call.

## Each iteration

```
python tools/scad/scad_to_plate.py <file.scad | part name> [-D var=value ...] [--name NAME] --screenshot <png>
```

- It reads the active printer's `nozzle` diameter and the process's `layer_height` and passes them in as
  variables. `-D` values win over them.
- It prints JSON: the STL path, the render time, OpenSCAD's warnings, `imported` or `reloaded`, and the
  object's size on the plate. Read the warnings and the size, then **look at the screenshot** before
  saying the part is right.
- A new object is followed by an Arrange of the current plate (`--no-arrange` to skip it). `--new` adds a
  copy instead of reloading. `--render-only` makes the STL without touching the slicer.
- `--list-parts` lists the parametric parts in the SCAD Workbench repository's `scad_workbench/scad/parts/`
  (a `scad-workbench` checkout beside this repository, or the one `SCAD_WORKBENCH_DIR` names).
  They are listed by category (fasteners, brackets, mechanisms...); a part is named by its file name alone. Start from one when it fits the
  request: `python tools/scad/scad_to_plate.py hinge -D length=60 -D knuckles=7`.

## With the SCAD Workbench plugin

When the person's slicer has the SCAD Workbench plugin active, the script renders through it on its own
(the JSON says `"via": "SCAD Workbench"`). The part then appears in the plugin's panel with a form for its
values, and the person can select it later and press Edit selected to carry on by hand. The reply's
`ignored` lists `-D` names the code has no parameter for, with the real names in `text`: fix the name and
run again rather than reporting the part done. `--no-workbench` renders without the plugin. Code that
includes files of its own (not library files or BOSL2) is always rendered by the script.

Without Python on the side, an agent can call the same API through the MCP tools: run the action
`plugin_script_action:Open SCAD Workbench:<plugin key>` (`action_list` has it), find the panel's webview ref in
`widget_list`, and call `webview_run_javascript` with `target` set to it:

- `scadWorkbench.parts()`: the library, `[{id, title, description, mine, category, category_title}]`: the built-in parts, then the
  person's own (`mine: true`, ids `my:<name>`), which `describe` and `render` take like any other.
- `scadWorkbench.describe(part)`: returns a request id; its result has `params` (name, value, type, range,
  group) and `source`.
- `scadWorkbench.render({part | source, name, values, as_new})`: returns a request id. Name a library part,
  or send your own code as `source`; the same `name` again reloads that object in place.
- `scadWorkbench.save({name, source, description, overwrite})`: returns a request id. Saves code as one of
  the person's own parts, `my:<name>`. Do it only when they ask to keep a part for later. A taken name is
  refused (`exists: true`) unless `overwrite` is true; ask before replacing their part.
- `scadWorkbench.result(id)`: `{done: false}` until the plugin replies, then `{done, ok, text, object, size,
  action, warnings, ignored, nozzle, layer_height}`, or `ok: false` with OpenSCAD's error in `text`.

The call is refused as Busy while the plugin's own import or arrange runs; try again after a moment.

Keep the person's own `.scad` files where they asked, or in their project folder; to keep a part in their
gallery, use `scadWorkbench.save`. Never write to the SCAD Workbench repository's `scad_workbench/scad/parts/` unless they
want a new built-in part.

## Writing printable OpenSCAD

- Units are mm. Put the part on the bed: its lowest point at Z = 0, its largest flat face down.
- Start with `include <_common.scad>`: it declares `nozzle` and `layer_height` and gives `fit_gap()`, the
  gap between surfaces that must not fuse (moving parts, print-in-place joints). Use `nozzle * 0.25` for a
  press fit.
- Expose every dimension a person might change as a top-level variable with a `// comment` saying what it
  is and its unit, so a change is a `-D` and not an edit. Write them as OpenSCAD Customizer parameters
  (`width = 30; // [5:1:100]`, groups as `/* [Size] */`, before the first module): the SCAD Workbench builds
  its form from them.
- Walls at least `2 * nozzle`; avoid overhangs steeper than 45° and unsupported bridges over ~10 mm unless
  the person accepts supports.
- `_common.scad` sets `$fa`/`$fs` from the nozzle, so curves are as fine as the printer can show; leave them.
- A print-in-place mechanism must render as separate bodies. If the parts touch anywhere, they fuse.

## Saying what was done

Report the part's size, the variables it exposes, and what to change for the next iteration. Mention any
warning OpenSCAD gave. Do not claim it fits or moves until it has been printed: the script only shows it
renders and lands on the plate.
