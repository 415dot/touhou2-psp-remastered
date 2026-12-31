# Touhou 2 on PSP: docs

Goal: a native PSP port of Touhou 2, Story of Eastern Wonderland (PC-98, 1997).

| Doc | What it answers |
| --- | --- |
| [research/psp-native-porting.md](research/psp-native-porting.md) | How native PSP ports get made: toolchain, hardware limits, existing ports, pitfalls |
| [research/th02-feasibility.md](research/th02-feasibility.md) | What is inside this copy of the game, how much source exists, what work is left |
| [research/reddit-findings.md](research/reddit-findings.md) | What the PSP community says, including its rule on AI-assisted homebrew |
| [research/psp-developer-skill.md](research/psp-developer-skill.md) | Lessons taken from the psp-developer skill, and its licence limits |
| [decisions.md](decisions.md) | What has been agreed, and what is still open |
| [HANDOFF.md](HANDOFF.md) | How to port the stages, endings and shot types that are left |

Status on 2026-12-31:

- The full game can be played from Stage 1 through the endings, staff roll and verdict screen, and through the unlockable Extra Stage, with all three shot types and bombs (`../port/README.md`).
- The converter makes everything it needs from the player's game (`../tools/converter/README.md`).
- Build 11 (Stage 1) ran well on a real PSP. Builds 12 to 18 (Stages 2 to 5, endings, credits, shot types B and C, and the Extra Stage) have only run in PPSSPP. No stage has been compared with the original in an emulator.
- Practice mode and replays are deferred until after the main port.

Larger decisions are in `adr/`, and agreed terms are in `../GLOSSARY.md`.
