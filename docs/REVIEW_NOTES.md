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

## Build 14: Stage 4 (midboss, Mima's appearance, Marisa)

### Implementation notes
- **Converter (`TH02.DAT` v8):** padded rows in `pack.sheet_entry()` to `SHEET_W` (256) so 48px-wide sprite sheets (`stage3_b.bft`, and Stage 5's `mima1.bft` / `mima2.bft`) pack cleanly. Added top-level `mima` (`mima.bft`), `marisa` (`stage3_b.bft`), and `orbs` (`stage3_b.btt`) entries.
- **Dynamic sprite banks & hidden tiles:** `StageView` switches between `STAGE`, `MIMA_SEAL`, and `MARISA` banks matching the original's runtime `super_entry_bfnt` replacements, and skips tile rendering when `hide_tiles` is set for the boss cutscene and fight.
- **Fast scrolling & fixed eclipse:** `StageRules` now carries `scroll_speed` and `scroll_interval` (Stage 4 scrolls 2 lines every frame). While tiles are visible on Stage 4, `StageView::draw_tiles()` overlays the fixed 6×6 eclipse block at `(176, 152)` with color 0 transparent.
- **Midboss:** two encounters at progress `0x3B0` (left -> right, drops Bomb) and `0x660` (right -> left, drops Extra Life), resetting `midboss_progress = -1` after the second so it cannot re-trigger while `progress` lingers on `0x660`.
- **Marisa & shield orbs:** 4 orbiting orbs (110 hit-frame HP, `bomb_hit_mask = 3`, glowing connecting lines and individual health rings). Marisa takes 0 damage with `SOUND_SHIELD` while any orb remains, becomes vulnerable after 2 orb-summon cycles, and self-destructs after 7. Added `MOTION_DRIFT_ANGLE_AND_SPEED` (`0x84`), `MOTION_DRIFT_ANGLE_CHASE` (`0x85`), and `MOTION_1` (`0xFF`).
- **Emblem:** `EFFECT_STARS` (faceted five-pointed star with five smaller orbiting stars) placed at `(128, 384)` in `effects.bin`, drawn in warm magenta-gold behind Marisa while attacking.
- **Dialogue:** 52 boxes — 8 intro (black background), 180-frame glowing orb Mima appearance (`MIMA_APPEARS`), 16 Mima boxes over her 8×8 `mima.bft` portrait, white-flash swap to Marisa with `SOUND_SLASH` and `boss3.m`, 11 Marisa boxes, 4 generic post-boss boxes, then branching on `continues_used` (boxes 39..46 with box 42 formatted as `"%d times already!!"`, or skipping directly to 47..51).

### Quirks / deliberate differences
- Fixed `drift_sign_2 * 16` in `marisa_attack_star_rain()` after UBSan flagged left-shifting `-1`.
- Stage 4 midboss keeps the original `vram_y` kill check (`> 96 && < 336`).
- Falling background stars are rendered as glowing `EFFECT_STAR` sprites behind Marisa using the cycling palette colors `[10, 12, 13, 13, 12, 10]`, preserving the exact RNG calls.

### Memory
- `song3.stage`: 3,844,216 bytes
- `song3.boss`: 2,662,576 bytes
- Combined Stage 4 song pair: **6,506,792 bytes (~6.21 MB)**

### Tested
- Converter unit tests: 31/31 passed.
- `port/build.sh`: 0 warnings, all PC tests passed (`frame_pacer`, `button_gate`, `data_file`, `game` including drift motions, fast scroll, and continue branching, `save`, `mixer`, and 48/48 `play_test` runs across Stages 1–4, all 4 difficulties, 3 seeds each; max 724 draw commands).
- PPSSPP scripted run (Stages 1–4): visually verified Stage 4 title card, fast scrolling Reimaden floor with fixed white eclipse, both midboss encounters, pre-boss intro dialogue, Mima's 8×8 sealed portrait, Marisa appearance & seamless 2-half sprite, Marisa star emblem, 4 orbs with health rings and connecting lines, star rain, triple explosion, post-boss non-continued dialogue, Stage Clear, and "To be continued". Shown frame rate stayed at 59.9 fps with 0.7–1.9 ms work time (aside from the first frame after loading).

### Not tested / guesses
- **Real PSP hardware:** Build 14 has only run in PPSSPP; PSP-1000 memory headroom is unverified.
- **Original comparison:** Stage 4 was translated from ReC98 assembly without a side-by-side PC-98 emulator capture.
- **Continued post-boss dialogue:** the `continues_used > 0` branch and box 42 formatting were tested in `game_test` but not captured in PPSSPP (scripted run never loses a life).
- **Instrument balance:** `stage3.m` and `boss3.m` use the converter's estimated balance and were not auditioned side-by-side against a real PC-98.
