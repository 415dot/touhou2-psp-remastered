# Ship no game data and convert the player's copy on a PC

The port will be public, and Touhou's fan guidelines forbid using material extracted from the official games, so releases contain no game data. A required Python tool reads the player's own `.hdi` disk image, converts the music and pictures, and writes the folder to copy to the PSP. Reading the disk image on the PSP was the first choice, but the music has to be converted on a PC, so one tool does everything.

**Exception, decided for version 1.0:** the released `EBOOT.PBP` shows Team Shanghai Alice's logo and cover art, and plays the title theme in the console's menu. Everything the game itself uses still comes from the player's copy.
