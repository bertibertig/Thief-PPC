# Link blocks (Relations, L$, LD$)

Status 2026-11-11: read and written by the port's link system
(`retro68/Dark/linkman.cpp`, `linkstor.cpp`); `tests/host/link_test.cpp`
loads every relation of `dark.gam` and `miss1.mis`. Chunks of a tag file
(`tagfile.md`). All values little-endian.

## LinkID

| Bits | Field |
|---|---|
| 0..15 | index in the partition |
| 16..19 | partition: 0 both ends abstract, 1 the rest |
| 20..31 | flavor (relation ID, signed; negative: the inverse relation) |

Version 1 blocks (`L$` major 1) carried a 14-bit signed index only; the
loader puts such a link in partition 0 or 1 by its ends.

## Relations (version 1.0)

The relation names in ID order, from ID 1: 32 bytes each, zero padded.
The flavor of the file's links is an index into this list. On load,
`cLinkManager::load_relation_ids` 0x004EC140 maps each name to the
running relation of that name, once for each partition that the load
message covers (0x200 abstract → partition 0, 0x1000 mission → 1,
0x800 terrain → 2). `RemapOnLoad` 0x004EC010 uses that map.
`save_relation_ids` 0x004EC0B0 writes the names.

## L$\<relation\> (version 2.\<relation version\>)

The tag is "L$" + the first 9 characters of the name. The minor version
is the relation's `sRelationDesc.version`. If the file's version
differs, a block older than `oldest` (or `version` when `oldest` is 0)
is skipped; major 0 counts as minor 0. Each record is 14 bytes:

| Offset | Size | Field |
|---|---|---|
| 0x0 | 4 | LinkID (file flavor) |
| 0x4 | 4 | source (s32) |
| 0x8 | 4 | destination (s32) |
| 0xC | 2 | flavor (s16, file ID) |

Load (`cBaseLinkStore::Load` 0x004ECEA0) works in these steps:
1. It remaps both ends (`OBJ_MAP`).
2. It skips a link whose ends do not exist, or whose ends both lie
   outside the load partition.
3. It gives the link the running relation's flavor.
4. A link whose ID is taken gets a new ID. The link map records this
   for `LD$`.

Save (0x004ECB80) writes a link if both ends lie in the partition. It
also writes a link that has one end in the partition when the other
end's default partition (without bit 0) is nonzero and lower than the
partition. Both ends must exist.

## LD$\<relation\> (version 2.\<relation version\>)

The tag is "LD$" + the first 8 characters of the name. The block starts
with the data ops' version (u32): for fixed-size data this is the size,
and class ops write a version number of their own (2 for `Receptron`
and `arSrcDesc`). Then each link has its LinkID (u32, remapped through
the link map) and the data as the ops write it. A relation without data
writes the ops version only (4-byte block). Data of links that did not
load is dropped.

## Counts (German GOG data)

| File | Relations | L$ records | Loaded |
|---|---|---|---|
| `dark.gam` | 58 | 6113 | 6112 (one `MetaProp` link from object 1, which does not exist yet) |
| `miss1.mis` | 58 | 449 | 449 |

Together 6561 links and 6431 data records load.
