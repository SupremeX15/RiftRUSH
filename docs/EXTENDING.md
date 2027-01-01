# Extending RIFT RUSH

Everything gameplay-defining lives in tables and small self-contained files, so most additions are a local edit plus one or two switch cases. After any change, rebuild and run `--self-test --verbose`; several tests assert library sizes and invariants and will tell you what else to update.

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" `
    RiftRush.sln /p:Configuration=Release /p:Platform=x64 /m /v:minimal /nologo
.\bin\Release\RiftRush.exe --self-test --verbose
```

---

## 1. Add a track pattern

File: `src/WorldGenerator.cpp`, function `WorldGenerator::BuildPatterns()`.

Every pattern is a `Pattern` built with local helpers:

```cpp
Pattern p = fresh("Pattern Name", /*tier*/ 2, /*challenge*/ false, /*breather*/ false);
O(p, ObstacleType::LowBarrier,  W1, /*lane*/ 0, DIM_NORMAL);   // obstacle at dx, lane, dimension mask
O(p, ObstacleType::LaserGate,   W2, 1, DIM_SHADOW);
K(p, PickupType::EnergyFragment, W2 + 70, 0, DIM_NORMAL, 64);  // pickup; optional height
Coins(p, W2 - 45, 1, DIM_BOTH);                                // 4 coins, 46 px apart
Arc(p, W3, 2, DIM_BOTH);                                       // 3-coin jump arc
K(p, PickupType::ShadowPrism, W3 + 60, 2, DIM_SHADOW);         // Shadow Prisms MUST be Shadow-only
Push(p, /*tail*/ 220, /*gap*/ 155, /*powerupDx*/ 300, /*powerupLane*/ 1); // finishes & registers the pattern
```

Useful anchors: `W1 = 80`, `W2 = 520`, `W3 = 960`, `W4 = 1400` (px from pattern start).

**Validator rules** (`WorldGenerator::ValidatePatterns`, run at startup and in `--self-test`):

- Waves (obstacles sharing the same dx) must be at least **440 px** apart.
- In each dimension, a non-challenge wave must leave at least one **clean lane**; stacking two obstacles on the same lane at the same x is rejected.
- A wave that blocks all three lanes must force one action everywhere (all Low Barriers → jump, all Laser Gates/Hover Sentries → slide). Only **challenge** patterns may contain forced waves.
- Forced sequences: only jump → slide is supported; consecutive forced waves need ≥ 1200 px, a forced jump needs a tail ≥ 700 px, a forced slide ≥ 400 px. Challenge patterns need at least one forced wave.
- Breathers (`breather = true`) must contain no obstacles.
- Power-up slots (`puDx >= 0`) must be ≥ 90 px from any obstacle and must not overlap a pickup in the same lane; obstacles too close are rejected.
- A Shadow Prism must use `DIM_SHADOW`. Pickup dx must lie within `[0, length]`.
- The required challenge names `Jump School`, `Slide Tunnel`, `Rift Gauntlet` must remain.

Tier weights and gating are in `WorldGenerator::choosePattern` / `update` — patterns in the current max tier get a 1.65× weight; challenge patterns are limited to one every few chunks; breathers need spacing and cannot repeat.

**Tests to update:** `SelfTest.cpp` has a "library contains at least 20 authored patterns" threshold (now 22, so adding is fine) and tier/pacing checks. The most important check is the fairness solver run over 96 generated runs; if your pattern makes a run impossible, it will report a failing seed/difficulty/dimension with a debug dump of the failing wave.

---

## 2. Add or change a character

1. `src/Types.h` → `Characters()`: add an entry `{name, title, cost, style, primary, secondary, accent, trail, perk}`.
2. `src/Constants.h`: bump `CHARACTER_COUNT` (currently 4). Check that places iterating characters adapt:
   - `SaveData::unlockedChars` is a `std::array<bool, CHARACTER_COUNT>`; new saves default with only index 0 unlocked — update the default initializer `{true, false, ...}`.
   - `UIManagerMenus.cpp` (`drawCharacters`) lays out cards in a row of four; for five or more you will need to reduce card width or paginate.
   - `SaveSystem::recordRun` stores the character name; nothing else is index-specific.
3. `src/CharacterArt.cpp`: styles are selected by the `style` integer and the colour palette from the `CharacterDef`:
   - `MakePalette(def, dimBlend)` derives light/shadow/glow colours.
   - `DrawHead` (style 2 adds the Wraith hood), `DrawRunnerBody` (accessories such as the crown, scarf, heavy armour, ember trail), `DrawRunnerEffects` (trail/aura flavour).
   - A new style value falls back to the default silhouette with your colours; adding a branch in `DrawRunnerBody`/`DrawHead` gives it a unique look. The same functions draw the menu preview, so nothing else is needed.
4. Tests: `SelfTest.cpp` asserts "four runners with ascending coin prices (0/150/350/600)" — update the expected count and prices. The unlock tests use VOLT/WRAITH/EMBER costs.

---

## 3. Add or change a power-up

1. `src/Types.h`: add the value to `PowerUpType` (before `Count`) and a case in `PowerUpInfo()` with `{name, shortName, desc, color}`.
2. `src/PowerUp.cpp`: add a duration in `BaseDuration()` and activation handling in `activate()`. Add a query helper in `PowerUp.h` if the effect is new.
3. `src/GameRun.cpp`:
   - `collectPickup` → `case PickupType::PowerUp` (score, SFX, particles, special behaviour such as Recharge's energy refill or Shield's pulse).
   - Apply the effect where relevant: `processPickups` (magnet), `updateRun` (speed multiplier in `PowerUpManager::speedMultiplier()`, charts via `powerups_.scoreMultiplier()`), `processObstacles` (shield absorption).
4. `src/Pickup.cpp` → `DrawPowerUpOrb` draws the glyph/short name; add an icon branch for a new type.
5. `src/UIManagerOverlays.cpp` → the HUD badge loop has a fixed `list[4]` of timed power-ups; add new timed types there (Shield is special-cased with a pulse ring). `UIManagerPanels.cpp` (Records achievements) may need the same list only if you add achievements for it.
6. `--self-test`: tests assert "exactly five power-up types exist" and each duration/effect; update them alongside the change.

---

## 4. Add an environment (biome)

1. `src/Types.h` → `Environments()`: append an `EnvDef` with Normal and Shadow names, subtitles, six sky colours, far/near tints, two accents per realm, fog and lane colours, and a `motif` (0 ringed planet, 1 binary moons, 2 eclipse sun, 3 halo gate).
2. `src/Constants.h`: bump `ENV_COUNT` and extend `TIER_UNLOCK_METERS` (best-distance thresholds).
3. `src/Background.cpp` → `drawSkyOne` draws the motif from `env.motif`; add a branch for a new motif if desired. Skyline images are looked up by `(envIndex, shadow, near/far)` through `AssetManager::Skyline`.
4. Generate matching skyline layers with `scripts/generate_textures.py` (add the new palette/biome there) and save as `assets/textures/sky_far_<n>_n.png`, `sky_far_<n>_s.png`, `sky_near_<n>_n.png`, `sky_near_<n>_s.png` where `<n>` is the environment index. The loader checks for these files at startup.
5. Test: `SelfTest.cpp` asserts "four environments with distinct names and motifs" and tests the 0/350/1100/2200 thresholds — update both. The environment rotation, HUD pill and Records totals adapt automatically.

---

## 5. Add a daily mission or achievement

Missions:

1. `src/Types.h` → `MissionTemplates()`: add `{name, desc, goal, reward, kind}`. `kind` maps to a `RunStats` field.
2. `src/SaveSystem.cpp` → `ApplyRunToMission`: add a `case` for the new kind. Cumulative kinds take `+= value`, single-run kinds take `max(stored, value)` (update the single-run `if (kind == 4 || kind == 6 || kind == 7)` list). Also widen the clamp in `MissionKindFor` (`ClampT(templateId, 0, 7)`) to the new template count.
3. `SelfTest.cpp` checks that the three daily missions are distinct and counts 8 templates — update the count.

Achievements:

1. `src/Types.h` → `AchievementDefs()`: add `{title, desc, goal, kind}`.
2. `src/SaveSystem.cpp` → `achievementProgress`: map `kind` to a progress value. Bump `ACHIEVEMENT_COUNT` in `Constants.h`.
3. `UIManagerPanels.cpp` draws the records list dynamically from `AchievementDefs()` in a fixed-height panel; check the list still fits (roughly 10 rows at the current spacing).
4. `SelfTest.cpp` tests achievements by index (the "eight single-run achievements unlock together" check and progress expectations) — update them.

Mission selection uses `missionDate` + an LCG shuffle over the template list, so new templates are picked up automatically. Rewards are paid only by `claimMission` via the Missions screen.

---

## 6. Regenerate or add art / audio

- **Textures**: `python scripts/generate_textures.py` rewrites the PNGs in `assets/textures/` (Pillow + numpy). To add a texture, generate it there and load it in `AssetManager::load` (add a `Texture2D` member/accessor in `AssetManager.h`). Textures are original procedural drawings; keep raylib's texture size limits in mind (everything is power-of-two or small).
- **SFX / music**: `python scripts/generate_audio.py` rewrites `assets/audio/*.wav` and the three OGGs (numpy synthesis, ffmpeg for encoding OGG Vorbis). To add an SFX:
  1. extend `enum class Sfx` in `src/AudioManager.h` (keep `Count` last),
  2. add the filename to `sfxFile`, a mix gain in `baseVolume`, and the per-track loudness in the generator,
  3. call `audio_.play(Sfx::YourSfx)` where it should fire.
- **Fonts**: `AssetManager` loads Orbitron (display/heading) and Rajdhani (body/UI) from `assets/fonts/`. Replacing them is a drop-in as long as the filenames stay the same or `AssetManager.cpp` is updated. Keep OFL license files alongside any new fonts.

---

## 7. Tuning tables (quick reference)

| What | Where |
|---|---|
| Window/lane geometry, speeds, shift cost/regen, environment interval, unlock thresholds, UI palette | `src/Constants.h` |
| Characters, environments, achievements, mission templates, power-up descriptions, save model | `src/Types.h` |
| Pattern library and validator | `src/WorldGenerator.cpp` |
| Jump/slide/lane/dash physics | `src/Player.h` (`JUMP_VELOCITY`, `GRAVITY`, `JUMP_CUT_VELOCITY`, `DASH_*`, `SLIDE_*`) and `src/Player.cpp` |
| Combo window, difficulty ramp, near-miss scoring, death timing | `src/GameRun.cpp` (top-of-file constants, `registerNearMiss`, `triggerDeath`) |
| Shift timing, cost, regen, cooldown | `src/RealityShift.h` / `.cpp` |
| Power-up durations and multipliers | `src/PowerUp.cpp` (`BaseDuration`), `src/PowerUp.h` (`speedMultiplier`, `scoreMultiplier`) |
| Spawn cadence, bad-pattern cooldown | `src/WorldGenerator.cpp` (`reset`, `spawn`) |
| Save format | `SaveSystem::save` / `SaveSystem::load` (versioned with `version=2`; older `version=1` files without `tutorialDone` load with the tutorial pending and are rewritten as v2 on the next save) |
| Tutorial steps and distances | `src/GameRun.cpp` (`TUTORIAL_STEPS`, `TUTORIAL_PROMPT_DISTANCE`, `TUTORIAL_X_*`, `setupTutorialWorld`, `updateTutorial`, `finishTutorial`) |
| Tutorial prompt text | `src/UIManagerOverlays.cpp` (`kTutTitles`, `kTutSubs`, `kTutMarkers`, `kTutColors`, key-token row) |
| Home screen layout | `src/UIManagerMenus.cpp` (`UIManager::drawHome`) |

After changing any constant covered by a self-test (durations, costs, thresholds, counts), update the matching expectation in `src/SelfTest.cpp` and re-run the suite, the autoplay soak and the tour.

---

## 8. Home screen, tutorial and QA drivers

- **Launch flow:** `Game::State` (`src/Game.h`) begins with `Home`; `ScreenId::Home` is likewise the first enum value in `UIManager.h`. `Game::init()` starts on Home and `Game::setupTour()` also captures it first. `UIManager::drawHome` emits `UiAction::EnterMenu`, which `Game::handleUiResult` handles by playing the click and calling `goTo(State::MainMenu)`. Every other return path (Pause → Menu, Game Over → Menu, sub-screen Esc/Back) goes to `MainMenu` directly. If you add a new state, add it to `State`, `ScreenFor`, the update/render switches and the tour.
- **Tutorial staging:** `WorldGenerator::beginTutorial()` clears obstacles/pickups, sets `tutorialMode_` and parks `spawnCursor_` far ahead so `update()` skips procedural spawning; `addTutorialObstacle()` / `addTutorialPickup()` push world-space objects with a non-zero `tag` (lesson index + 1); `endTutorial()` removes all tagged objects, leaves other objects alone and sets `spawnCursor_ = SPAWN_X + 420` for a short breather. `Game::startRun()` calls `setupTutorialWorld()` when `forceTutorial_` is set or (`!save_.tutorialDone` and not a tour/autoplay/tutorial-test run).
- **Editing or adding a lesson:** adjust the `TUTORIAL_*` constants and the tagged objects created in `Game::setupTutorialWorld()` in `GameRun.cpp`, update `updateTutorial()` (including the live-injected lane wall at step index 2 and the dynamic dimension mask at step index 3), bump `TUTORIAL_STEPS`, extend `kTutTitles` / `kTutSubs` / `kTutMarkers` / `kTutColors` and the key-token row in `UIManagerOverlays.cpp`, and update the HUD state fields in `UIManager.h` / `Game::buildHud()`. If the lesson count changes, the tour's tutorial waits (`tutorialCompleteTimer_` thresholds in `GameQa.cpp`), the `--tutorial-test` timeout and the self-test generator checks may need matching updates. Keep lesson objects tagged so `endTutorial()` can remove them.
- **Save flag:** `SaveData::tutorialDone` lives in `src/Types.h`; `SaveSystem.cpp` reads/writes `tutorialDone=0/1`, `Sanitize` sets `version = 2`. Adding more v2 fields is backward compatible as long as missing keys default cleanly in `load()`.
- **Settings replay:** `UiAction::ReplayTutorial` (emitted by the Settings button in `UIManagerPanels.cpp`) is handled in `Game::handleUiResult`, which clears `save_.tutorialDone`, saves, and calls `requestNewRun()`.
- **QA modes (`GameQa.cpp`):**
  - `--tour`: Home → Main Menu → Runners → Missions → Records → Settings → How to Play → tutorial run (captures `07_tutorial` at ~1.95 s and `08_tutorial_complete` when the banner is fully opaque) → normal run (`09_run_normal`, `10_run_shift`, `11_run_shadow`, `12_run_jump`, `13_run_slide`, `14_run_nearmiss`) → pause (`15_pause`) → game over (`16_gameover`). Tour mode runs with `forceTutorial_` for the tutorial section, `godMode_ = true` and `botEnabled_ = true`, and scripted lane/jump/slide/shift actions in `updateTour`.
  - `--tutorial-test`: starts a tutorial run (`forceTutorial_ = true`), lets the ordinary bot play with **no** god mode, logs each lesson, fails on death/timeout (40 s) or if `save_.tutorialDone` is false at completion, and returns the exit code from `Game::run()` (`qaExitCode_`).
  - `--tour`, `--autoplay` and `--tutorial-test` set the raylib `FLAG_WINDOW_HIDDEN` flag and pace themselves with `ClearWindowState(FLAG_VSYNC_HINT)` + `SetTargetFPS(60)` instead of waiting on vertical blank in a hidden (and possibly occluded) window; add the new flag to `hiddenQa` in `Game::init()` if you add another unattended mode. Keep `--save-dir` pointed at a temp folder when running them.
