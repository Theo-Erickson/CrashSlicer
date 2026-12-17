#!/usr/bin/env python3
"""Render an OpenSCAD file and put the result on a running OrcaSlicer's plate over MCP.

    python tools/scad/scad_to_plate.py part.scad [-D width=40 -D "label=\"A\""] [--name NAME]
    python tools/scad/scad_to_plate.py --list-parts

The first run imports the mesh. A later run with the same --name (default: the file's stem) re-renders to
the same file and reloads that object in place, so its position, rotation and settings are kept.

Before rendering, the active printer and process are read and passed to OpenSCAD as variables, so a part
can size its clearances for the machine it will print on:

    nozzle        nozzle diameter of extruder 1, mm
    layer_height  the process's layer height, mm

OrcaSlicer must be running with its MCP server on (`--mcp`, or Preferences > AI features > MCP server).
The connection is found through the datadir (--datadir, default the normal one) or a session file written
by tools/mcp/orca_mcp.py launch (--session).

When the SCAD Workbench plugin is installed and active, the part is rendered by the plugin instead, through
its panel's agent API (window.scadWorkbench, reached with webview_run_javascript). The part then has the
plugin's record, so a person can select it and use Edit selected, and the plugin passes the printer's values
itself. Code that includes files of its own, --no-machine and --no-workbench render here as before.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "mcp"))
from orca_mcp import McpError, OrcaMcp  # noqa: E402

# The library is the SCAD Workbench plugin's, which ships it with BOSL2. The plugin has its own repository:
# SCAD_WORKBENCH_DIR names a checkout of it, or one beside this repository's folder is used.
WORKBENCH_DIR = os.environ.get("SCAD_WORKBENCH_DIR") or os.path.join(HERE, "..", "..", "..", "scad-workbench")
SCAD_DIR = os.path.join(WORKBENCH_DIR, "scad_workbench", "scad")
PARTS_DIR = os.path.join(SCAD_DIR, "parts")
OUT_DIR = os.path.join(os.environ.get("LOCALAPPDATA") or os.path.expanduser("~/.cache"), "OrcaSlicer-scad")


def library_parts():
    """The library's parts, {name: (category folder, file)}. The plugin keeps each category in a folder of
    parts/ (helpers, named `_*`, stay at the top); a name is a part's file name, whatever its folder."""
    found = {}
    for folder in [""] + sorted(os.listdir(PARTS_DIR)) if os.path.isdir(PARTS_DIR) else []:
        path = os.path.join(PARTS_DIR, folder)
        if folder.startswith(("_", ".")) or not os.path.isdir(path):
            continue
        for f in sorted(os.listdir(path)):
            if f.endswith(".scad") and not f.startswith("_") and f[:-5] not in found:
                found[f[:-5]] = (folder, os.path.join(path, f))
    return found


def find_openscad(explicit):
    if explicit:
        return explicit
    for name in ("openscad.com", "openscad"):  # openscad.com is the Windows console front end
        found = shutil.which(name)
        if found:
            return found
    for root in (os.environ.get("ProgramFiles", ""), os.environ.get("ProgramFiles(x86)", "")):
        for folder in ("OpenSCAD (Nightly)", "OpenSCAD"):
            path = os.path.join(root, folder, "openscad.com")
            if os.path.isfile(path):
                return path
    sys.exit("OpenSCAD not found: install it or pass --openscad PATH")


def connect(args):
    if args.session:
        with open(args.session, encoding="utf-8") as f:
            s = json.load(f)
        return OrcaMcp(port=s["port"], token=s["token"])
    return OrcaMcp.from_datadir(args.datadir)


def first_value(value):
    """A setting's value as OrcaSlicer writes it: a vector comes back as "0.4,0.4" or a list."""
    if isinstance(value, list):
        value = value[0]
    return float(str(value).split(",")[0])


def machine_vars(orca):
    out = {}
    for type_, key in (("printer", "nozzle_diameter"), ("process", "layer_height")):
        try:
            reply = orca.call("settings_get", type=type_, keys=[key], include_meta=False)
            items = reply.get("items") or reply.get("settings") or []
            item = items[0] if isinstance(items, list) else items.get(key)
            out["nozzle" if key == "nozzle_diameter" else key] = first_value(item["value"])
        except (McpError, KeyError, IndexError, TypeError, ValueError) as e:
            print(f"note: could not read {key} ({e}); the part's default is used", file=sys.stderr)
    return out


