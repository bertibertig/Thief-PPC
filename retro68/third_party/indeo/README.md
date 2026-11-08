# Indeo Video Interactive 5 (FFmpeg 4.3, LGPL 2.1+)

The game's movies (`movies/*.AVI`) are Indeo 5 (`IV50`, 320x240, 15 fps).

- `indeo5.c`, `indeo5data.h`: FFmpeg 4.3 (`n4.3`) `libavcodec`, unchanged.
- `ivi.c`, `ivi.h`, `ivi_dsp.c`, `ivi_dsp.h`, `compat/`: taken over from
  Mana PPC's `third_party/indeo4` (FFmpeg 4.3 with Mana's changes, marked
  "Mana PPC": no picture output for skipped frames, a row sink for Haar
  luma, chroma first); here its profiler zones are empty macros and
  `AV_CODEC_ID_INDEO5` was added to `compat/ffcompat.h`.
- `indeo5_api.c/.h`: the port's interface (Mana's `indeo4_api` for
  Indeo 5).

These files stay under the LGPL 2.1 or later (see their headers); the rest
of the port is MIT.
