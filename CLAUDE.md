# Thief PPC — Claude Code

@AGENTS.md

Status, findings, plan and open work: `docs/` (plan.md, findings.md,
todo.md). Keep todo.md current when finishing or discovering work.
Playtest checklist: `docs/playtest.md`; add an item (with commit hash)
with every feature, fix, new area or changed control.

Sister projects: Siedler4-PPC (`../Siedler4-PPC`, the template: platform
layer, RAVE device, autotest, profiler, Proton reference, hardware deploy),
Mana PPC (`../ManaPower`, Indeo 4 decoder, x86 oracle) and JA2 PPC
(`../JA2-PPC`). Check there before writing a shim or tool from scratch.

- MCPs: `macdbg` (`.mcp.json`, PowerBook G3 deploy through MacDbgAgent,
  project `thief`; `MAC_HARDWARE.md`) and REA
  (`mcp__rea__*`, user-level).
- Machine-specific paths live only in the git-ignored `local.env`
  (template `local.env.example`).
- `game_data/` is copyrighted and must never be committed; the pre-commit
  hook (`git config core.hooksPath tools/hooks`) enforces it.
- Commit author email: sascha.bertleff@proton.me (set in the repo config).
