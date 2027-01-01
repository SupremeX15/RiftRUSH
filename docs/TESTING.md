# RIFT RUSH — Testing Report

All results below were produced on Windows with the shipped source and the Release x64 build in `bin\Release\RiftRush.exe`. Raw evidence for the two text-based suites is kept next to this file:

- [`self-test-output.txt`](self-test-output.txt) — full `--self-test --verbose` output (163 checks)
- [`tutorial-test-output.txt`](tutorial-test-output.txt) — `--tutorial-test` log (bot clears the guided tutorial without invulnerability)
- [`autoplay-soak.txt`](autoplay-soak.txt) — 90-second `--autoplay` log
- [`screenshots/`](screenshots) — 17 PNGs written by `--tour`

## 1. Build

| Item | Result |
|---|---|
| Toolchain | Visual Studio 2022 Community, MSBuild 17.x, MSVC v143, Windows 10 SDK, x64 |
| Command | `MSBuild RiftRush.sln /t:Rebuild /p:Configuration=Release /p:Platform=x64 /m /v:minimal /nologo` |
| Result | **Success, exit code 0, 0 errors, 0 warnings** |
| Output | `bin\Release\RiftRush.exe` |
| Runtime | raylib 5.5 is linked statically (`third_party/raylib/lib/raylib.lib`); the CRT is linked dynamically (`/MD`), so no extra DLLs need to be copied. |

Notes from bring-up: the vendored raylib import library expects the DLL CRT; switching the project from `/MT` to `/MD` (Release) / `/MDd` (Debug) resolved the initial `LNK2001 __imp_*` link errors. Both Debug and Release configurations are defined in the project.

## 2. Self-test (`--self-test --verbose`)

```
SELF-TEST SUMMARY: 163 passed, 0 failed, 163 total
Self-test result: PASS (0 failures)
```

Coverage by area (counts of checks):

| Area | What is verified | Representative results |
|---|---|---|
| Pattern library & validator | 22 authored patterns; tier spread; challenge/breather/prism presence; dimension masks; validator rejects bad waves, tight spacing and short tails | `all 22 hand-authored patterns pass validation`; tiers `4/6/7/5`; forced-action challenges `3` |
| Generator & fairness | Lead-in, spawn edge, world bounds/masks, pool sizes, determinism, seed variation, passability in **both** dimensions at max boost speed, power-up cadence | `every generated run is passable in BOTH dimensions at max boost speed (96/96 runs, normal 96, shadow 96, 5371 chunks)`; lead-in min x `1392 px`; peak pools `28` obstacles / `61` pickups; `12` power-ups in 60 s at 700 px/s |
| Guided tutorial & save v2 | Fresh profile has `tutorialDone=false` and `version=2`; `tutorialDone` round-trips and is written as `tutorialDone=1`; legacy `version=1` save without the key loads with the tutorial pending and is upgraded to v2; `beginTutorial()` clears the track and holds procedural spawning; tagged lesson hazards/pickups survive in tutorial mode; `endTutorial()` removes only tagged hazards and resumes spawning from the right edge after a breather | 9 new checks (4 in "Procedural generation fairness", 5 in "Save system persistence"), all pass (`beginTutorial clears the runway and enters tutorial mode`, `legacy v1 save loads with the tutorial pending and is upgraded to v2`, `endTutorial resumes procedural spawning after a breather, from the right edge`, …) |
| Save system | Default profile, `.dat` creation, full round-trip of profile/career/scores/settings/missions/achievements, backup creation, corrupt-primary recovery from `.bak`, directory creation | 22 checks (17 original + 5 for `tutorialDone` / v1 → v2), all pass (`corrupt primary file recovers from the .bak backup`, …) |
| Missions | Deterministic daily selection, goal/reward from templates, refresh on new date, accumulation of cumulative vs best single-run goals, clamping, claim rules, refresh-before-apply on stale dates | 14 checks, all pass |
| Achievements & unlocks | Simultaneous multi-unlock, progress tracking, no double-award, coin-gated runner unlocks, failed unlock leaves state untouched, full-roster achievement, environment thresholds (0/350/1100/2200 m) | `eight single-run achievements unlock together (8 new)`, `unlocking EMBER deducts 600 coins`, `environment unlocks follow the 0/350/1100/2200 m thresholds` |
| Power-ups | Five types, durations (Magnet 8 s, Speed Boost 5.5 s ×1.30, Score Multiplier 10 s ×2, Shield one hit, Recharge instant), expiry order, refresh does not exceed base duration | `shield absorbs exactly one hit`, `shield cannot absorb a second hit`, `speed boost (5.5 s) expires before magnet` |
| Reality Shift | Start state, instant flip, 20 energy cost, cooldown, 0.33 s blend/kick, regen 6/s after delay, refusal without energy, denied flash decay, clamping at 100, alternating flips, smooth reverse blend | `shift transition finishes in ~0.33 s with full kick`, `energy regenerates at 6/s after the short delay`, `five shifts alternate dimensions and land in Shadow` |
| Collision & hitboxes | Rectangle and circle overlap, edge-touch, per-hazard roles (jump / slide / lane change), depth scaling of far-lane hitboxes, visibility by dimension | `jump 100 px clears a LowBarrier`, `a LaserGate outlasts the full jump apex (slide only)`, `slide clears / standing hits HoverSentry`, `Monolith cannot be jumped or slid under` |
| Player feel | Variable jump (full apex 129.3 px, 0.53 s; tap apex 43.3 px), coyote/buffer, slide timing (0.30–1.30 s, 34 px hitbox), fast-fall, slide-on-landing, lane change (≈0.115 s), re-steer, clamps, dash distance/duration/cooldown/invulnerability/return | `dash travels ~168 px (168.0 px)`, `dash lasts ~0.26 s (0.26 s)`, `dash enters a 1.65 s cooldown`, `held slide extends up to 1.30 s (1.31 s)` |
| Content consistency | 4 runners with costs 0/150/350/600, 4 environments with distinct names/motifs, 10 achievements + 8 mission templates, 5 power-ups named/described, format helpers, date key | all pass |

