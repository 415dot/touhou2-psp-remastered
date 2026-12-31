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

## Build 15: Stage 5 (no midboss, Mima Forms 1 and 2)

### Implementation notes
- **Converter (`TH02.DAT` v9):** added `song4.stage` (`stage4.m`), `song4.boss` (`mima.m`), `STAGES = 5`, and top-level `mima1` (`mima1.bft`, 9× 48×128) and `mima2` (`mima2.bft`, 3× 48×128) sprite sheets.
- **Effects texture (512×512):** expanded `port/assets/effects.bin` from 256×512 to 512×512 (PSP max texture dimension, +128 KB) in `make_assets.py` and `assets.cpp`, leaving space for Mima's crescent moon emblem (`EFFECT_MOON` at `(256, 0)`) and Build 18's Sigma emblem.
- **Dynamic sprite banks & clear colour:** extended `StageView` with `SpriteBank::MIMA_1` (`mima1` at 128 + `orbs` at 137) and `SpriteBank::MIMA_2` (`mima2` at 128). `StageView::draw()` now clears with `palettes[OPAQUE_COLORS].colors[0]` even when `hide_tiles` is true so Mima's animated background colour transitions (magenta -> cyan -> red -> black) and white-out flashes show cleanly.
- **Bullets:** added `MOTION_BOUNCE_TOP_BOTTOM` (`0x88`) as a fallthrough from `MOTION_BOUNCE` in `bullets.cpp`.
- **Stage 5 & Mima (`stage5_mima.cpp`):**
  - No midboss (`midboss_progress = -1`).
  - Swirling 3-ribbon vortex background with central pulsing sphere and expanding dual dotted rings, shifting behind and in front of the sphere.
  - All 12 attacks across Form 1 phases 1/3/5/7 (sweep, vertical beam, orbiting bounce/burst orbs, spiral, symmetric spreads, bouncing purple stars, dual spreads, expanding pinwheel) and Form 2 phase 9 (fan, chaos rings + random balls/pellets, alternating aimed ball spreads).
  - Phase transitions drop 2× Big Power + 1UP (phase 2), 3× Big Power (phase 4), and Bomb + 2× Big Power (phase 6).
  - Crescent moon emblem shifts from violet/pale-blue (Form 1) to crimson/rose-gold (Form 2).
  - Mid-fight Form 1 defeat (`Dialogue::Mode::MID_BOSS`): if `continues_used > 0`, plays boxes 44..48, awards 50,000 (500,000 displayed), and ends Stage 5 without a bonus screen; if `continues_used == 0`, plays boxes 49..52, swaps to `MIMA_2`, and continues to Form 2 (phase 9).
  - Post-Form 2 defeat (`Dialogue::Mode::AFTER_BOSS`): plays boxes 53..56 with white flashes and `SOUND_MIMA_FLASH` (SE 5), portrait hidden, awards 100,000 (1,000,000 displayed), and ends Stage 5 straight to the temporary "To be continued" screen (Build 16 adds endings & credits).
- **Quirks preserved:**
  - `mima_attack_beam()` keeps `palette.tone = 100` during the beam (`test frame, 0`).
  - `mima_advance()` wraps `attack > 7` back to `0` when enraged, so pinwheel (entry 8) is never selected in phase 7.

