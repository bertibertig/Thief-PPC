# m0.1 — the code map from the original's debug info (2026-11-07)

![Module map](module-map.png)

- Source: `tools/OldDark Installs/Thief1 Gold 1.37 Dromed/Dromed.exe`
  (1999-09-23), CodeView NB11 at file offset 0x410A90.
- Tool: `tools/cv4_symbols.py` → `re/symbols/functions.csv` (15,000 code
  symbols with address, size, module, category, demangled name),
  `modules.csv` (1792 object modules with their source files),
  `sources.csv` (1840 source files with line counts and address ranges);
  picture: `tools/module_map.py`.
- Ghidra: `tools/ghidra_headless.sh import Dromed.exe` applies the 15,000
  public names before the analysis (`re/scripts/ApplyCvPublics.java`):
  16,210 functions; `tools/decompile.sh` shows them with their names and
  source files (e.g. `ScrnModeGetConfig`, `scrnmode.cpp`).
- Work list (functions): game 9179, tech libraries 3462 to reconstruct;
  System Shock 2 modules 1234 and editor 730 left out; MSVC runtime 390
  replaced. The editor list is a name heuristic (`editor?`), to be
  confirmed against the retail 1.37 `THIEF.EXE` when the CD arrives.
- No game code or data in the repository: only names, addresses and sizes.
