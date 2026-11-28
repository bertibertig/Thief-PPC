# Room database (tag block `ROOM_DB`, v0.4)

Status 2026-11-28: read and written by the port (`retro68/Dark/room.cpp`,
`rportal.cpp`, `rooms.cpp`, `roomcore.cpp`, `roomloop.cpp`); host test
`tests/host/room_test.cpp` (read, write round trip, room lookups).
Facts from DromEd 1.37 (`roomloop.obj` 0x004D1330, `roomcore.obj`
LoadRooms 0x004D0480, `cRooms::Read` 0x004D2AF0, `cRoom::cRoom`
0x004CF480, `cRoomPortal::cRoomPortal` 0x004D6140) and checked against
`miss1.mis`.

The version must match exactly (0.4; another version closes the block
and nothing is read). All values little-endian; 1.37 moves whole
structures, the port moves field by field and swaps.

```
s32 rooms_ok                  (0: nothing follows)
s32 num_rooms
room[num_rooms]:
    s32   object              (the room's concrete object; several rooms
                               may share one)
    s16   room_id             (1.37 overwrites it with the index on read)
    f32   center[3]
    plane planes[6]           (f32 normal[3], f32 d; normals point out:
                               a point is inside when every
                               n·p + d <= 1e-4)
    s32   num_portals
    portal[num_portals]:
        s32   portal_id       (index in the database's portal list;
                               < 0: appended with a new ID)
        s32   index           (1.37 overwrites it with the place in the
                               room)
        plane plane           (the shared plane, normal out of this room)
        s32   num_edges
        plane edges[num_edges]
        s32   far_room        (room index behind the portal)
        s32   near_room       (this room)
        f32   center[3]
        s32   far_portal      (the portal ID on the far side)
    f32   portal_dist[num_portals * num_portals]  (center to center;
                               row by row)
    s32   num_watch_lists
    watch[num_watch_lists]:
        s32   size
        s32   objects[size]   (the objects of the room a watch wants;
                               rebuilt after every load)
```

`miss1.mis`: the block is at file offset 0x001F0A34, 47474 bytes,
consumed exactly. rooms_ok 1, 87 rooms, 270 portals (at most 9 per room),
30 distinct room objects (79 "PartnerRooms" has 14 rooms, 30 has 12, 24
has 9, ...), 2 watch lists per room (1.37's watches: every object, and
the sound propagation's).

The same file has `AI_ROOM_DB` v0.5 (10864 bytes, the AI's room cells),
`ROOM_EAX` v0.1 (352 bytes, room acoustics) and `P$RoomGrav` (0 bytes);
the port does not read them yet.

Save: the same layout, written for a save of all concrete objects or of
the terrain partition.
