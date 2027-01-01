# RIFT RUSH

**Outrun the collapse. Shift reality.**

RIFT RUSH is a complete 2D endless runner built in **C++17** with **raylib 5.5** for Windows (1280×720, 60 FPS). You are a runner on three pseudo-perspective runways at the edge of a collapsing city. Hazards, collectibles and the skyline itself exist in two overlapping realities — **Normal** and **Shadow**. Press one key to *Reality Shift* between them, and watch the same stretch of track rearrange around you.

The project ships as a ready-to-build Visual Studio 2022 solution with a compiled Release executable, original procedural art/audio, automated tests, a scripted screenshot tour, and documentation.

| Home screen | Guided first run | Normal realm |
|---|---|---|
| ![Home screen](docs/screenshots/00_home.png) | ![Guided tutorial](docs/screenshots/07_tutorial.png) | ![Normal run](docs/screenshots/09_run_normal.png) |

| Reality Shift in progress | Shadow realm |
|---|---|
| ![Shift transition](docs/screenshots/10_run_shift.png) | ![Shadow run](docs/screenshots/11_run_shadow.png) |

More screenshots of every screen are in [`docs/screenshots/`](docs/screenshots) (17 captures, produced by the built-in `--tour` mode).

---

## Quick start

```powershell
# From the repository root
.\bin\Release\RiftRush.exe
```

The executable finds `assets\` automatically by walking up from `bin\Release\`. To copy the game elsewhere, keep the `assets` folder next to the executable (or within three parent levels, or in the working directory).

**First launch** opens on the **Home** screen; click or press any key to continue to the Main Menu. The first time you press **PLAY**, a short guided tutorial runs on the real track: it freezes procedural spawning, places a tagged obstacle ahead for each control, and shows a prompt such as `PRESS SPACE TO JUMP` / "OBSTACLE AHEAD" with a beacon over the hazard:

1. **Jump** over a low barrier spanning all three runways, through a coin arc.
2. **Slide** under a laser gate, with low coins behind it.
3. **Change runway** around a monolith placed on your current lane.
4. **Reality Shift** through a monolith that exists only in the other realm.
5. **Phase Dash** through a bonus coin line to finish.

Passing each hazard (or starting the dash) completes that lesson; after the fifth the "TUTORIAL COMPLETE" banner appears and `tutorialDone` is saved. Pressing **TAB** during the tutorial skips it immediately. The tutorial runs once per profile; **Settings → REPLAY TUTORIAL** clears the flag and starts a fresh tutorial run at any time. Dying before finishing leaves it pending for the next run. Returning from Pause, Game Over or any sub-screen goes back to the Main Menu (not the Home screen).

To rebuild from source:

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" `
    RiftRush.sln /p:Configuration=Release /p:Platform=x64 /m /v:minimal /nologo