### Testing notes and fixes made during QA

- The test suite was written together with the implementation and first compiled/run after the first successful build. Of 154 checks, 11 failed on the first run. Resolving them improved both the product and the tests:
  - **Product fixes**: `RealityShift` now uses a 0.33 s transition and its energy update carries the remainder of a large `dt` past the regeneration delay instead of dropping it (the old 0.05 s clamp silently discarded time in tests); the dash now always starts a full 1.65 s cooldown from the end of the burst; the airborne test hook opens the coyote window so it genuinely simulates walking off a ledge.
  - **Test fixes where the expectation was wrong**: the Laser Gate check originally asserted a 100 px jump clears the gate, contradicting the design that gates are slide-only; the five-shift check expected `Normal` for an odd number of flips; the spawn-edge bound was tightened to the actual spawn point (`>= SPAWN_X`) and the future-spawn bounds widened because the generator intentionally spawns whole patterns up to ~1400 px ahead of the spawn line.
- **Fairness solver bug**: the solver initially reported every run as impassable. Diagnosis showed the test's obstacle capture (sampling screen x at 900 px per frame) aliased distinct waves onto the same quantised x, collapsing history. Capturing with absolute world distance fixed the test; the solver then reported 96/96 runs passable in both dimensions and 22/22 patterns valid.
- Three authored patterns ("Twin Sidestep", "Shadow Circuit", "Null Lattice") were added to exceed the 20-pattern library target; all validate and pass the fairness runs.
- After adding the Home screen and guided tutorial, 9 self-test checks were added for the tutorial generator hooks (`beginTutorial` / `addTutorial*` / `endTutorial`), the new save field and the v1 → v2 save upgrade; all 9 passed on the first run (154 → 163 total).

### Guided tutorial end-to-end (`--tutorial-test`)

`--tutorial-test` launches the real game loop in a hidden window, forces a fresh tutorial run (`forceTutorial_`), and lets the **ordinary autoplay bot** play without god mode and without any scripted tutorial actions or UI input. It logs each lesson as it becomes active, fails on death or after 40 s, and at completion requires `save_.tutorialDone` to be true and writes it out. It also works on a profile that already has `tutorialDone=1` (the flag is forced for the run), so it can be re-run repeatedly.

