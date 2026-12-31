# Touhou 2 PSP Port

A native PSP version of Touhou 2, Story of Eastern Wonderland, that plays from the player's own copy of the game.

## Language

**Original**:
The PC-98 release of Touhou 2, in the form the player supplies.
_Avoid_: ROM, base game

**Port**:
The PSP program this project makes. The Original's data comes from the player's copy.
_Avoid_: Emulator, remake, demake

**Disk image**:
The `.hdi` hard-disk file that holds the player's copy of the Original.
_Avoid_: ROM, ISO

**Playfield**:
The 384x368 area of the Original's picture where the action takes place.
_Avoid_: Game screen, viewport

**HUD**:
The score, lives, bombs and power display beside the Playfield.
_Avoid_: Sidebar, GUI

**Bug**:
A visible fault in the Original that can be fixed without changing play. The Port fixes these.
_Avoid_: Glitch

**Quirk**:
Odd behaviour in the Original that affects play. The Port keeps these unless a Modern change replaces them.
_Avoid_: Bug

**Modern change**:
A rule the Port deliberately changes to play like later Touhou games.
_Avoid_: Fix, improvement

**Hit area**:
The space around Reimu's dot where a bullet costs a life.
_Avoid_: Hitbox size, collision box

**Late bomb**:
A bomb started just after a hit, which cancels the lost life.
_Avoid_: Deathbomb

**Translation (code)**:
Rewriting the Original's remaining assembly as C++ with the same behaviour.
_Avoid_: Recompilation, recreation

**English patch**:
xJeePx's English version of the Original's text.
_Avoid_: Translation, localization
