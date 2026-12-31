# The psp-developer skill

Reviewed 2026-12-31: [SandstoneDev/psp-developer](https://github.com/SandstoneDev/psp-developer), commit `e6c15060`.
It is a set of PSP homebrew notes with measurements its author took on real consoles.

**Licence:** source-available, not open source, and its terms carry over to derived works. Use it as reading material.
Do not copy its code or scripts into this MIT project.

## What it changes for this port

| Lesson from the skill | How it applies |
| --- | --- |
| The emulator answers yes or no; only the PSP gives real numbers | Every milestone ends with a run on the real PSP |
| Leave memory outside the heap, or file opens and thread creation fail | Applied in the test program |
| Batch many triangles into each draw call | Applied: all bullets go out in one call |
| 4-bit and 8-bit palette textures are the fastest formats | A close match for this game's 16-colour art, and palette fades become cheap |
| Never change memory the graphics chip may still be reading | Sprite and tile updates need double buffering or a wait |
| Opening a file costs 15 to 18 ms | The PC tool should pack everything into one file |
| Regular audio channels expect 44.1 kHz | The PC tool should write music at 44.1 kHz |
| Read music on a low-priority thread and feed the speaker from a separate high-priority one | Music design |
| Writing logs during play causes stutter | Keep logs in memory and write once |

## Its checks on this project

- The source audit found nothing serious in the test program. It noted a 32-bit screen buffer, which it accepts, and two
  slow number conversions, used only for the on-screen readout.
- The environment check reports the PSP toolchain as missing. That looks like a false alarm: it asks the default WSL distribution, which
  is `docker-desktop` here, while the toolchain is in `Ubuntu`, where the build succeeds.
