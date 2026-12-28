# RIFT RUSH — Testing Report

All results below were produced on Windows with the shipped source and the Release x64 build in `bin\Release\RiftRush.exe`. Raw evidence for the two text-based suites is kept next to this file:

- [`self-test-output.txt`](self-test-output.txt) — full `--self-test --verbose` output (154 checks)
- [`autoplay-soak.txt`](autoplay-soak.txt) — 90-second `--autoplay` log
- [`screenshots/`](screenshots) — 14 PNGs written by `--tour`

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
SELF-TEST SUMMARY: 154 passed, 0 failed, 154 total
Self-test result: PASS (0 failures)
```

Coverage by area (counts of checks):

| Area | What is verified | Representative results |
|---|---|---|
| Pattern library & validator | 22 authored patterns; tier spread; challenge/breather/prism presence; dimension masks; validator rejects bad waves, tight spacing and short tails | `all 22 hand-authored patterns pass validation`; tiers `4/6/7/5`; forced-action challenges `3` |
| Generator & fairness | Lead-in, spawn edge, world bounds/masks, pool sizes, determinism, seed variation, passability in **both** dimensions at max boost speed, power-up cadence | `every generated run is passable in BOTH dimensions at max boost speed (96/96 runs, normal 96, shadow 96, 5371 chunks)`; lead-in min x `1392 px`; peak pools `28` obstacles / `61` pickups; `12` power-ups in 60 s at 700 px/s |
| Save system | Default profile, `.dat` creation, full round-trip of profile/career/scores/settings/missions/achievements, backup creation, corrupt-primary recovery from `.bak`, directory creation | 17 checks, all pass (`corrupt primary file recovers from the .bak backup`, …) |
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

## 3. Autoplay soak (`--autoplay --run-seconds 90`)

A heuristic bot drives the real input path (`PlayerInput`): lane planning with arrival/leave windows, jump/slide timing computed from the jump physics, dash for emergencies, safe Reality Shifts, and automatic restarts. Default 1280×720 window, VSync on.

From [`autoplay-soak.txt`](autoplay-soak.txt):

| Metric | Run 1 | Run 2 | Combined / final |
|---|---|---|---|
| Score | 13,754 | 7,142 | best 13,754 |
| Distance | 1,419 m | 898 m | 2,316 m total |
| Survival time | 35.0 s | 24.8 s | — |
| Coins | 108 | 65 | 173 |
| Near misses | 24 | 13 | 37 (max combo 23) |
| Reality Shifts | 7 | 4 | 11 |
| Shadow Prisms | 12 | 18 | 30 |
| Power-ups collected | 8 | 5 | 13 |
| Environments seen | — | — | 3 of 4 (envs=3/4) |
| Average FPS | — | — | **59.9** (min sample 31.0 in the first 5 s window) |

Observations:

- Both runs ended in a death, the death sequence completed, stats were recorded, and the bot restarted automatically into a second run — death/restart/stat pipeline works in the real loop.
- Speed reached the high end (death at 923 px/s and above 1,100 px/s on the previous 45 s run), 3 environments rotated in, and all pickup types, power-ups and near-miss combos occurred.
- The bot is not perfect: both deaths were late jumps/lane choices on Low Barriers at speed (`[DEATH] type=0` logs in the evidence). This is the bot's limitation, not a blocker: the self-test fairness solver proves the generated layouts are passable, and humans have jump buffering/coyote timing the heuristic does not fully exploit.
- FPS stays at the 60 FPS cap. The 31 FPS minimum is a one-frame hitch at stream start-up (first sample window); steady-state is 59.7–60.2.

Bugs found and fixed thanks to autoplay/death diagnostics:

1. **Off-lane "ghost" collision** — the runner could be hit by a hazard on the runway they were leaving (hitboxes of neighbouring runways overlap in screen space). Collision is now strictly lane-based for the runner's current runway; the death log confirmed the fix (later deaths were same-lane contact).
2. **Autoplay only restarted once** — the restart timer was not re-armed when a later run ended; fixed so any number of consecutive runs execute.

## 4. Persistence

Two scripted `--tour` sessions were run back-to-back against the same temporary profile (`--save-dir %TEMP%\rr_persist`), each triggering a real death and save:

| Key | After session 1 | After session 2 |
|---|---|---|
| `totalRuns` | 1 | 2 |
| `totalCoins` / `lifetimeCoins` | 30 / 30 | 60 / 60 |
| `bestScore` | 1001 | 1001 |
| `bestDistance` | 321.58 | 321.58 |
| `totalDistance` | 321.58 | 641.40 |
| `highscore0` | `1001\|321.6\|30\|NOVA\|2026-12-28` | unchanged |
| `highscore1` | empty | `999\|319.8\|30\|NOVA\|2026-12-28` |
| `totalShifts` / `totalNearMisses` / `totalPowerups` | 3 / 1 / 2 | 6 / 2 / 4 |
| Mission progress | 2/8 shifts, 1001/4000 score, 30/30 coins | 6/8, 1001/4000, 30/30 (claimed flag 0) |
| Achievement progress | 1,0,1,1,321,321,1001,30,1,2 | 1,0,2,1,321,321,1001,60,1,4 |

- Accumulation across sessions works, high scores sort correctly, missions keep separate cumulative/best semantics, settings persist.
- The default profile path was checked separately: launching without `--save-dir` logs `save=C:\Users\avinash\AppData\Roaming\RiftRush\save.dat` (`%APPDATA%\RiftRush\save.dat`). The folder is created on first save; the test launch did not leave a profile behind (no run ended), so the real profile is clean for the user's first play.
- Save corruption recovery is covered by the self-test (corrupt primary file → `.bak` backup loaded → subsequent saves valid).

## 5. Screenshot tour (`--tour`)

```
[TOUR] shot 01_main_menu saved
[TOUR] shot 02_characters saved
[TOUR] shot 03_missions saved
[TOUR] shot 04_records saved
[TOUR] shot 05_settings saved
[TOUR] shot 06_how_to saved
[TOUR] shot 07_run_normal saved
[TOUR] shot 08_run_shift saved
[TOUR] shot 09_run_shadow saved
[TOUR] shot 10_run_jump saved
[TOUR] shot 11_run_slide saved
[TOUR] shot 12_run_nearmiss saved
[TOUR] shot 13_pause saved
[TOUR] shot 14_gameover saved
```

- All 14 captures are 1280×720 PNGs in `docs/screenshots/` and were individually reviewed.
- The tour drives the real screens (menus drawn by `UIManager`, live game simulated by the real update loop with the bot, pause and game over overlays) and exits with code 0.
- Issues found and fixed through the tour:
  1. **Capture readback**: `LoadImageFromScreen()` produced a 1600×900 image of the desktop with mostly black pixels (the windowed OpenGL back buffer was not readable as expected under DPI scaling). Screenshots now read back the internal 1280×720 render target (`LoadImageFromTexture` + vertical flip), giving exact 1280×720 frames with the full art.
  2. **Shift HUD inconsistency**: during the 0.33 s transition the banner/pill used the visual blend (>50%) while the bottom status used the committed dimension, briefly contradicting each other. All labels now follow the committed destination dimension while colours still ease with the blend (see `08_run_shift.png`: "ENTERING SHADOW REALM" / "SHADOW ACTIVE").
  3. **Hover artifacts**: the OS cursor position caused an accidental hover highlight on the "Missions" button in the main-menu capture. Tour mode now ignores real mouse input.
  4. **Missing jump/slide captures**: the bot naturally prioritized surviving over posing, so `10_run_jump` / `11_run_slide` were skipped. The tour now scripts one clean jump and one clean slide when the lane is hazard-free (still routed through the normal `PlayerInput` path).
  5. **Shift float text overlap**: `09_run_shadow` is taken after the shift's floating "SHADOW REALM" text has faded.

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

Launching `bin\Release\RiftRush.exe` with no arguments (default windowed mode, `Start-Process`, then terminated after 3.5 s):

- Process stayed alive (no crash on startup or during the first frames).
- Log: `INFO: RIFT RUSH: ready (assets=...\assets, sounds=21, tracks=3, save=...\RiftRush\save.dat)`.

## 8. What was NOT tested

- **Human play-testing**: keyboard/mouse handlers, menu clicking, slider dragging, toggles, fullscreen toggle and pause/resume were not exercised interactively in this automated environment. The bot injects `PlayerInput` directly and the tour switches screens through the same internal functions the UI actions call, so the UI action plumbing is only covered by code review and the tour's use of the rendering/state paths.
- **Audio by ear** (see §6).
- **Fullscreen mode** visuals at other resolutions/monitors; the mouse→canvas mapping exists in code but was not exercised across displays.
- **Uncapped performance** (`--uncapped`): the flag exists and disables the cap, but no benchmark numbers were collected; observed capped performance is ~60 FPS.
- **Long-duration soak** beyond 90 s; the 90 s soak covered two complete runs and restarts. Mission claiming, runner unlocking and settings changes are covered by the headless self-test rather than by clicking the UI.

## 9. Reproduce

```powershell
# Build (clean)
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" `
    RiftRush.sln /t:Rebuild /p:Configuration=Release /p:Platform=x64 /m /v:minimal /nologo

# Headless suite (exit code 0 = pass)
.\bin\Release\RiftRush.exe --self-test --verbose

# Unattended soak (uses a throw-away profile)
.\bin\Release\RiftRush.exe --autoplay --run-seconds 90 --save-dir "$env:TEMP\rr_soak"

# Regenerate screenshots
.\bin\Release\RiftRush.exe --tour --save-dir "$env:TEMP\rr_tour" --shot-dir docs\screenshots
```

The tour and soak open a real window and play audio; run them on an interactive desktop session.
