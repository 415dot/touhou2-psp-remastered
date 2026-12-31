# Review notes

Notes for the post-port review of each build.

## Build 13: Stage 3 (two midbosses and Five Magic Stones)

### Findings vs. `HANDOFF.md`
- **Midboss count is 2, not 3:** `MIDBOSS3_COUNT = 2` in `tools/ReC98/th02_main.asm:27273` and `th02/main/boss/b3.hpp:14`.
- **`stage2_b.bbt` is unused:** `th02_main.asm` never loads it; inspecting it shows an older 7-frame Meira sheet. Stage 3 loads `stage2.bft` (16× 32×32), `stage2.bmt` (4× 64×32), and `stage2.bbt` (16× 32×32).
- **Split `.bmt` and `.bbt` sheets (`TH02.DAT` v7):** because `.bmt` and `.bbt` have different cell dimensions in Stage 3 (64×32 vs 32×32) and Stage 4 (64×64 vs 32×32), the converter emits `stageN.midboss` and `stageN.boss` separately and `StageView` holds 6 sprite sheets.
- **Boss music timing:** in `stones_init`, `boss2.m` starts after `dialog_post` closes, so `SCRIPTS[2].appears_at = -1`.

### Deliberate differences and preserved quirks
- **Sky flash:** `stage3_sky_update()` replaces the original's alternating 1-frame `PaletteTone` flicker (`0xA8..0xB4`) with one soft flash per `docs/decisions.md`.
- **North stone explosion:** `stones_explode()` uses the shared modern `boss_explosion()` burst instead of the original's 256-angle radial sprite ring (`sub_FFF8`).
- **Emblem:** `EFFECT_CRYSTALS` (five linked faceted crystals in a pentagon with inner pentagram) placed at `(0, 384)` in `effects.bin`, drawn behind the stones at `(224, 56)` while attacking.
- **Preserved quirks:**
  - Phase 4 caps North stone damage at 500.
  - `stones_attack_gravity()` continues spawning from the outer stones' positions even after those stones are removed.
  - `stones_attack_aimed_pincers()` and `stones_attack_dual_spiral()` keep the original unsigned wrap checks (`>= 0xC8` / `> 0xC8`), ending as soon as the decrementing angle wraps past 0.
- **New bullet motions:** added `MOTION_DECELERATE_TURN` (`0x82`) and `MOTION_GRAVITY` (`0x83`, skipping difficulty/performance speed tuning), plus `bullets_set_stack_multiplier()` to disable extra Hard/Lunatic layers during the laser barrage.
- **Health ring ticks:** `boss_draw_health_at()` skips `damage <= 0` so Stage 3's `{ 500, 0 }` shows a single yellow tick on the North stone.

### Memory
- `song2.stage`: 5,785,408 bytes
- `song2.boss`: 4,391,176 bytes
- Combined Stage 3 song pair: **10,176,584 bytes (~9.70 MB)**

### Tested
- Converter unit tests: 31/31 passed.
- `port/build.sh`: 0 warnings, all PC tests passed (`frame_pacer`, `button_gate`, `data_file`, `game`, `save`, `mixer`, and 36/36 `play_test` runs across Stages 1–3, all 4 difficulties, 3 seeds each; max 724 draw commands).
- PPSSPP scripted run (Stages 1–3): visually verified Stage 3 title card, Genmukai cycling sky and expanding 64-dot ring, both midbosses with individual health rings, pre-boss dialogue, Five Magic Stones crystal emblem, waking/sleeping animations, shutter barrier open/close, laser walls, closing lasers, aimed lasers, gravity green balls, dual spiral, laser barrage, post-boss dialogue, Stage Clear screen, and "To be continued". Shown frame rate stayed at 59.9 fps with 1.0–2.2 ms work time (aside from the first frame after loading).

### Not tested / guesses
- **Real PSP hardware:** Build 13 has only run in PPSSPP; PSP-1000 memory usage with the 9.70 MB Stage 3 song pair is unverified on hardware.
- **Original comparison:** Stage 3 was translated from ReC98 assembly without a side-by-side PC-98 emulator capture.
- **Instrument balance:** `stage2.m` and `boss2.m` use the converter's estimated balance and were not auditioned side-by-side against a real PC-98.
- **Laser sprite check:** lasers in `stones_attack_laser_walls` use `SPRITE_LASER_RED (103)` and the closing/random lasers use `0x6F (111)` directly as passed in the assembly.
