# m0.3 — RAVE on the PowerBook can do what lgd3d needs (2026-11-07)

![PowerBook RAVE probe](powerbook-rave-probe.png)

Picture read back from the ATI engine's draw buffer (`QAAccessDrawBuffer`,
RGB555), 640x480:

| Cell | Test | Result |
|---|---|---|
| top left | 8-bit palettized texture (`kQAPixel_CL8` + CL8_RGB32 colour table), the format of Thief's world textures | ok |
| top right | RGB555 base, then a lightmap multiplied onto the frame (`kQABlend_OpenGL`, `DST_COLOR, ZERO`): lgd3d's two-pass lightmaps | ok |
| bottom left | linear depth fog (`kQAFogMode_Linear`); start/end are in w (eye distance), not z | ok |
| bottom right | ARGB1555 cut-out under ARGB4444 translucency (`SRC_ALPHA, ONE_MINUS_SRC_ALPHA`) | ok |

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, ATI Rage LT Pro.
- Build: `retro68/RaveProbe` (`ThiefRaveProbe.bin`, release m0.3), run through
  LaunchAPPL from the Thief root (FTP user `macthief`, machine
  `powerbook-g3-thief`); log: [ThiefRave.log](ThiefRave.log).
- Engine "ATI 3DRage QD3D Rave Engine" (vendor 1, id 4), 6.4 MB texture
  memory; optional features include CL8, OpenGL blending, FogDepth,
  AccessDrawBuffer; MultiTextures is **not** in the optional mask (it is
  in the fast mask), so the port uses lgd3d's two-pass lightmap path.
- First run with fog start/end 0.5/0.9 fogged the whole floor: the values
  are in w. Second run (1.5/4.0) shown above.
- Consequence for Phase 4: Thief's palettized textures go to the card as
  they are (no 16-bit expansion, half the texture memory), lightmaps as a
  second multiplied pass, fog and alpha natively.
