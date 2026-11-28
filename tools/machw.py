#!/usr/bin/env python3
"""Drive the PowerBook through macdbg (MacDbgAgent) from the shell.

    machw.py call TOOL '{"json": "args"}' [TOOL ARGS ...]   # raw macdbg tool calls
    machw.py autotest tests/autotest/smoke.txt              # scripted run
             [--mission N] [--at LOC]                       # straight into a
                                                            # mission/position
    machw.py run BINARY.bin [--fetch FILE ...]              # run a test app,
                                                            # fetch its outputs

`autotest` is macdbg's `project_autotest` for the project `thief`: it
uploads the script and an options.cfg naming it into the project's Mac folder,
deletes old logs/screenshots there, uploads and launches the build through the
agent (optionally recording the Cam Link at the same time), waits until the
app quits, then downloads ThiefPPC-Debug.log, THIEFAUTOTEST.log, THIEFPROF.csv, THIEFTRACE.txt and every screenshot the script took (as PNG)
into --out, and restores the bundle's normal options.cfg. Exit code 0 means
the script reported result=pass. A run record goes to .macdbg/runs/.

Target, Mac folder, logs: `python3 -m macdbg projects` (config
~/.config/macdbg/targets.json, outside the repo). macdbg lives in
$MACDBG_HOME (default ~/Coding/macppc-debug-interface).
"""

import argparse
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MACDBG_HOME = os.path.expanduser(os.environ.get("MACDBG_HOME", "~/Coding/macppc-debug-interface"))
sys.path.insert(0, MACDBG_HOME)
try:
    from macdbg import config, ops  # noqa: E402
    from macdbg import ops_autotest  # noqa: E402
except ImportError:
    sys.exit(f"macdbg not found in {MACDBG_HOME} (set MACDBG_HOME)")

PROJECT = "thief"
APP = "ThiefPPC"


def run_call(args):
    pairs = args.calls
    for index in range(0, len(pairs), 2):
        arguments = json.loads(pairs[index + 1]) if index + 1 < len(pairs) else {}
        spec = ops.OPS.get(pairs[index])
        if spec is None:
            print(f"unknown macdbg tool {pairs[index]} (python3 -m macdbg --help)")
            continue
        if "project" in spec.params:
            arguments.setdefault("project", PROJECT)
        elif "target" in spec.params and args.machine:
            arguments.setdefault("target", args.machine)
        try:
            print(json.dumps(spec.func(**arguments), indent=1, default=str))
        except Exception as error:  # noqa: BLE001 - report and go on, like the MCP would
            print(f"error: {type(error).__name__}: {error}")


def project_and_target(args):
    p = config.project(PROJECT)
    return p, config.target(args.machine or p["target"])


def run_binary(args):
    """Runs a test app (e.g. retro68/RaveProbe) from the Thief folder and fetches
    the files it writes next to itself; .bmp pictures also as PNG."""
    p, t = project_and_target(args)
    out = ops_autotest.run_and_fetch(t, p, os.path.abspath(args.binary), args.fetch, args.out,
                                     args.max_wait, progress=lambda text: print(text, flush=True))
    print(json.dumps(out, indent=1))
    return 0


def run_autotest(args):
    build_dir = os.path.abspath(args.build)
    binary = os.path.join(build_dir, APP + ".bin")
    if not os.path.isfile(binary):
        sys.exit(f"missing {binary}; build first")
    overrides = ops_autotest.parse_overrides(args.set)
    # Test hooks (Dark/PortDebug.h): the game's command line.
    switches = []
    if args.mission:
        switches.append(f"ppc_mission={args.mission}")
    if args.hardware:
        switches.append("game_hardware=1")
    if args.game_size:
        switches.append(f"game_screen_size={args.game_size}")
    if args.at:
        import subprocess
        line = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "thiefcam.py"), "line",
                               f"miss{args.mission or 1}", args.at], capture_output=True, text=True, check=True)
        switches.append(f"ppc_location={line.stdout.strip()}")
    if switches:
        overrides.append(("command_line", " ".join(switches)))
    if args.video_device:
        os.environ["MACDBG_VIDEO_DEVICE"] = args.video_device
    p, t = project_and_target(args)
    if not os.path.isfile(os.path.join(build_dir, APP + " Bundle", "options.cfg")):
        p.setdefault("options", "retro68/options.cfg")
    print(ops.OPS["agent_update"].func(target=t["id"]))
    result = ops_autotest.run_autotest(t, p, os.path.abspath(args.script), binary, overrides,
                                       args.out, args.max_wait, args.capture,
                                       progress=lambda text: print(text, flush=True))
    print(result.get("log_tail", ""), end="")
    print(f"result: {result['result']} ({result.get('end')}, {result.get('seconds')} s)")
    if result.get("crash"):
        print("crash:", json.dumps(result["crash"], indent=1))
    print(f"outputs in {result['out']} (run {result['run']})")
    if result["ok"]:
        return 0
    return 2 if result["result"].startswith(("no ", "freeze")) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--machine", "--target", dest="machine", default=None,
                        help="macdbg target (default: the project's)")
    commands = parser.add_subparsers(dest="command", required=True)
    call = commands.add_parser("call", help="raw macdbg tool calls")
    call.add_argument("calls", nargs="+", help="TOOL JSON [TOOL JSON ...]")
    autotest = commands.add_parser("autotest", help="run a script on the Mac")
    autotest.add_argument("script")
    autotest.add_argument("--build", default=os.path.join(ROOT, "retro68", "build-german-debug"))
    autotest.add_argument("--out", default=os.path.join(ROOT, ".hw-out"))
    autotest.add_argument("--set", action="append", default=[], metavar="KEY=VALUE",
                          help="extra options.cfg entries, e.g. skip_intros=1")
    autotest.add_argument("--mission", type=int, default=0,
                          help="straight into mission N (ppc_mission, Dark/PortDebug.h)")
    autotest.add_argument("--hardware", action="store_true",
                          help="the RAVE renderer (game_hardware=1; PowerBook only)")
    autotest.add_argument("--game-size", metavar="W,H",
                          help="the game mode's picture: 640,480, 800,600 or 1024,768 (game_screen_size)")
    autotest.add_argument("--at", metavar="LOC",
                          help="camera at a test position after loading (tools/thiefcam.py name or x,y,z,h,p,b)")
    autotest.add_argument("--capture", type=int, default=0, metavar="SECONDS",
                          help="record the Cam Link in parallel")
    autotest.add_argument("--video-device", default="/dev/video0")
    autotest.add_argument("--max-wait", type=int, default=900, metavar="SECONDS",
                          help="how long the app may run before it counts as hung")
    run = commands.add_parser("run", help="run a test app and fetch its output files")
    run.add_argument("binary")
    run.add_argument("--fetch", nargs="*", default=[], metavar="FILE")
    run.add_argument("--out", default=os.path.join(ROOT, ".hw-out"))
    run.add_argument("--max-wait", type=int, default=300, metavar="SECONDS")
    args = parser.parse_args()
    if args.command == "call":
        run_call(args)
        return 0
    if args.command == "run":
        return run_binary(args)
    return run_autotest(args)


if __name__ == "__main__":
    sys.exit(main())
