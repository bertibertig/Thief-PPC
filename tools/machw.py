#!/usr/bin/env python3
"""Drive the PowerBook through the classic-mac-hardware MCP from the shell.

    machw.py call TOOL '{"json": "args"}' [TOOL ARGS ...]   # raw MCP tool calls
    machw.py autotest tests/autotest/smoke.txt              # scripted run
             [--mission N] [--at LOC]                       # straight into a
                                                            # mission/position
    machw.py run BINARY.bin [--fetch FILE ...]              # run a test app,
                                                            # fetch its outputs

`autotest` uploads the script and an options.cfg naming it, deletes old
logs/screenshots on the Mac, runs the build through LaunchAPPL (optionally
recording the Cam Link at the same time), then downloads ThiefPPC-Debug.log,
THIEFAUTOTEST.log, THIEFPROF.csv and every screenshot the script took (as PNG)
into --out, and restores the bundle's normal options.cfg. Exit code 0 means
the script reported result=pass.

The MCP server reads the machine list (with the FTP password) from
~/.config/classic-mac-hardware/machines.json itself; this tool takes only the
Mac's LaunchAPPL address from that file.
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MCP_COMMAND = ["uvx", "--with", "mcp<2", "--from",
               "git+https://github.com/matthewdeaves/classic-mac-hardware-mcp",
               "classic-mac-hardware-mcp"]
REMOTE_OUTPUTS = ["/ThiefPPC-Debug.log", "/THIEFAUTOTEST.log", "/THIEFPROF.csv", "/THIEFTRACE.txt"]


class McpError(RuntimeError):
    pass


class Mcp:
    def __init__(self):
        env = dict(os.environ)
        env.setdefault("MACHINES_CONFIG", os.path.expanduser(
            "~/.config/classic-mac-hardware/machines.json"))
        self.process = subprocess.Popen(
            MCP_COMMAND, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL, env=env, text=True)
        self.next_id = 0
        self.request("initialize", {"protocolVersion": "2024-11-05", "capabilities": {},
                                    "clientInfo": {"name": "machw", "version": "1"}})
        self.send({"jsonrpc": "2.0", "method": "notifications/initialized", "params": {}})

    def send(self, message):
        self.process.stdin.write(json.dumps(message) + "\n")
        self.process.stdin.flush()

    def request(self, method, params):
        self.next_id += 1
        self.send({"jsonrpc": "2.0", "id": self.next_id, "method": method, "params": params})
        while True:
            line = self.process.stdout.readline()
            if not line:
                raise McpError("MCP server exited")
            reply = json.loads(line)
            if reply.get("id") == self.next_id:
                if "error" in reply:
                    raise McpError(reply["error"].get("message", str(reply["error"])))
                return reply["result"]

    def call(self, tool, check=True, **arguments):
        result = self.request("tools/call", {"name": tool, "arguments": arguments})
        text = "\n".join(item.get("text", "") for item in result.get("content", []))
        if check and result.get("isError"):
            raise McpError(f"{tool}: {text}")
        return text

    def close(self):
        self.process.stdin.close()
        self.process.wait(timeout=10)


def run_call(args):
    mcp = Mcp()
    try:
        pairs = args.calls
        for index in range(0, len(pairs), 2):
            arguments = json.loads(pairs[index + 1]) if index + 1 < len(pairs) else {}
            print(mcp.call(pairs[index], check=False, **arguments))
    finally:
        mcp.close()


def build_options(base_path, script_name, overrides):
    lines = []
    keys = {}
    with open(base_path, encoding="latin-1") as handle:
        for line in handle:
            line = line.rstrip("\r\n")
            key = line.split("=", 1)[0].strip()
            if line and not line.startswith(("#", ";")) and "=" in line:
                keys[key] = len(lines)
            lines.append(line)
    for key, value in [("autotest", script_name)] + overrides:
        if key in keys:
            lines[keys[key]] = f"{key}={value}"
        else:
            keys[key] = len(lines)
            lines.append(f"{key}={value}")
    # Retro68's stdio reads LF files as they are (options.cfg is LF).
    return "\n".join(lines) + "\n"


def remote_shots(mcp, machine):
    listing = mcp.call("list_directory", machine=machine, path="/")
    return re.findall(r"\s(\S+\.bmp)$", listing, re.MULTILINE)


def launchappl_path():
    toolchain = os.environ.get("RETRO68_TOOLCHAIN")
    if not toolchain:
        env = os.path.join(ROOT, "local.env")
        if os.path.exists(env):
            with open(env, encoding="utf-8") as handle:
                for line in handle:
                    if line.startswith("RETRO68_TOOLCHAIN="):
                        toolchain = line.split("=", 1)[1].strip().strip('"')
    path = os.path.join(toolchain or "", "bin", "LaunchAPPL")
    if not os.path.exists(path):
        sys.exit(f"LaunchAPPL not found ({path}); set RETRO68_TOOLCHAIN in local.env")
    return path


def launchappl_host(machine):
    with open(os.path.expanduser("~/.config/classic-mac-hardware/machines.json"), encoding="utf-8") as handle:
        return json.load(handle)[machine]["launchappl"]["host"]


def launch(machine, binary, max_wait, attempts=30, pause=30):
    """Runs the app with LaunchAPPL itself, connected until the app quits. The
    MCP's execute_binary kills its client after 45 s, and LaunchAPPLServer then
    refuses connections for 8-12 minutes (docs/findings.md). A refused start
    (the client dies of SIGPIPE, exit -13) is retried."""
    command = [launchappl_path(), "-e", "tcp", "--tcp-address", launchappl_host(machine), binary]
    for attempt in range(1, attempts + 1):
        try:
            run = subprocess.run(command, cwd=tempfile.gettempdir(), timeout=max_wait,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        except subprocess.TimeoutExpired:
            return f"LaunchAPPL still connected after {max_wait} s; the app may hang on the Mac"
        if run.returncode != -13:
            return f"LaunchAPPL exit {run.returncode} (attempt {attempt})"
        print(f"LaunchAPPL refused (attempt {attempt}/{attempts}); waiting {pause} s")
        time.sleep(pause)
    return "LaunchAPPL refused every attempt"


def run_autotest(args):
    build_dir = os.path.abspath(args.build)
    binary = os.path.join(build_dir, "ThiefPPC.bin")
    base_options = os.path.join(build_dir, "ThiefPPC Bundle", "options.cfg")
    if not os.path.isfile(binary):
        sys.exit(f"missing {binary}; build first")
    if not os.path.isfile(base_options):
        base_options = os.path.join(ROOT, "retro68", "options.cfg")
    script_name = os.path.basename(args.script)
    if len(script_name) > 31:
        sys.exit("script name must fit HFS (31 characters)")
    overrides = [tuple(item.split("=", 1)) for item in args.set]
    # Test hooks (Dark/PortDebug.h): the game's command line.
    switches = []
    if args.mission:
        switches.append(f"ppc_mission={args.mission}")
    if args.hardware:
        switches.append("game_hardware=1")
    if args.game_size:
        switches.append(f"game_screen_size={args.game_size}")
    if args.at:
        line = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "thiefcam.py"), "line",
                               f"miss{args.mission or 1}", args.at], capture_output=True, text=True, check=True)
        switches.append(f"ppc_location={line.stdout.strip()}")
    if switches:
        overrides.append(("command_line", " ".join(switches)))
    os.makedirs(args.out, exist_ok=True)
    for name in os.listdir(args.out):
        if name.endswith((".png", ".log", ".csv", ".mp4")):
            os.remove(os.path.join(args.out, name))

    staging = tempfile.mkdtemp(prefix="machw-")
    options_path = os.path.join(staging, "options.cfg")
    with open(options_path, "w", encoding="latin-1", newline="") as handle:
        handle.write(build_options(base_options, script_name, overrides))
    script_path = os.path.join(staging, script_name)
    with open(args.script, encoding="latin-1") as source, \
            open(script_path, "w", encoding="latin-1", newline="") as target:
        target.write("".join(line.rstrip("\r\n") + "\n" for line in source))

    mcp = Mcp()
    capture = None
    machine = args.machine
    try:
        print(mcp.call("test_connection", machine=machine).splitlines()[0])
        for remote in REMOTE_OUTPUTS + ["/" + name for name in remote_shots(mcp, machine)]:
            mcp.call("delete_files", check=False, machine=machine, path=remote)
        mcp.call("upload_file", machine=machine, local_path=options_path, remote_path="/options.cfg")
        mcp.call("upload_file", machine=machine, local_path=script_path,
                 remote_path="/" + script_name)
        if args.capture:
            capture = subprocess.Popen(
                ["ffmpeg", "-loglevel", "error", "-y", "-f", "v4l2", "-framerate", "30",
                 "-video_size", "1024x768", "-i", args.video_device, "-t", str(args.capture),
                 "-an", "-c:v", "libx264", "-preset", "ultrafast", "-crf", "18",
                 os.path.join(args.out, "capture.mp4")])
        print(launch(machine, binary, args.max_wait))
        for remote in REMOTE_OUTPUTS:
            mcp.call("download_file", check=False, machine=machine, remote_path=remote,
                     local_path=os.path.join(args.out, remote.lstrip("/")))
        for shot in remote_shots(mcp, machine):
            local = os.path.join(staging, shot)
            mcp.call("download_file", machine=machine, remote_path="/" + shot, local_path=local)
            png = os.path.join(args.out, shot[:-4] + ".png")
            subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", local, png], check=True)
        mcp.call("upload_file", machine=machine, local_path=base_options,
                 remote_path="/options.cfg")
    finally:
        mcp.close()
        if capture is not None:
            capture.wait()
        shutil.rmtree(staging, ignore_errors=True)

    log_path = os.path.join(args.out, "THIEFAUTOTEST.log")
    if not os.path.isfile(log_path):
        print("no THIEFAUTOTEST.log: the app did not start the script (crash or old build?)")
        return 2
    with open(log_path, encoding="latin-1") as handle:
        log = handle.read().replace("\r", "\n")
    print(log, end="")
    print(f"outputs in {args.out}")
    return 0 if "result=pass" in log else 1


def run_binary(args):
    """Runs a test app (e.g. retro68/RaveProbe) from the Thief root and fetches
    the files it writes next to itself; .ppm/.bmp pictures also as PNG."""
    os.makedirs(args.out, exist_ok=True)
    mcp = Mcp()
    try:
        print(mcp.call("test_connection", machine=args.machine).splitlines()[0])
        for name in args.fetch:
            mcp.call("delete_files", check=False, machine=args.machine, path="/" + name)
        print(launch(args.machine, os.path.abspath(args.binary), args.max_wait))
        for name in args.fetch:
            local = os.path.join(args.out, name)
            print(mcp.call("download_file", check=False, machine=args.machine,
                           remote_path="/" + name, local_path=local).splitlines()[0])
            if name.endswith((".ppm", ".bmp")) and os.path.isfile(local):
                subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", local,
                                local.rsplit(".", 1)[0] + ".png"], check=False)
    finally:
        mcp.close()
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--machine", default="powerbook-g3-thief")
    commands = parser.add_subparsers(dest="command", required=True)
    call = commands.add_parser("call", help="raw MCP tool calls")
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
    if args.command == "run":
        return run_binary(args)
    if args.command == "call":
        run_call(args)
        return 0
    return run_autotest(args)


if __name__ == "__main__":
    sys.exit(main())
