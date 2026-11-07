# Texture list (chunk `TXLIST`, v1.0) and texture families (`fam.crf`)

Status 2026-11-07: read by `tools/wrview.py` (`read_txlist`).

```
u32 size          (same as the chunk size)
u32 num_textures
u32 num_families
family[num_families]   name[16], zero padded
texture[num_textures]  u8 flag, u8 family (1-based, 0 = none),
                       u16 (zero), name[16]
```

`miss1.mis`: 75 textures in 11 families; texture 0 is `null`. The render
polygons of the world rep (`wr.md`) store the texture as an index into
this list.

## Files

`res/fam.crf` is a zip (Deflate) with one folder per family
(`NewKeep/nkwall02.PCX`, ...); folder and file names differ in case from
the TXLIST names, so lookups are case-insensitive. Textures are 8-bit PCX
(a few GIF) with their own palette; every family folder also has a
`FULL.PCX` (the family palette image). Sizes are powers of two; the
renderer uses log2 width/height (`grs_bitmap` +0x0E/+0x0F).