def scad_literal(value):
    return json.dumps(value) if isinstance(value, str) else repr(value)


def render(openscad, scad, out, defines):
    cmd = [openscad, "--backend", "Manifold", "--export-format", "binstl", "-o", out]
    for k, v in defines.items():
        cmd += ["-D", f"{k}={v}"]
    cmd.append(scad)
    t = time.time()
    # any .scad, wherever it lives, can `include <_common.scad>` or `use <hinge.scad>`
    env = dict(os.environ, OPENSCADPATH=os.pathsep.join(filter(None, [PARTS_DIR, SCAD_DIR, os.environ.get("OPENSCADPATH")])))
    proc = subprocess.run(cmd, capture_output=True, text=True, env=env)
    log = (proc.stdout + proc.stderr).strip()
    if proc.returncode != 0 or not os.path.isfile(out):
        sys.exit(f"OpenSCAD failed ({proc.returncode}):\n{log}")
    warnings = [line for line in log.splitlines() if "WARNING" in line or "ERROR" in line]
    return time.time() - t, warnings


def scad_value(text):
    """A -D value as the plugin's form holds it: a number, bool or list when it reads as JSON, else text."""
    try:
        return json.loads(text)
    except ValueError:
        return text.strip('"')


def own_includes(source):
    """include/use targets that are neither library files nor BOSL2: the plugin renders a copy of the code in
    its own folder, where these would not resolve."""
    import re
    return [t for t in re.findall(r"^\s*(?:include|use)\s*<([^>]+)>", source, re.M)
            if not os.path.isfile(os.path.join(PARTS_DIR, t)) and not os.path.isfile(os.path.join(SCAD_DIR, t))]


class Workbench:
    """The SCAD Workbench panel's agent API, or None from open() when the plugin is not active."""

    ACTION = "plugin_script_action:Open SCAD Workbench:{key}"

    def __init__(self, orca, ref):
        self.orca, self.ref = orca, ref

    @classmethod
    def open(cls, orca):
        plugin = next((p for p in orca.call("plugin_list").get("plugins", [])
                       if p.get("name") == "SCAD-Workbench" and p.get("status") == "Activated"), None)
        if plugin is None:
            return None
        orca.call("view_set", tab="prepare")
        orca.call("action_run", action=cls.ACTION.format(key=plugin["key"]))
        for _ in range(40):  # the panel's page loads after the action returns
            _, text = orca.call_with_text("widget_list", target="main", max_nodes=3000)
            for line in "\n".join(text).splitlines():
                if "webview" in line and "[" in line:
                    ref = line.split("[", 1)[1].split("]", 1)[0]
                    wb = cls(orca, ref)
                    try:
                        if wb.js("typeof window.scadWorkbench") == "object":
                            return wb
                    except McpError:
                        pass
            time.sleep(0.5)
        return None

    def js(self, code):
        for _ in range(240):  # refused as Busy while the plugin's own import or arrange job runs
            try:
                return self.orca.call("webview_run_javascript", code=code, target=self.ref).get("result")
            except McpError as e:
                if "Busy" not in str(e):
                    raise
                time.sleep(0.5)
        raise RuntimeError("OrcaSlicer stayed busy")

    def render(self, job, timeout=300):
        rid = self.js(f"scadWorkbench.render({json.dumps(job)})")
        deadline = time.time() + timeout
        while time.time() < deadline:
            r = self.js(f"scadWorkbench.result({json.dumps(rid)})")
            if r and r.get("done"):
                return r
            time.sleep(0.5)
        raise RuntimeError(f"SCAD Workbench did not answer within {timeout} s")