```

Or open `RiftRush.sln` in Visual Studio 2022, choose **Release | x64**, and press **F5** / **Ctrl+Shift+B**.

---

## Requirements

- Windows 10/11 (x64)
- Visual Studio 2022 with the **Desktop development with C++** workload (MSVC v143 toolset + Windows 10/11 SDK)
- An OpenGL 3.3 capable GPU/driver (anything that runs raylib)
- No external packages or downloads: raylib 5.5 (static MSVC library + headers) is vendored in `third_party/raylib/`, fonts are in `assets/fonts/`, and all textures/audio are generated and committed.

---

## Controls

| Action | Keys / input |
|---|---|
| Jump (hold for height, tap for a short hop) | `W` / `↑` / `Space` |
| Slide (hold to keep sliding; hold in mid-air to fast-fall) | `S` / `↓` |
| Change runway (near ↔ far) | `A` / `D` or `←` / `→` |
| Reality Shift (costs 20 energy) | `E` or `Q` |
| Phase Dash (0.26 s burst, brief invulnerability, 1.65 s cooldown) | `Left Shift` / `Right Shift` |
| Pause / resume | `Esc` or `P` (in-run) |
| Instant restart | `R` while playing or paused |
| Restart / Main Menu on Game Over | `Enter` / `Space` / `R` restarts; `Esc` returns to the Main Menu |
| Back / return to Main Menu | `Esc` on sub-screens; `M` on the pause overlay |
| Skip the active guided tutorial | `TAB` during the tutorial run |
| Toggle fullscreen | `F11` or `Alt+Enter` |
| Home screen → Main Menu | Click anywhere or press any key |
| Menus | Mouse, or `W`/`S` + `Enter` on the Main Menu |

In-run `Esc` opens the pause overlay; `Esc` or `P` again resumes. `R` restarts the run immediately (also from the pause overlay), and `M` on the pause overlay goes to the Main Menu. On Game Over, `Esc` returns to the Main Menu. The Home screen appears only at launch; every return path goes to the Main Menu.

Full details, including mouse interactions on every screen, are in [`docs/CONTROLS.md`](docs/CONTROLS.md).

---

## What is in the game

### Core loop
- **Three runways** with pseudo-perspective depth: near (lane 0), middle (lane 1), far (lane 2). Each runway has its own ground line, scale and hitbox scale; switching runways takes ~0.115 s and can be re-steered mid-transition.
- **Four hazard types** with distinct counters:
  - **Low Barrier** — jump over it.
  - **Laser Gate** and **Hover Sentry** — slide under them (they outlast a jump).
  - **Monolith** — change runways.
  - Each hazard exists in Normal only, Shadow only, or both (`DIM_NORMAL` / `DIM_SHADOW` / `DIM_BOTH`).
- **Reality Shift** (`E`/`Q`):
  - Energy pool: max 100, costs 20 per shift, regenerates at 6/s after a 0.35 s delay; **Energy Fragments** (`+18`) and **Shadow Prisms** (`+10`) restore energy mid-run.
  - 0.30 s cooldown, 0.33 s animated transition (blend, full-screen kick, particles, screen shake, banner, audio sting).
  - The destination dimension is authoritative immediately; a short grace period prevents unfair instant hits from hazards that only exist in the destination.
  - Normal hazards are invisible and harmless in Shadow and vice versa — shifting is both a dodge tool and a route choice. Shadow-only **Shadow Prisms** (+150 points) reward risking the other side.
- **Phase Dash**: 0.26 s / 168 px forward burst with 1.65 s cooldown, brief invulnerability, motion trail, and a damped return to the runway.
- **Jump / slide feel**: variable jump height (full apex ≈ 129 px / 0.53 s airtime), coyote time, jump buffering, held slides (0.30 s minimum, up to 1.30 s), and air fast-fall / slide-on-landing.
- **Near-miss combo**: clearing a hazard in the same runway (by jumping, sliding, or dashing past it) or stepping out of its runway just in time chains a combo. Each near miss within a 3.2 s window raises the multiplier up to **x5** for the run's score; the HUD shows a combo meter and shown multiplier.
- **Dynamic difficulty**: speed ramps smoothly from 560 px/s to 1180 px/s as distance grows (max at 1500 m); the generated pattern tier follows the same difficulty curve and the pattern pacing avoids impossible layouts.
- **Score**: distance + pickups + near-miss combo bonuses + Power-up bonuses; `Score X2` doubles points gained while active.

### Power-ups (5)
| Power-up | Effect | Duration |
|---|---|---|
| **Magnet** | Pulls nearby coins, energy fragments and prisms toward the runner | 8.0 s |
| **Shield** | Absorbs exactly one collision (with shield-break feedback) | until one hit |
| **Speed Boost** | +30% scroll speed, with speed streaks | 5.5 s |
| **Energy Recharge** | Instantly restores Reality Shift energy to full | instant |
| **Score X2** | Doubles all points earned | 10.0 s |

Power-up orbs are injected at a steady cadence by the generator, are color-coded with countdown rings on the HUD, and never spawn on top of the runner.

### Procedural generation
- **22 hand-authored patterns** across four difficulty tiers (4 / 6 / 7 / 5), including forced-action challenge patterns and breathers. The generator builds runs by picking patterns appropriate to the current tier, with a guaranteed opening lead-in and minimum gaps between patterns.
- **Deterministic per seed** — `--seed N` reproduces the same run for autoplay/tour.
- **Validator + fairness solver**: every pattern is checked at load (spacing, tails, clean lanes, forced-wave rules, Shadow Prism placement, dimension masks), and the self-test additionally verifies generated runs are passable in **both dimensions** at maximum boost speed.

### Progression (saved to disk)
- **Save file**: `%APPDATA%\RiftRush\save.dat` (plain `key=value` text, written to a temp file and renamed into place with a `.bak` backup; a corrupt primary is recovered from the backup automatically). Use `--save-dir PATH` to test against an alternate profile folder.
- **Persistent**: coins wallet + lifetime coins, best score and best distance, top-5 high-score table (score, distance, coins, runner, date), career totals, all settings, missions, achievements and the guided-tutorial completion flag (save format v2; v1 saves load cleanly with the tutorial pending and are upgraded on the next save).
- **4 runners** (cosmetic silhouettes with distinct palettes/accessories; identical gameplay): **NOVA** (free), **VOLT** (150 coins), **WRAITH** (350), **EMBER** (600). Unlocking selects the runner immediately.
- **Daily missions**: three distinct missions per local calendar day, chosen deterministically from 8 templates (coins, near misses, shifts, prisms, distance, power-ups, score, combo). Progress accumulates across runs; completion pays a coin reward that must be claimed on the Missions screen; unclaimed rewards stay available all day and missions refresh when the date changes. Saving the date as `YYYYMMDD` drives the refresh.
- **10 achievements**: First Rift, Shadow Runner, Close Calls, Combo Architect, Mile Marker, Void Marathon, Score Hunter, Coin Hoarder, Full Roster, Overcharged — with progress bars and toast notifications when unlocked.
- **4 environments** with Normal + Shadow identities, unlocked by best distance: **Neon Harbor / Crimson Harbor** (0 m), **Ion Gardens / Ash Wilds** (350 m), **Solar Foundry / Azure Foundry** (1100 m), **Zenith Core / Null Heart** (2200 m). The unlocked set rotates every 450 m in a run.

### Screens / UX
- **Home** — first screen at launch: animated RIFT RUSH emblem and title, tagline, three feature pills, **ENTER THE RIFT** call-to-action, pulsing "CLICK OR PRESS ANY KEY", and either a new-runner note ("first run includes a guided tutorial") or returning-player stats. Click or press any key after 0.45 s to open the Main Menu.
- **Main Menu** — animated logo, Play, Runners, Missions, Records, Settings, How to Play, Quit; profile strip (best, coins, runners unlocked); live runner preview; ready-to-claim indicator on Missions.
- **Guided first-run tutorial** — 5 contextual lessons on the live track (jump, slide, lane change, Reality Shift, Phase Dash) with a top prompt panel (lesson counter, step dots, `TAB SKIP`, token-rendered key prompt, hazard title, explanation, green success sweep), a world-space beacon over the upcoming hazard, a quiet progress chip between prompts, and a "TUTORIAL COMPLETE" banner. Procedural spawning pauses until the lesson ends, then resumes after a short breather.
- **Runners** — four cards with live runner previews, lock states, prices, unlock/select buttons.
- **Missions** — three daily mission cards with progress bars, coin rewards and Claim buttons.
- **Records** — top-5 high-score table (empty-state message before the first run), 10 achievements with progress, lifetime totals strip.
- **Settings** — Master / Music / SFX volume sliders, Screen Shake, Show FPS, Fullscreen toggles, and **REPLAY TUTORIAL** (resets `tutorialDone` and launches the guided run); applied and saved instantly.
- **How to Play** — controls list and field guide (Reality Shift, hazards, scoring, power-ups, plus a footer note about the tutorial and `TAB` skip).
- **HUD** — score, best / NEW BEST, distance, Reality Shift pill (dimension + environment name + environment progress), coins, pause button, active power-up badges with countdown rings, near-miss combo meter, Reality Shift energy bar with cost marker and status, Phase Dash cooldown bar, early-run control hints, transition banner.
- **Pause** — blurred/dimmed world behind a panel with Resume, Restart, Main Menu and current run stats.
- **Game Over** — final score, NEW BEST / best, distance, coins, prisms, near misses, best combo, shifts, highlighted new achievements / completed missions, Restart, Main Menu.
- Fade transitions between screens, hover/press feedback, UI sounds, keyboard shortcuts.

### Presentation
- **Two visual identities** driven by a smooth shift blend: Normal is cool cyan/indigo, Shadow is crimson/magenta. Sky gradients, two parallax skyline layers (generated per environment for both dimensions), celestial motifs (ringed planet, binary moons, eclipse sun, halo gate), fog, stars, floating motes, runway markings, foreground props and the runner's palette all cross-fade with the blend.
- **Animated runner**: procedural run cycle (arms, legs, scarf, glow), jump/fall poses, slide pose, squash-and-stretch on landing, dash afterimages; four character styles.
- **Particles**: pickups bursts, rings, directional bursts, ambient motes, dash trails, speed streaks, floating score/pickup texts, ambient shift particles.
- **Screen shake** (trauma-based, toggleable), hit flash, vignette, scanlines, grain overlay.
- **Audio**: 21 original SFX (WAV, 44.1 kHz stereo) and 3 original looping music tracks (OGG: menu, Normal run, Shadow run), with master/music/SFX volume settings and separate music per dimension.

---

## Project structure

```
RiftRush.sln / RiftRush.vcxproj / .filters   Visual Studio 2022 solution (Debug/Release | x64)
src/                                         42 C++ sources (~9.2k lines)
  main.cpp                                   CLI parsing, entry point
  Game.* / GameRun.cpp / GameQa.cpp          state machine, run simulation, bot, QA tour/autoplay
  WorldGenerator.*                           pattern library, validator, spawner, checkpoints
  Player.* / CharacterArt.*                  runner controller + procedural character rendering
  Obstacle.* / Pickup.* / PowerUp.*          hazards, collectibles, power-up manager
  RealityShift.*                             shift state machine + energy
  CollisionSystem.* / ParticleSystem.*       hitboxes / particles
  Background.*                               skyline, parallax, runways, overlays
  UIManager*.cpp                             menus, panels, overlays, HUD
  SaveSystem.*                               save/load, missions, achievements, unlocks
  AssetManager.* / AudioManager.*            asset loading, fonts, sound/music
  SelfTest.*                                 built-in test suite (163 checks)
  Constants.h / Types.h / Utils.*            shared constants, data tables, helpers
