# OpenSCAD to plate (CrashSlicer)

`scad_to_plate.py` renders an OpenSCAD file and puts the mesh on a running CrashSlicer's plate through
the MCP server (`tools/mcp/`). Running it again with the same name reloads that object in place. An agent
drives it through the `scad-to-plate` skill (`.claude/skills/scad-to-plate/SKILL.md`), and a person can
run it from a shell.

It needs OpenSCAD (the Nightly build renders with Manifold, in well under a second for these parts) and a
CrashSlicer started with `--mcp` or with Preferences > AI features > MCP server on.

```
python tools/scad/scad_to_plate.py --list-parts
python tools/scad/scad_to_plate.py hinge -D length=60 -D knuckles=7 --screenshot hinge.png
python tools/scad/scad_to_plate.py my_bracket.scad
```

Before rendering it reads the active printer's nozzle diameter and the process's layer height and passes
them to OpenSCAD as `nozzle` and `layer_height`. The library parts are the SCAD Workbench plugin's
(`scad_workbench/scad/parts/` in its repository), and size their clearances from
them (`fit_gap()` and BOSL2's `$slop` in `_common.scad`). That folder and the vendored BOSL2 are on
`OPENSCADPATH` while it renders, so any `.scad` file can `include <_common.scad>` or `include <BOSL2/std.scad>`.

Rendered STLs go to `%LOCALAPPDATA%\OrcaSlicer-scad\<name>.stl`. Reload from disk needs that path, so
the object keeps pointing at it.

## SCAD Workbench plugin

The same workflow as a Python plugin with a docked panel lives in its own repository, `scad-workbench`
(a checkout beside this one is where `scad_to_plate.py` finds the parts library; `SCAD_WORKBENCH_DIR`
names another). Its README covers the plugin itself.

CrashSlicer ships it: wheels in `resources/plugins/` are installed into `orca_plugins` at startup the first
time, and again when a newer version ships. The `[bundled_plugins]` section of the app config records the
version installed, so a plugin the person uninstalled stays uninstalled and a newer copy they installed
themselves is kept. To ship a new version, build it in the plugin's repository
(`python build_wheel.py --out <this repo>/resources/plugins`) and delete the old wheel here.

When the plugin is active, `scad_to_plate.py` renders through its panel (`window.scadWorkbench`, called with
the MCP `webview_run_javascript` tool), so a part an agent makes can be edited in the panel; the
`scad-to-plate` skill documents the calls.
