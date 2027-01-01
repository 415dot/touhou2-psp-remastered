# Touhou 2 for PSP

A native PSP port of a PC-98 game. The rules are translated from assembly by hand into C++, and everything else is made
from the player's own copy of the game.

- **Changing how anything looks or behaves:** [docs/decisions.md](docs/decisions.md) holds what was decided. It wins
  over your own taste and over the original game.
- **Finding your way in the code:** [docs/overview.md](docs/overview.md).
- **Building, running, testing on a PSP:** [port/README.md](port/README.md).
- **Changing `TH02.DAT` or the setup window:** [tools/converter/README.md](tools/converter/README.md).
- **Words with a fixed meaning:** [GLOSSARY.md](GLOSSARY.md).

## Limits

- Game data stays out of Git: the `.zip`, `TH02.DAT`, `previews/`, `port/art/`, `port/dist/`. `.gitignore` covers them,
  so add files by name and read `git status` before each commit.
- Code under the GPL stays out of `port/`.