From [`tutorial-test-output.txt`](tutorial-test-output.txt) (fresh temp profile, exit code 0):

```
[TUTORIAL-TEST] lesson 1 active at t=0.00 s (dist=0 m)
[TUTORIAL-TEST] lesson 2 active at t=2.94 s (dist=83 m)
[TUTORIAL-TEST] lesson 3 active at t=4.69 s (dist=135 m)
[TUTORIAL-TEST] lesson 4 active at t=6.50 s (dist=192 m)
[TUTORIAL-TEST] lesson 5 active at t=7.95 s (dist=238 m)
[TUTORIAL-TEST] PASS: tutorial completed at t=9.54 s, dist=291 m, coins=10, tutorialDone=1
```

- Every lesson advanced through the real gameplay rules (hazards tagging, passing checks, the live lane-wall injection, the dynamic dimension mask on the shift wall, and the dash completion) without the runner dying; the save file afterwards contains `# RIFT RUSH save file v2`, `version=2`, `tutorialDone=1`.
- Run twice against the same profile: the second run completed in 9.55 s (`dist=291 m, coins=10`) and again wrote `tutorialDone=1` (idempotent).
- Timings vary by a few hundredths of a second between runs because the mode is paced by the frame timer; distances, coins and the 5-lesson order are stable.
- What this does *not* cover: `TAB` skip, the Settings **REPLAY TUTORIAL** click path, and the Home screen key/click input were not exercised through real keyboard/mouse events; they are covered by code review (and the tutorial's rendering/timing by the tour, below).

## 3. Autoplay soak (`--autoplay --run-seconds 90`)

A heuristic bot drives the real input path (`PlayerInput`): lane planning with arrival/leave windows, jump/slide timing computed from the jump physics, dash for emergencies, safe Reality Shifts, and automatic restarts. The final build runs this mode in a hidden window with `ClearWindowState(FLAG_VSYNC_HINT)` + `SetTargetFPS(60)` (see §5 issue 6).

From [`autoplay-soak.txt`](autoplay-soak.txt) (final build, 90 s, temp profile, `--seed 20261228` default):

| Metric | Run 1 | Run 2 | Combined / final |
|---|---|---|---|
| Score | 15,894 | 6,978 | best 15,894 |
| Distance | 1,554 m | 898 m | 2,452 m total |
| Survival time | 37.3 s | 24.8 s | — |
| Coins | 128 | 64 | 192 |
| Near misses | 25 | 13 | 38 (max combo 24) |
| Reality Shifts | 7 | 4 | 11 |
| Shadow Prisms | 17 | 17 | 34 |
| Power-ups collected | 10 | 5 | 15 |
| Environments seen | — | — | 3 of 4 (envs=3/4) |
| Average FPS | — | — | **59.9** (min sample 34.0 in the first 5 s window) |

Observations:

- Both runs ended in a death, the death sequence completed, stats were recorded, and the bot restarted automatically into a second run — the death/restart/stat pipeline works in the real loop.
- Speed reached the high end (run 1 died at 1,179 px/s and 1,554 m, reaching the maximum-speed regime), 3 environments rotated in, and all pickup types, power-ups and near-miss combos occurred (max combo 24 in run 1).
- The bot is not perfect: both deaths were Low Barriers at speed (`[DEATH] type=0`): run 1 at 1,179 px/s while sliding under a barrier at lane 1, run 2 at 923 px/s while airborne at h=31 px with vy=-1155 (a late jump). This is the bot's limitation, not a blocker: the self-test fairness solver proves the generated layouts are passable, and humans have jump buffering/coyote timing the heuristic does not fully exploit.
- FPS stays at the 60 FPS cap. The 34.0 FPS minimum is a one-frame hitch at process start-up (first sample window); steady-state progress lines are 59.2–59.9.
- A separate tutorial-endurance check is the `--tutorial-test` run described in §2; the bot clears all five lessons without invulnerability.
- Compared with the earlier (pre-Home) 90 s soak, run 1 more than doubled its distance (2,316 m total → 2,452 m), consistent with the bot's heuristic variance across seeds/chunk choices, not a rules change to gameplay (the only gameplay additions are Home/tutorial UI and the tutorial gating, which autoplay skips).

Bugs found and fixed thanks to autoplay/death diagnostics:

1. **Off-lane "ghost" collision** — the runner could be hit by a hazard on the runway they were leaving (hitboxes of neighbouring runways overlap in screen space). Collision is now strictly lane-based for the runner's current runway; the death log confirmed the fix (later deaths were same-lane contact).
2. **Autoplay only restarted once** — the restart timer was not re-armed when a later run ended; fixed so any number of consecutive runs execute.

## 4. Persistence

Two scripted `--tour` sessions were run back-to-back against the same fresh temporary profile (`--save-dir <temp>\persist`), each triggering a real death and save (2027-01-01 local date):

| Key | After session 1 | After session 2 |
|---|---|---|
| `version` / `tutorialDone` | 2 / 1 | 2 / 1 |
| `totalRuns` | 1 | 2 |
| `totalCoins` / `lifetimeCoins` | 21 / 21 | 42 / 42 |
| `bestScore` | 853 | 853 |
| `bestDistance` | 318.01 | 318.06 |
| `totalDistance` | 318.01 | 636.07 |
| `highscore0` | `853\|318.0\|21\|NOVA\|2027-01-01` | unchanged |
| `highscore1` | empty | `853\|318.1\|21\|NOVA\|2027-01-01` |
| `totalShifts` / `totalNearMisses` / `totalPowerups` | 2 / 1 / 2 | 4 / 2 / 4 |
| `bestCombo` | 1 | 1 |
| Mission progress (`mission0` / `mission1` / `mission2`) | `6\|853\|4000\|100\|0`, `5\|2\|3\|75\|0`, `3\|0\|5\|100\|0` | `6\|853\|4000\|100\|0`, `5\|3\|3\|75\|0`, `3\|0\|5\|100\|0` |
| Achievement progress | `1,0,1,1,318,318,853,21,1,2` | `1,0,2,1,318,318,853,42,1,4` |

- Accumulation across sessions works, high scores sort correctly, missions keep separate cumulative/best semantics, settings persist, and `tutorialDone=1` stays set across sessions.
- The profile is written as `# RIFT RUSH save file v2` with `version=2` and `tutorialDone=1` on a fresh profile because the tour runs the tutorial section (which completes and sets the flag) before the normal run ends.
- The default profile path was checked separately: launching without `--save-dir` logs `save=C:\Users\avinash\AppData\Roaming\RiftRush\save.dat` (`%APPDATA%\RiftRush\save.dat`). The smoke launch (§7) used `--save-dir` so the real profile stayed clean for the user's first play.
- Save corruption recovery is covered by the self-test (corrupt primary file → `.bak` backup loaded → subsequent saves valid); legacy `version=1` loading and `tutorialDone` persistence are covered in §2.
- Note: since the final tour's normal run is preceded by the tutorial run, its run seed differs from the earlier report; the lower score/distance (853 / ~318 m vs 1,001 / ~321 m) is ordinary seed variance, not a regression (the self-test's 96-run fairness suite is unchanged and passes).

