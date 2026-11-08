# m3.1 — Training mission's world rep loaded on the PowerBook (2026-11-08)

![The reference at the test positions of the training mission](thiefref-test-positions.png)

The port loads `miss1.mis` with reconstructed code: the tag file library
(`Tech/tagfile`, with the hash set from `Tech/cpptools`) opens the
mission, the world rep loader (`Dark/wrloop.cpp`, `wrbsp.cpp`) reads the
`WR` chunk into the portal cells, BSP tree and light tables, and
`ComputeCellForLocation` (`Dark/wrfunc.cpp`) finds the cell of a point.
**The picture above is the Windows reference (thiefref), not the port**:
the named test positions (`tests/locations/miss1.txt`) the renderer is
compared at. m3.1 has no renderer (black screen after the briefing); the
port's pictures start with [m3.2](../m3.2/).

New test tooling for single places of a mission, the same in both:

- **Reference** (`tools/thiefref.sh`): `goto LOC` (free camera through
  DromEd's `player_cam_load`), `where [NAME]` (`player_cam_save`, adds a
  named position), `cmd TEXT` (console commands such as `add_hp 0`,
  `ai_aware_of_player`), `hold KEY SECONDS` (walking),
  `THIEFREF_AT=LOC` (the player really starts there: moved player start
  in the game copy's mission).
- **Port** (`Dark/PortDebug.cpp`): `ppc_mission=N` (straight into a
  mission), `ppc_location=x,y,z,h,p,b`, script commands `goto` and
  `where`; `tools/machw.py autotest --mission N --at LOC`.
- `tools/thiefcam.py` turns position names into camera files, config
  lines and moved-start missions.

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, build
`retro68/build-german-debug`:

```sh
python3 tools/machw.py autotest tests/autotest/m3_1.txt --mission 1 --at big_hall
```

Verified:

- **PowerBook**: `result=pass`; world rep 1104 cells, 11,759 polygons
  (6067 drawn, 5700 portals), 3512 BSP nodes, 139 lights, read in 294 ms
  (file opened in 4 ms). Player start (object 5) in cell 750; the test
  positions `big_hall`, `hall_east`, `archery_yard` in cells 629, 842,
  1102, a point outside the world in cell -1
  ([log](powerbook-m3_1.log)).
- **Host** (`tests/host/wr_test.cpp` against `tests/host/wr_test_ref.py`):
  all 17 missions give identical numbers: every block of the tag file read
  to its end, cells, BSP nodes, lights, light/cell pairs, bytes read up
  to the editor's CSG database, polygons, lightmap bytes, a sum over all
  vertices, and the start cell (the port's BSP walk against a test of
  every cell's planes).
- **thiefref**: `goto` and `where` round-trip the position exactly;
  `THIEFREF_AT=big_hall` starts the player there (camera 5.62 above the
  floor after landing) and walking works (`hold w 1.5`: 11.8 units).
