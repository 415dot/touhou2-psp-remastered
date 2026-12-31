# Make one modern version instead of a faithful one

The first complete Stage 1 copied the original's rules and look. We replaced it with a modern version: smaller hit areas, slow movement, late bombs, new effects, menus and HUD. Keeping both was the alternative, but every later stage would then need two looks and two sets of tests.

The game's rules still run at 56.423 fps ([ADR 2](0002-run-at-original-speed.md)). The PSP draws 60 pictures a second and places moving things between their last two positions. This hides the repeated frames without changing the speed, and shows everything up to one frame late.

The faithful version stays available as the Git tag `build-8`.