def find_object(orca, name):
    for plate in orca.call("object_list").get("plates", []):
        for obj in plate.get("objects", []):
            if obj.get("name") in (name, name + ".stl"):
                return obj
    for obj in orca.call("object_list").get("outside", []) or []:
        if obj.get("name") in (name, name + ".stl"):
            return obj
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("scad", nargs="?", help="the .scad file, or a part name from --list-parts")
    ap.add_argument("-D", dest="defines", action="append", default=[], metavar="VAR=VALUE",
                    help="override a variable, as OpenSCAD's -D does (repeatable)")
    ap.add_argument("--name", help="object name on the plate (default: the file's stem)")
    ap.add_argument("--new", action="store_true", help="always add a new object, never reload")
    ap.add_argument("--no-arrange", action="store_true", help="do not arrange the plate after adding a new object")
    ap.add_argument("--no-machine",action="store_true", help="do not pass nozzle/layer_height")
    ap.add_argument("--render-only", action="store_true", help="render the STL, do not touch OrcaSlicer")
    ap.add_argument("--screenshot", metavar="PNG", help="save a screenshot of the 3D view afterwards")
    ap.add_argument("--openscad", help="path to openscad(.com)")
    ap.add_argument("--datadir", help="OrcaSlicer datadir whose running app to use")
    ap.add_argument("--session", help="session file from tools/mcp/orca_mcp.py launch")
    ap.add_argument("--list-parts", action="store_true", help="list the bundled parametric parts")
    ap.add_argument("--no-workbench", action="store_true",
                    help="render here even when the SCAD Workbench plugin is active")
    args = ap.parse_args()

    if args.list_parts:
        for part, (category, path) in library_parts().items():
            with open(path, encoding="utf-8") as fh:
                first = fh.readline().lstrip("/ ").strip()
            print(f"{category or 'other':<14} {part:<22} {first}")
        return
    if not args.scad:
        ap.error("give a .scad file or a part name")

    scad = args.scad
    parts = library_parts()
    if not os.path.isfile(scad) and scad in parts:
        scad = parts[scad][1]
    scad = os.path.abspath(scad)
    name = args.name or os.path.splitext(os.path.basename(scad))[0]
    os.makedirs(OUT_DIR, exist_ok=True)
    out = os.path.join(OUT_DIR, name + ".stl")

    orca = None if args.render_only else connect(args)
    library_part = any(os.path.abspath(path) == scad for _, path in parts.values())
    with open(scad, encoding="utf-8") as f:
        source = f.read()
    if orca and not (args.no_workbench or args.no_machine or own_includes(source)):
        wb = Workbench.open(orca)
        if wb is not None:
            values = {k.strip(): scad_value(v.strip()) for k, _, v in (d.partition("=") for d in args.defines)}
            r = wb.render({"part": os.path.splitext(os.path.basename(scad))[0] if library_part else "",
                           "source": "" if library_part else source, "name": name, "values": values,
                           "as_new": args.new})
            result = {"via": "SCAD Workbench", **{k: r.get(k) for k in (
                "ok", "text", "name", "object", "action", "size", "seconds", "warnings", "ignored", "nozzle",
                "layer_height", "code_error") if k in r}}
            if r.get("ok") and args.screenshot:
                orca.call("view_set", canvas="3d", camera="fit_objects")
                orca.call("window_screenshot", target="canvas", save_path=os.path.abspath(args.screenshot),
                          overwrite=True, include_image=False)
                result["screenshot"] = os.path.abspath(args.screenshot)
            print(json.dumps(result, indent=2))
            sys.exit(0 if r.get("ok") else 1)
    defines = {}
    if orca and not args.no_machine:
        defines.update({k: scad_literal(v) for k, v in machine_vars(orca).items()})
    for d in args.defines:  # the caller's values win over the machine's
        k, _, v = d.partition("=")
        defines[k.strip()] = v.strip()

    secs, warnings = render(find_openscad(args.openscad), scad, out, defines)
    result = {"stl": out, "render_seconds": round(secs, 2), "defines": defines, "warnings": warnings}

    if orca:
        existing = None if args.new else find_object(orca, name)
        if existing is not None:
            orca.call("object_reload_from_disk", object_ids=[existing["id"]])
            result["action"] = "reloaded"
        else:
            orca.call("project_import", paths=[out], silent=True)
            result["action"] = "imported"
            if not args.no_arrange:  # an import lands at the plate's centre, on top of what is there
                orca.call("app_wait", **{"for": "idle"})
                orca.await_job(orca.call("object_arrange", plates="current"))
        orca.call("app_wait", **{"for": "idle"})
        obj = find_object(orca, name)
        result["object"] = obj and {k: obj.get(k) for k in ("id", "name", "size", "bounding_box") if k in obj}
        if args.screenshot:
            orca.call("view_set", canvas="3d", camera="fit_objects")
            orca.call("window_screenshot", target="canvas", save_path=os.path.abspath(args.screenshot),
                      overwrite=True, include_image=False)
            result["screenshot"] = os.path.abspath(args.screenshot)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
