# Touhou 2 for PSP

A native PSP port of a PC-98 game. The rules are translated from assembly by hand into C++, and everything else is made
from the player's own copy of the game.

- **Porting a stage, shot type or ending:** follow [docs/HANDOFF.md](docs/HANDOFF.md) from top to bottom.
- **Changing how anything looks or behaves:** [docs/decisions.md](docs/decisions.md) holds what the user decided. It wins
  over your own taste and over the original game.
- **Building, running, testing on a PSP:** [port/README.md](port/README.md).
- **Changing `TH02.DAT`:** [tools/converter/README.md](tools/converter/README.md).
- **Words with a fixed meaning:** [GLOSSARY.md](GLOSSARY.md).

## Limits

- Everything stays on this PC. Commit locally on `main`. Pushing, uploading, posting and releasing are the user's to do.
- Game data stays out of Git: the `.zip`, `TH02.DAT`, `previews/`, `port/art/`, `port/dist/`. `.gitignore` covers them,
  so add files by name and read `git status` before each commit.
- The game's `.zip` and `tools/ReC98/` are read-only.
- Ask the user before downloading anything, and give the file, its source and its size.
- Code under the GPL stays out of `port/`.
- Commit messages describe the change and name no tool or AI as author.