## 5. Screenshot tour (`--tour`)

```
[TOUR] shot 00_home saved
[TOUR] shot 01_main_menu saved
[TOUR] shot 02_characters saved
[TOUR] shot 03_missions saved
[TOUR] shot 04_records saved
[TOUR] shot 05_settings saved
[TOUR] shot 06_how_to saved
[TOUR] shot 07_tutorial saved
[TOUR] shot 08_tutorial_complete saved
[TOUR] shot 09_run_normal saved
[TOUR] shot 10_run_shift saved
[TOUR] shot 11_run_shadow saved
[TOUR] shot 12_run_jump saved
[TOUR] shot 13_run_slide saved
[TOUR] shot 14_run_nearmiss saved
[TOUR] shot 15_pause saved
[TOUR] shot 16_gameover saved
```

- All 17 captures are 1280×720 PNGs in `docs/screenshots/` and were reviewed (including `00_home`, `05_settings` with **REPLAY TUTORIAL**, `06_how_to` with the tutorial footer note, `07_tutorial` with the prompt panel + beacon + coin arc, `08_tutorial_complete` with the completion banner, and the renumbered gameplay/pause/game-over shots).
- The tour drives the real screens (Home and menus drawn by `UIManager`, a real tutorial run and a real bot-driven game run through the update loop, pause and game over overlays) and exits with code 0.
- Issues found and fixed through the tour:
  1. **Capture readback**: `LoadImageFromScreen()` produced a 1600×900 image of the desktop with mostly black pixels (the windowed OpenGL back buffer was not readable as expected under DPI scaling). Screenshots now read back the internal 1280×720 render target (`LoadImageFromTexture` + vertical flip), giving exact 1280×720 frames with the full art.
  2. **Shift HUD inconsistency**: during the 0.33 s transition the banner/pill used the visual blend (>50%) while the bottom status used the committed dimension, briefly contradicting each other. All labels now follow the committed destination dimension while colours still ease with the blend (see `10_run_shift.png`: "ENTERING SHADOW REALM" / "SHADOW ACTIVE").
  3. **Hover artifacts**: the OS cursor position caused an accidental hover highlight on the "Missions" button in the main-menu capture. Tour mode now ignores real mouse input.
  4. **Missing jump/slide captures**: the bot naturally prioritized surviving over posing, so `12_run_jump` / `13_run_slide` were skipped. The tour now scripts one clean jump and one clean slide when the lane is hazard-free and no shift transition is active (still routed through the normal `PlayerInput` path), so the captures show the runner clearly mid-jump/mid-slide.
  5. **Shift float text overlap**: `11_run_shadow` is taken after the shift's floating "SHADOW REALM" text has faded.
  6. **Unattended runs stalling in a visible window**: tour/autoplay runs occasionally hung in `EndDrawing()`'s buffer swap when the window was occluded or the session low on CPU. `--tour`, `--autoplay` and `--tutorial-test` now create a hidden window (`FLAG_WINDOW_HIDDEN`) and pace themselves with `ClearWindowState(FLAG_VSYNC_HINT)` + `SetTargetFPS(60)`; a full tour then completes reliably in 34.5–40.8 s wall clock, exit code 0.
  7. **Tutorial captures**: the tutorial section was added to the tour (`forceTutorial_` for one run): `07_tutorial` is taken at 1.95 s with the first "PRESS SPACE TO JUMP / OBSTACLE AHEAD" prompt visible, and `08_tutorial_complete` is taken while the 3.4 s completion banner is fully opaque (its fade-in is ~0.35 s). The tour then restarts a normal bot run for the remaining gameplay shots.
  8. **Multi-seed tour check**: `--tour` was run with seeds 1, 7, 42, 99, 2026, 5, 123 and 2025 into temp folders; all completed with exit code 0 and the full 17-shot set (see §10).

