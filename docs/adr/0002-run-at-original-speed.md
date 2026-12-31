# Run game logic at 56.4 fps on a 60 Hz screen

The original runs at 56.423 fps and the PSP screen at about 60 Hz. Game logic keeps the original speed, so difficulty and music timing match, at the cost of one repeated frame 3 to 4 times a second. ([ADR 4](0004-one-modern-version.md) later hid that repeat by drawing positions in between.) Locking to the PSP screen would look smoother but play about 6% faster.
