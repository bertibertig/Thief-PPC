# Real hardware: the PowerBook G3 through macdbg

Thief PPC is tested on a PowerBook G3 Lombard (Mac OS 9.2.2, German
system, ATI Rage LT Pro) through **macdbg**
(`~/Coding/macppc-debug-interface`, see its `README.en.md`): MacDbgAgent
runs on the Mac, macdbg is an MCP server and CLI on Linux. Day-to-day
workflow: `.claude/skills/mac-hw-test/SKILL.md`.

## Host

1. macdbg checkout in `~/Coding/macppc-debug-interface` (another place:
   set `MACDBG_HOME` for `tools/machw.py` and `PYTHONPATH` in `.mcp.json`).
   Shell use without installing:
   `PYTHONPATH=~/Coding/macppc-debug-interface python3 -m macdbg CMD`.
2. `.mcp.json` in this repo starts the `macdbg` MCP server for Claude Code.
3. Target in `~/.config/macdbg/targets.json` (outside the repo; example in
   macdbg's `examples/targets.example.json`): `powerbook-g3-thief`, the
   PowerBook's LAN address, agent port 2121, password as `${VAR}` from the
   environment if one is set on the Mac.
4. Project (once):

   ```sh
   python3 -m macdbg project_add --name thief --target powerbook-g3-thief \
       --mac-dir "/Powerbook G3 OS922/Coding/ThiefMac" --app ThiefPPC \
       --repo ~/Coding/Thief-PPC --build retro68/build-german-debug/ThiefPPC.bin \
       --logs ThiefPPC-Debug.log THIEFAUTOTEST.log
   python3 -m macdbg projects
   ```

   The project also names `THIEFAUTOTEST.log` as its autotest log and
   `THIEFPROF.csv`, `THIEFTRACE.txt` as outputs (`project_edit`).

## Mac

1. MacDbgAgent (from macdbg's `dist/`, see its README for the first
   transfer) in the Startup Items folder of the System Folder
   ("Startobjekte"), so it starts with the Mac. macdbg keeps it up to date.
2. Open Transport (TCP/IP) configured; the Mac on the same LAN as the host.
3. Optional password in `MacDbgAgent Prefs` (System Folder/Preferences).
4. The Thief folder `/Powerbook G3 OS922/Coding/ThiefMac` holds the game
   data the port reads (`res/`, `miss*.mis`, `default.bnd`, `user.bnd`,
   the config files from `tools/port_cfg.sh`); the agent puts the app
   `ThiefPPC` and its logs and screenshots beside them.

RumpusFTP and LaunchAPPLServer are not needed; if LaunchAPPLServer still
runs it holds port 1984 (see Troubleshooting).

## Build and test

```sh
cmake -S retro68 -B retro68/build-german-debug \
  -DCMAKE_TOOLCHAIN_FILE="$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake" \
  -DTHIEF_INSTALL_DIR="$THIEF_INSTALL_DIR"
cmake --build retro68/build-german-debug -j

python3 tools/machw.py call status '{}'                  # Mac and agent up?
python3 tools/machw.py autotest tests/autotest/smoke.txt # scripted run, outputs in .hw-out/
python3 tools/machw.py run retro68/build-raveprobe/ThiefRaveProbe.bin \
  --fetch ThiefRave.log ThiefRave.ppm                    # a test app
python3 -m macdbg project_run                            # plain run: upload, launch, wait, logs
```

`-DTHIEF_PROFILE=ON` adds the frame profiler (`THIEFPROF.csv`). Runs have
no time limit. Results: `.hw-out/` (machw.py) and run records in
`.macdbg/runs/<id>/`; `run_mark` and `commit` add a Tested-on trailer.

## Troubleshooting

- `status` fails: Mac off, asleep or on another network; agent not in
  Startup Items. If the agent does not start after booting, the Finder is
  usually waiting for a server volume login: move the aliases out of
  `Systemordner/Server`.
- Port 1984 busy: LaunchAPPLServer still runs; quit it or let the agent
  take over (`python3 -m macdbg site --command "PREF launchappl_takeover 1"`).
- Game hangs: `app_quit --who ThiefPPC` (with `--force true` if needed);
  only when the Mac itself is frozen does the user have to restart it.
- Keys dead or mission missing: `default.bnd`/`user.bnd`, `miss1.mis` or
  `res/*.crf` missing in the Thief folder (`ls`, `put`).

## Security

Without a password the agent gives full file system access and starts
programs. Use it only on a trusted LAN, never exposed to the internet.