### Memory
- `song4.stage`: 4,431,424 bytes
- `song4.boss`: 5,187,880 bytes
- Combined Stage 5 song pair: **9,619,304 bytes (~9.17 MB)** (smaller than Stage 3's 9.70 MB peak)

### Tested
- Converter unit tests: 31/31 passed.
- `port/build.sh`: 0 warnings, all PC tests passed (`frame_pacer`, `button_gate`, `data_file`, `game` including `MOTION_BOUNCE_TOP_BOTTOM`, `midboss_progress == -1`, and all Stage 5 dialogue/transition branches, `save`, `mixer`, and 60/60 `play_test` runs across Stages 1–5, all 4 difficulties, 3 seeds each; max 961 draw commands out of 2048). Note: `play_test` had `continues > 0` on Stage 5, exercising the Form 1 Bad Ending path on all 12 Stage 5 runs.
- PPSSPP scripted run (Stages 1–5, `continues_used == 0`): visually verified Stage 5 scrolling corridor and music title, Mima's 8×8 sealed appearance and white flash, seamless 3-strip Form 1 and Form 2 sprites, crescent moon emblem (violet -> crimson-rose), magenta/cyan/red/black vortex colour transitions, expanding dual rings, spiral orbs, bouncing purple stars, Form 1->2 transition dialogue, Form 2 ball fan and pulsing crimson sphere, +1,000,000 displayed score jump with no Stage 5 bonus screen, and "To be continued". Shown frame rate stayed at 59.9 fps with 0.7–2.9 ms work time during Stage 5.

### Not tested / guesses
- **Real PSP hardware:** Build 15 has only run in PPSSPP; PSP-1000 memory headroom (with the 512×512 `effects.bin` + 9.17 MB Stage 5 song pair) is unverified on hardware.
- **Original comparison:** Stage 5 was translated from ReC98 assembly without a side-by-side PC-98 emulator capture.
- **Visual note:** the large central sphere in Mima's vortex uses the 32×32 `EFFECT_DISC` scaled up to 300×300, giving it a soft glowing edge rather than the PC-98's hard circle edge.
- **Instrument balance:** `stage4.m` and `mima.m` use the converter's estimated balance and were not auditioned side-by-side against a real PC-98.

## Build 16: Endings, Staff Roll, and Final Verdict

### Implementation notes
- **Converter (`TH02.DAT` v10):**
  - Mapped katakana middle dots (`\u30fb`, `\uff65`) to `.` in `pack.plain_text()` so Japanese ellipses in `end1.txt`–`end3.txt` render as `...`.
  - Added `ed01`–`ed09` full-screen pictures, `endft` (`endft.bft`, 60× 16×32), alternate `.rgb` palettes (`ed03a`, `ed06b`, `ed06c`, `ed07a`, `ed07b`, `ed08a`, `ed08b`, `ed08c`), `end.text` (`51 + 94 + 12` lines of 48 bytes), and on-demand songs `song8.end1` (`end1.m`) and `song9.staff` (`ending.m`).
- **Skill calculation (`World::calculate_skill()`, `verdict_title_index()`):**
  - Tracks run-wide `total_misses`, `total_bombs`, `item_skill`, `collect_skill`, `item_drop_cycle`, and `shottype` across stages.
  - Matches `b5_.cpp` and `end.cpp` thresholds including `77 -> "...Vanilla Harmony!"`.
- **Ending, Staff Roll & Verdict (`ending.hpp`, `ending.cpp`):**
  - Added `paint::picture_quarter()` (with vertical slicing for the `ed01` q2->q3 scroll-up to Marisa and alternate palette support), `paint::line()`, and `paint::endft()`.
  - Supports both Good (`continues_used == 0`, `end2.txt`) and Bad (`continues_used > 0`, `end1.txt`) endings across all three shot types (`0..2`), with color coding (`WHITE` Reimu, `YELLOW` Marisa, `GREEN` Genjii) and 4× fast-forward when holding Circle or Cross.
  - Staff Roll slides the final quarter left, animates `endft.bft` + `"ver 1.00"`, plays all 11 slides (`ed06`–`ed08` with `.rgb` palettes) with rotating-rectangle transitions clipped strictly to the left half (fixing the original's black holes in the credits text), and displays English credits.
  - Verdict screen shows `ed09.pi`, fades rows in one by one, shows final score, continues, difficulty, starting lives/bombs, skill, and `end3.txt` title, and returns cleanly to High Scores on Circle/Start.
  - Removed the temporary `"To be continued"` screen from `hud.cpp`/`main.cpp` and added `hud::draw_ending_pause()` (Start pauses audio & ending; Resume/Skip to title).
- **Bug fixes found during PPSSPP verification:**
  - `ending.cpp`: adjusted `ENDFT_END_Y` (`236 -> 224`) and Verdict `Circle Next` hint (`y = 252 -> 236`) so neither overlaps the bottom-right speed readout (`y = 259`).
  - `main.cpp`: moved `ending.update()` out of the `56.423 Hz` `frames_due` loop so button presses on Verdict are never dropped on 0-step refreshes (6% of frames at 59.94 Hz).

### Memory
- `TH02.DAT` v10 resident base: **6,293,120 bytes (~6.00 MB)**
- `song8.end1`: **3,389,104 bytes (~3.23 MB)**
- `song9.staff`: **7,322,056 bytes (~6.98 MB)**
- Both ending songs fit comfortably inside Stage 3's 9.70 MB peak song buffer.

### Tested
- Converter unit tests: 32/32 passed (including middle-dot ellipsis mapping, `palette_entry`, and `end_text_entry`).
- `port/build.sh`: 0 warnings, all PC tests passed (`frame_pacer`, `button_gate`, `data_file`, `game` including skill calculation, item skill accumulation/decay, carry-over, and all 12 verdict thresholds, `save`, `mixer`, and 60/60 `play_test` runs).
- PPSSPP scripted run (Stages 1–5 -> Good Ending A -> Staff Roll -> Verdict): visually verified `ed03`, `ed03a` grayscale, `ed04`, `ed05` chocolate parfait, Staff Roll rotating frames + `ed06`–`ed08` + `endft.bft` (`ver 1.00`) + all 4 English credit groups, and Verdict (`ed09.pi`, stats, skill `75` / `...Happy Gamer!`, `Circle Next` clear of speed readout). Frame rate stayed at 59.9 fps with 0.1–0.8 ms work time during the ending.

### Not tested / guesses
- **Real PSP hardware:** Build 16 has only run in PPSSPP; PSP-1000 memory headroom (6.00 MB base + 9.70 MB peak song buffer) is unverified on hardware.
- **Bad Ending & Shot B/C endings:** implemented and verified structurally, but not visually captured in PPSSPP yet (scripted run always finishes with 0 continues and shot type A; shot types B and C arrive in Build 17).
- **Verdict -> High Scores exit after final fix:** the `frames_due` button-drop fix in `main.cpp` was rebuilt cleanly with `build.sh` without rerunning the 7.5-minute PPSSPP capture; it will be exercised again in Build 17/18.
- **Instrument balance:** `end1.m` and `ending.m` use the converter's estimated balance and were not auditioned side-by-side against a real PC-98.

## Build 17: Shot types B and C, bombs B and C, and shot type selection

### Implementation notes
- **Converter (`TH02.DAT` v11):**
  - Replaced `"bomb.picture"` with `"bomb0"` (`bomb1.pi`), `"bomb1"` (`bomb2.pi`, 384×232), and `"bomb2"` (`bomb3.pi`, 384×368).
  - Added `pack.bomb_picture_entry()` supporting 256- or 512-pixel-wide swizzled 4-bit textures (`tex_h` rounded up to a multiple of 8).
- **Shot types B & C (`player.cpp`, `shots.cpp`, `stage.cpp`, boss/enemy files):**
  - Added per-shot-type speeds (A: 4.5/3.5, B: 4/3, C: 3/3; half when holding slow), option sprites (`SPRITE_OPTION + shottype`), and matching orb glows (red/purple/orange).
  - Implemented `shots_add_b()` (option shots and level 9 homing) and `shots_add_c()` (`0x7C` rockets, level 9 piercing `0x31` lasers, `shot_c_cycle` cadence), along with `DAMAGE_NORMAL`, `DAMAGE_OPTION`, `DAMAGE_LARGE`, `LARGE_HIT_SPRITES`, and live `homing_x`/`homing_y` target tracking across enemies and bosses.
  - Preserved two original quirks: Shot B's level 8 option shot velocity block falls through into level 9, and Shot C overwrites `0x7D` with `0x7C` for all levels `>= 2`.
- **Bombs B & C (`bomb.cpp`, `stage_view.cpp`):**
  - Extended `DrawList::bomb_picture()` and `StageView` to hold `bomb_pictures[3]` with three background-removed palettes.
  - Implemented `bomb_reimu_b()` (152 frames after opening circle: seal runes, `bomb2.pi`, shockwaves) and `bomb_reimu_c()` (96 frames after opening circle: sweeping crimson light curtains, full-screen `bomb3.pi`, radial bursts).
- **Shot Type selection (`save.hpp`, `save.cpp`, `title.hpp`, `title.cpp`, `main.cpp`):**
  - Repurposed `Settings::padding[0]` as `uint8_t shottype = 0` (preserving `sizeof(Settings)` and `TH02.SAV` compatibility, validated `< 3`).
  - Added `Page::SHOTTYPE` between `Page::RANK` and starting the game, matching the centered plain-text menu style (`Type A - Mobility`, `Type B - Balanced`, `Type C - Power`, short description, Circle Play / Cross Back hints).

### Memory
- `TH02.DAT` v11 file size: **60,846,144 bytes**
- `TH02.DAT` v11 resident base: **6,446,912 bytes (~6.15 MB)** (+153,792 bytes over Build 16 for `bomb1` and `bomb2`)
- Peak on-demand song buffer remains Stage 3 at **9.70 MB** (`10,176,584` bytes).

### Tested
- Converter unit tests: 33/33 passed (including `test_bomb_picture_entry`).
- `port/build.sh`: 0 warnings, all PC tests passed (`button_gate`, `data_file` v11, `game` including `test_shottypes_and_bombs()`, `save`, `mixer`, and **60/60 `play_test` runs** across Shot Types A, B, and C, all 5 stages, and all 4 ranks; max 961 draw commands).
- PPSSPP menus run (`b17_menus`): visually verified Shot Type screen for Type A and Type B (centered typography, descriptions, button hints, and clean overlay over the title picture).
- PPSSPP scripted run (`b17_shotb`, Shot Type B): visually verified Stage 1 with Type B purple Yin-Yang orb, Bomb B (`bomb2.pi` seal art, glowing concentric rings, sparkles at `59.9 fps`, `1.2 ms`), Rika fight, and Stage Clear (`59.9 fps`, `0.8–1.8 ms`).

### Not tested / guesses
- **Real PSP hardware:** Build 17 has only run in PPSSPP; PSP-1000 memory headroom (6.15 MB base + 9.70 MB peak song buffer) is unverified on hardware since Build 11.
- **Shot Type C & Bomb C in PPSSPP:** verified by PC unit tests and 20/60 `play_test` runs, not visually captured in PPSSPP.
- **High-power Shot B homing in PPSSPP:** the Stage 1 scripted capture only reached Power 5/80 before Stage Clear, so level 9 homing shots were verified by PC unit tests and `play_test` rather than a screenshot.
- **Original comparison:** shot patterns, damage tables, and bomb visuals were translated from ReC98 without a side-by-side PC-98 emulator capture.

## Build 18: Extra Stage

### Implementation notes
- **Converter (`TH02.DAT` v12):**
  - Raised `sound.STAGES` to `6`, added `song5.stage` (`stage5.m`) and `song5.boss` (`boss5.m`), and packed `stage5.*` automatically.
  - Added `sigma1` (`stage5b1.bft`, 8× 64×96) and `sigma2` (`stage5b2.bft`, 6× 64×96). Omitted `all.pi`, `but.pi`, and `extra.pi` since the port uses English plain-text menus and results per `docs/decisions.md`.
- **Evil Eye Sigma emblem (`tools/art/make_assets.py`, `draw_list.hpp`, `assets.hpp`):**
  - Added `emblem_sigma()` at `(384, 0)` in `effects.bin` (`EFFECT_EYE`): an open mechanical eye with compass ticks, almond eyelid contour, spoked iris, vertical slit pupil, and highlight. Shifts from violet-crimson to crimson-gold in Phase 9.
- **Core rules & `Rank::EXTRA` (`world.hpp`, `stage.cpp`, `bullets.cpp`, `enemies.cpp`, `player.cpp`, `boss.cpp`):**
  - Added `Rank::EXTRA`, raised `STAGES = 6`, added `SpriteBank::SIGMA`, `MidbossX`, `SigmaBlast`, and `Sigma`, and added row 5 to `STAGE_RULES` (`{ 0xC8, 0, 1800, { 0, 0 }, 1, 2 }`).
  - Per ReC98: Extra starts with 2 lives and 1 bomb (respawning with 1 bomb, or 3 on last life), has no bullet stack, does not halve enemy fire intervals, and retains the ×8 item point multiplier (`items.cpp`).
- **Extra midboss (`stage6_midboss.cpp`):**
  - Translated the timed tile-opening pellet sequence (`4-way`, `8-way`, and `16-way` rings across 420 frames), resetting `midboss_progress = -1` on frame 1 so it does not re-trigger.
- **Evil Eye Sigma (`stage6_sigma.cpp`):**
  - Translated all 5 phases and 10 attacks (pellet rain, twin blasts, triangle rings, ring blasts, bouncing billiard balls with 5-laser fan, seeking blast trails, targeted blasts, sweeping spreads, ball spirals, and sweep rings), expanding dotted background rings, blast lifecycle (`state 1 -> 2 -> 3 -> 4 -> 0`), 2/3 hitboxes, Phase 9 defeat at 1,300 damage (+300,000 score), and the 224-frame vertical death beam.
- **Dialogue, Extra Clear bonus & `StageView` (`dialogue.cpp`, `stage_view.hpp`, `stage_view.cpp`):**
  - Added `EXRIKA_SMILE`, `EXRIKA_FROWN`, and `FACE_NONE` (`"???"` with no portrait frame), all 31 Extra Stage dialogue boxes, and the 4-row Extra Clear bonus (`10000`, `20000 - misses * 4000`, `20000 - bombs * 4000`, `((20000 - fight_frames) / 10) * 10`, multiplied by `point_items`).
- **Save v2, HUD, Title & Main (`save.*`, `hud.cpp`, `title.*`, `main.cpp`, `input.cpp`, `build.sh`):**
  - Raised `save::RANKS` to `5` (including Extra high scores) and added `Settings::cleared_shots` bitfield (`0x07` for main 1cc clears with A/B/C unlocking Extra; bits 3..5 for Extra clears). Added backward-compatible migration from v1 `TH02.SAV` files.
  - Updated the title menu to 5 items (`Start`, `Extra Start`, `High scores`, `Settings`, `Quit`) with locked `Extra Start` dimmed and skipped in both directions. Disallowed continues in Extra, added `"Extra Stage"` and `"Extra Clear"` HUD text, and added `SCRIPTED_INPUT == 3` (`build/extra/EBOOT.PBP`).

### Memory
- `TH02.DAT` v12 file size: **71,697,728 bytes** (112 entries)
- `TH02.DAT` v12 resident base: **6,549,120 bytes (~6.25 MB)** (+102,208 bytes over Build 17)
- `song5.stage`: **4,198,192 bytes**
- `song5.boss`: **6,551,152 bytes**
- Combined Extra Stage song pair: **10,749,344 bytes (~10.25 MB)** (new peak song buffer; total `base + song5` is **16.50 MB**, inside the ~24 MB PSP-1000 budget).

### Tested
- Converter unit tests: 33/33 passed.
- `port/build.sh`: 0 warnings across all 4 PSP builds (`psp`, `psp_menus`, `psp_scripted`, `psp_extra`); all PC unit tests passed (`frame_pacer`, `button_gate`, `data_file`, `game` including `test_extra_stage()`, `save` including v1->v2 migration and unlock flags, `mixer`, and **63/63 `play_test` runs** across Stages 1–5 on 4 ranks + Extra Stage on Shot Types A/B/C; max 779 draw commands in Extra, max 958 overall out of 2048).
- PPSSPP menus run (`b18_menus`, fresh save): verified 5-item title menu with dimmed `Extra Start` cleanly spaced inside the circle, cursor skipping locked `Extra Start` in both directions, High scores, Settings, Rank, Shot Type, and Stage 1 (`59.9 fps`, `0.5–0.8 ms`).
- PPSSPP Extra Stage run (`b18_extra`, Shot Type C): verified unlocked `Extra Start`, `Type C - Power` selection, Extra Stage with orange Yin-Yang orbs and 1 starting bomb, Bomb C crimson light curtains, Extra midboss tile openings, purple/green/crimson stage sections, Rika pre-boss dialogue (`EXRIKA_SMILE`), seamless 128×96 Evil Eye Sigma sprite, open mechanical eye emblem (shifting violet-crimson to crimson-gold in Phase 9), expanding dotted rings, blasts, bouncing billiard balls and 5-laser fan, death beam disintegration (+3,000,000 score jump), post-boss dialogue, 4-row `Extra Clear` bonus screen (`Bonus 51430`), and `< Extra >` High scores (`5081080 Cleared Extra 2026-12-31`). Frame rate stayed at `59.9 fps` with `0.3–2.9 ms` work time throughout.

### Not tested / guesses
- **Real PSP hardware:** Builds 12–18 have only run in PPSSPP; PSP-1000 memory headroom (6.25 MB base + 10.25 MB peak song buffer = 16.50 MB) is unverified on hardware.
- **Original comparison:** Extra Stage patterns, timings, and boss visuals were translated from ReC98 without a side-by-side PC-98 emulator capture.
- **Bomb C picture (`bomb3.pi`) in PPSSPP:** the crimson light curtains were captured in `b18_extra6.png`; the brief `bomb3.pi` window fell between 2-second screenshots and was verified by PC tests (`test_shottypes_and_bombs`).
- **Japanese overlay images:** `all.pi`, `but.pi`, and `extra.pi` are omitted because the port uses English plain-text menus and result screens.
- **Instrument balance:** `stage5.m` and `boss5.m` use the converter's estimated balance and were not auditioned side-by-side against a real PC-98.

## Final handoff checklist (`docs/HANDOFF.md`)

- [x] Builds 13–18 completed with one local commit and tag each (`build-13` through `build-18`).
- [x] Stages 1–5, Good/Bad endings, Staff Roll, Final Verdict, all 3 shot types/bombs, and Extra Stage playable start to finish.
- [x] Zero compiler warnings in `port/build.sh`; all PC unit tests and 63/63 `play_test` runs pass.
- [x] Every stage and boss emblem visually checked in PPSSPP at `59.9 fps` and well below `16 ms`.
- [x] No game data, `TH02.DAT`, `previews/`, `port/art/`, `port/dist/`, or temporary PNGs committed to Git.
- [x] Open gaps (real PSP hardware since Build 11 / PSP-1000, side-by-side PC-98 comparison, estimated instrument balance, future practice mode/replays) remain honestly documented above.

## Build 19: review of Builds 13-18

Every boss, midboss and shot type was compared with `th02_main.asm`.

### Fixed
- **Meira's line:** one joined line instead of separate 16x16 tiles. Its pieces also burst in order; in the original the first pieces after a corner burst before the last ones ahead of it, which left a gap. Hit areas are unchanged.
- **Shot B homing never worked in play:** the target was cleared before the shots were fired. It now lasts until the next frame, like the original's, and is the lowest enemy on the screen. The midbosses of Stages 1-4 are targets too; Marisa only is without orbs.
- **Evil Eye Sigma's lasers** stayed for 111 frames instead of 1: the sprite number `0x6F` had been taken for the duration.
- **Mima:** her body, orbs and beam now have two thirds of the original's hit areas, like everything else. She flashes white when hit.
- **Marisa** can be touched while she is being hit, like in the original.
- **Emblems** of the Stones, Mima and Sigma were always shown; now only around attacks.

### Tested
- New PC tests: Meira's line has no gaps, homing during play, and Mima's second form on all four difficulties.
- Seen in PPSSPP (59.9 fps): Meira's zigzag, V and diamond, shots B and C at full power with their bombs, the Stones, both of Mima's forms, Sigma's first and laser phases, the Bad Ending (shot A), the Good Endings of shots B and C, and Verdict to High Scores.

### Not tested
- A real PSP, and a side-by-side comparison with a PC-98 emulator.
- The Bad Endings of shots B and C and the Good Ending of shot A were not seen in PPSSPP during this review.