## 6. Audio & asset validation (programmatic)

| Check | Result |
|---|---|
| Textures present / loaded | 25 PNGs (9 generic FX + 8 far skylines + 8 near skylines); load log reports no missing texture errors |
| Fonts | Orbitron (Black, Bold) and Rajdhani (Regular, Medium, SemiBold, Bold) loaded; only informational raylib glyph warnings |
| SFX | 21 WAVs, all 44.1 kHz / 16-bit / stereo; durations 0.05–1.90 s; peak amplitude 0.92 (no clipping); RMS 0.11–0.58 |
| Music | 3 OGGs: menu 42.7 s (≈119 kbps), Normal run 65.1 s (≈142 kbps), Shadow run 58.2 s (≈139 kbps) |
| Runtime | Startup log: `sounds=21, tracks=3` |

**Not verified:** subjective audio quality (no listening test was possible in this environment), and music loop seamlessness by ear.

## 7. Launch smoke test

Launching `bin\Release\RiftRush.exe --save-dir <temp>` with no QA mode (default windowed mode, `Start-Process`, then terminated after 3.5 s):

- Process stayed alive (no crash on startup or during the first frames); the game opens on the Home screen, which is the first screen drawn at launch.
- Log: `INFO: RIFT RUSH: ready (assets=...\assets, sounds=21, tracks=3, save=<temp>\save.dat)`.

