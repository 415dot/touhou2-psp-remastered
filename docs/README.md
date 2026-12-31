# Touhou 2 on PSP: docs

Goal: a native PSP port of Touhou 2, Story of Eastern Wonderland (PC-98, 1997).

| Doc | What it answers |
| --- | --- |
| [research/psp-native-porting.md](research/psp-native-porting.md) | How native PSP ports get made: toolchain, hardware limits, existing ports, pitfalls |
| [research/th02-feasibility.md](research/th02-feasibility.md) | What is inside this copy of the game, how much source exists, what work is left |
| [research/reddit-findings.md](research/reddit-findings.md) | What the PSP community says, including its rule on AI-assisted homebrew |
| [research/psp-developer-skill.md](research/psp-developer-skill.md) | Lessons taken from the psp-developer skill, and its licence limits |
| [decisions.md](decisions.md) | What has been agreed, and what is still open |

Status on 2026-12-31:

- Stage 1 can be played to the end with music and sound (`../port/README.md`).
- The converter makes everything it needs from the player's game (`../tools/converter/README.md`).
- It runs in PPSSPP. It has not been run on a real PSP, or compared with the original in an emulator.
- Next: a test on the real PSP, a comparison with the original, then saved high scores, shot types B and C, and Stage 2.

Larger decisions are in `adr/`, and agreed terms are in `../GLOSSARY.md`.