assets/
  textures/  fonts/  audio/                  original generated art, OFL fonts, original audio
scripts/
  generate_textures.py  generate_audio.py    reproducible generators for all art/audio
docs/
  screenshots/                               17 captures from --tour
  CONTROLS.md  FEATURES.md  TESTING.md  EXTENDING.md
  self-test-output.txt  autoplay-soak.txt    saved test evidence
third_party/raylib/                          raylib 5.5 headers, static MSVC library, license
bin/Release/RiftRush.exe                     compiled Release build
```

---

## Built-in QA modes

All modes run from the same executable (`--help` prints the list):

| Flag | Purpose |
|---|---|
| `--self-test [--verbose]` | Headless test suite: patterns, generator fairness, tutorial generator hooks, saves (incl. v1 upgrade and `tutorialDone`), missions, achievements, unlocks, power-ups, Reality Shift, collisions, jump/slide/lane/dash feel, formatting. 163 checks; exit code 0 on pass. |
| `--autoplay [--run-seconds N] [--seed N] [--uncapped]` | A bot plays the real game loop (lanes, jump, slide, dash, Reality Shift) and logs runs, deaths, coins, near misses, shifts, power-ups, environments and FPS. Skips the tutorial. |
| `--tour [--shot-dir PATH]` | Drives Home, every menu, the guided tutorial (prompt + completion banner), the gameplay captures, pause and game over; saves 17 PNGs and exits. Reads back the internal 1280×720 render target, so captures are pixel-exact. |
| `--tutorial-test` | Runs the first-run guided tutorial under the ordinary bot with **no** god mode and no UI input; verifies every lesson is cleared without dying and that `tutorialDone` is set and saved. Exit code 0 = pass. |
| `--god` | Invulnerable runner for manual QA / exploration. |
| `--save-dir PATH` | Use an alternate profile folder (keeps tests away from the real save). |
| `--uncapped` | Disables VSync / FPS cap for performance measurement. |

Example:

```powershell
.\bin\Release\RiftRush.exe --self-test --verbose
.\bin\Release\RiftRush.exe --tutorial-test --save-dir "$env:TEMP\rr_tutorial"
.\bin\Release\RiftRush.exe --tour --save-dir "$env:TEMP\rr_tour" --shot-dir docs\screenshots
.\bin\Release\RiftRush.exe --autoplay --run-seconds 60 --save-dir "$env:TEMP\rr_auto"
```

`--tour`, `--autoplay` and `--tutorial-test` run with a hidden window and pace themselves with a 60 FPS frame timer instead of VSync, so they complete reliably even when another window covers the game.

---

## Testing

See [`docs/TESTING.md`](docs/TESTING.md) for the full report, evidence files and what was *not* verified. Summary of the shipped build:

- `--self-test`: **163 / 163 checks pass** (0 failures), including 22/22 patterns validating and 96/96 generated runs proven passable in both dimensions at maximum boost speed, plus the tutorial generator hooks, `tutorialDone` persistence and the v1 → v2 save upgrade.
- `--tutorial-test`: the ordinary bot clears all five guided lessons without invulnerability in ≈9.5 s (291 m, 10 coins), with `tutorialDone=1` and `version=2` written to `save.dat`; a second run on the same profile repeated the result.
- `--autoplay --run-seconds 90`: two complete runs and restarts, 2,452 m total, best score 15,894, 38 near misses (max combo 24), 11 shifts, 34 prisms, 15 power-ups, 3 of 4 environments, **avgFps 59.9** (hidden window, 60 FPS frame timer).
- Persistence: two consecutive `--tour` sessions against the same save folder accumulate runs (1 → 2), coins (21 → 42), distance (318.01 → 636.07 m) and statistics; corrupt-save recovery and legacy v1 loading are covered by the self-test; the default path resolves to `%APPDATA%\RiftRush\save.dat`.
- `--tour`: all 17 screenshots captured and reviewed (Home, menus, tutorial prompt, tutorial completion, gameplay states, pause, game over), exit 0; 8-seed tour check passed (seeds 1, 7, 42, 99, 2026, 5, 123, 2025 — 17 shots each, ~35 s per run).
- Launch smoke test: normal windowed launch stays alive on the Home screen and initialises assets, audio and save path.

### Known limitations / not verified

- **Audio was not auditioned by ear.** All 21 SFX and 3 music tracks are non-silent, correctly formatted files (levels and durations checked programmatically), but their subjective sound quality/musicality has not been listened to in this environment.
- **Interactive input was not exercised by a human.** Keyboard/mouse handlers, sliders and toggles compile and follow the documented logic, but the automated modes drive states directly (the bot supplies `PlayerInput`, the tour switches screens programmatically, and `--tutorial-test` lets the bot complete the tutorial through gameplay rules). In particular, the Home screen's "any key/click" handler, `TAB` skip in a live window and clicking **Settings → REPLAY TUTORIAL** are covered by code review rather than real key/mouse events. Manual play-testing is recommended before shipping.
- **Fullscreen toggle** could not be validated on a physical display in this headless QA session; the setting persists and calls raylib's fullscreen APIs.
- The autoplay bot is a QA tool, not a perfect player; it occasionally dies on late high-speed lane-change/jump combinations (recorded in `docs/autoplay-soak.txt`). Death/respawn/restart and scoring after death are part of what the soak exercises.
- Generated audio/textures are stylised and procedural; they are original and license-clean, not studio recordings.

---

## Extending

Short guides for adding patterns, characters, power-ups, environments, missions, achievements and audio/texture changes are in [`docs/EXTENDING.md`](docs/EXTENDING.md). Regenerating art/audio only requires Python 3 with Pillow and numpy (`scripts/generate_textures.py`, `scripts/generate_audio.py`); the outputs are already committed, so this is optional.

---

## Credits & licenses

- **raylib 5.5** — © Ramon Santamaria and contributors, zlib license (`third_party/raylib/LICENSE`).
- **Orbitron** (Matt McInerney) and **Rajdhani** (Indian Type Foundry) fonts — SIL Open Font License 1.1, license texts in `assets/fonts/`.
- All textures, sound effects and music in `assets/` are original and generated by the Python scripts in `scripts/`.
- Game design, code and documentation: original work for this project.

See [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) for details.