## 8. What was NOT tested

- **Human play-testing**: keyboard/mouse handlers, menu clicking, slider dragging, toggles, fullscreen toggle, pause/resume, Home-screen "any key/click" input, `TAB` skip in a real run, and clicking **REPLAY TUTORIAL** were not exercised interactively in this automated environment. The bot injects `PlayerInput` directly, `--tutorial-test` lets the bot clear the tutorial through normal gameplay rules (no UI input), and the tour switches screens through the same internal functions the UI actions call, so the UI action plumbing is only covered by code review, the tour's rendering/state paths, and the headless self-test.
- **Audio by ear** (see §6), including the Home screen/menu music hand-off and the tutorial success/completion stingers.
- **Fullscreen mode** visuals at other resolutions/monitors; the mouse→canvas mapping exists in code but was not exercised across displays.
- **Uncapped performance** (`--uncapped`): the flag exists and disables the cap, but no benchmark numbers were collected; observed capped performance is ~60 FPS.
- **Long-duration soak** beyond 90 s; the 90 s soak covered two complete runs and restarts. Mission claiming, runner unlocking and settings changes are covered by the headless self-test rather than by clicking the UI.
- **Tutorial skip/replay paths in a live UI session**: `finishTutorial(true)` (skip), `UiAction::ReplayTutorial` and the Home → Main Menu `EnterMenu` transition are compiled and wired, and the tutorial's generator/completion/save logic is covered by `--self-test` and `--tutorial-test`; the click/key event dispatch itself was not driven in a live window.
- **Multi-seed tour** was run for the screenshot/soak checks listed in §5 and §10; normal play uses random seeds.

## 9. Reproduce

```powershell
# Build (clean)
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" `
    RiftRush.sln /t:Rebuild /p:Configuration=Release /p:Platform=x64 /m /v:minimal /nologo

# Headless suite (exit code 0 = pass)
.\bin\Release\RiftRush.exe --self-test --verbose

# Guided tutorial end-to-end with the ordinary bot (exit code 0 = pass)
.\bin\Release\RiftRush.exe --tutorial-test --save-dir "$env:TEMP\rr_tutorial"

# Unattended soak (uses a throw-away profile)
.\bin\Release\RiftRush.exe --autoplay --run-seconds 90 --save-dir "$env:TEMP\rr_soak"

# Regenerate screenshots
.\bin\Release\RiftRush.exe --tour --save-dir "$env:TEMP\rr_tour" --shot-dir docs\screenshots
```

`--tour`, `--autoplay` and `--tutorial-test` create a hidden window and pace themselves with a 60 FPS frame timer instead of VSync so they complete reliably on an unattended desktop; normal play opens the window.

## 10. Multi-seed tour

`--tour` was run against fresh temp profiles with seeds 1, 7, 42, 99, 2026, 5, 123 and 2025 (hidden window, default 60 FPS timer, 70–90 s timeout each). These runs, like the §3–§5 runs, were produced with the Release x64 binary built from the final source; a clean `/t:Rebuild` afterwards also produced 0 warnings / 0 errors, and the self-test, tutorial-test, launch smoke test and one confirming tour (exit code 0, 17 shots, 40.8 s) were re-run on that clean build with the same results (§2, §7):

| Seed | Exit | Shots | Wall time |
|---|---|---|---|
| 1 | 0 | 17 | 35.8 s |
| 7 | 0 | 17 | 34.7 s |
| 42 | 0 | 17 | 35.1 s |
| 99 | 0 | 17 | 34.7 s |
| 2026 | 0 | 17 | 34.5 s |
| 5 | 0 | 17 | 34.7 s |
| 123 | 0 | 17 | 34.7 s |
| 2025 | 0 | 17 | 35.3 s |

Every seed produced the complete 17-shot set (Home → menus → tutorial prompt → tutorial completion → gameplay → pause → game over) and exited cleanly.
