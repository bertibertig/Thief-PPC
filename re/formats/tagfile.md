# Tag files (.mis, .gam, .cow, .sav)

Status 2026-11-07: read by `tools/tagfile.py` (all 17 missions and
`dark.gam`); the engine's reader is the tech library `tagfile` (DromEd
1.37 module list). All values little-endian.

## File

| Offset | Size | Field |
|---|---|---|
| 0x000 | 4 | offset of the table of contents |
| 0x004 | 4+4 | file version major, minor (0.1 in every Thief Gold file) |
| 0x00C | 256 | zero |
| 0x10C | 4 | 0xDEADBEEF |
| 0x110 | | first chunk |

Table of contents: `count` (u32), then `count` entries of 20 bytes:
`name[12]` (zero padded), `offset` (u32, of the chunk header), `size`
(u32, of the data without header).

## Chunk

24-byte header, then `size` bytes of data:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 12 | name, same as in the TOC |
| 0x0C | 4 | version major |
| 0x10 | 4 | version minor |
| 0x14 | 4 | zero |

Chunks are ordered by the writer, not by name; readers look them up in the
TOC. `miss1.mis` has 490 chunks, `dark.gam` 379.

## Chunk families (names as stored)

- `P$<Prop>`: property tables, entries `obj (s32), size (u32), data`.
  Concrete objects have positive ids, archetypes negative.
  `P$Position` v2.65558: data 22 bytes = position (3 f32), cell (s16),
  hint (s16), facing bank, pitch, heading (u16 each, 65536 = 360°).
- `L$<Link>` / `LD$<Link>`: link tables and link data.
  `L$PlayerFac` entries: link id (u32), source (s32), destination (s32),
  flavor (u16); the source is the start point of the mission (`miss1.mis`:
  object 5, at 28.5/6.5/6.0, heading 208°).
- `WR` (v0.23): world representation, see `wr.md`.
- `TXLIST` (v1.0): textures of the mission, see `txlist.md`.
- `ScrModules`: the OSM script modules the mission loads (`miss1.mis`:
  `miss01`).
- `FILE_TYPE` (v0.1): the partitions the file holds, u32 (`miss1.mis`
  0x31900, `dark.gam` 0x40200; `dbfile.cpp`, see findings "Database
  files, file variables, quest data, difficulty").
- `GAM_FILE`, `MAP_FILE`, `MIS_FILE` (v0.1): the file a part is in, a
  256-byte zero-padded name (`miss1.mis`: `GAM_FILE` = `dark.gam`).
- `QUEST_DB` (mission) / `QUEST_CMP` (campaign), v0.1 exactly: quest
  entries until the block ends, each `len` (s32, the name's length with
  its NUL), the name, `value` (s32). `miss1.mis`: `map_min_page` 1,
  `map_max_page` 1, `goal_state_0` 0, `goal_visible_0` 1.
- File variables (`cFileVar`): one block per variable, named by its
  descriptor, the structure raw (little-endian fields).
- Others seen and not yet decoded: `BRLIST`, `MultiBrush`, `ObjVec`,
  `AIPATH`, `ROOM_DB`, `PHYS_SYSTEM`, `PLAYER`, `TXTPAT_DB`, `OBJ_MAP`.
