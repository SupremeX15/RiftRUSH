# RIFT RUSH — Implemented Features

This is the itemised list of what is actually implemented in the shipped build. Numbers are the real values from the source (`src/Constants.h`, `src/Types.h`, `src/GameRun.cpp`, etc.).

## 1. Gameplay

| Feature | Implementation |
|---|---|
| Three-lane endless runner | Runways 0 (near), 1 (middle), 2 (far) at ground lines y = 614 / 528 / 452 px; runner x = 238 / 274 / 308 px; draw scale 1.00 / 0.88 / 0.78; hitboxes scale with depth. |
| Lane switching | 0.115 s easing between lanes, mid-switch re-steer, clamped at both ends. |
| Jump | Variable height: hold → apex ≈ 129 px, airtime ≈ 0.53 s; tap → apex ≈ 43 px. Gravity 3600 px/s², release-cut velocity 520 px/s. |
| Jump assists | Coyote time (0.09 s after leaving the ground) and jump buffering (a jump pressed up to 0.12 s before landing fires on touchdown). |
| Slide | 0.30 s minimum, hold up to 1.30 s; hitbox 30×34 px (standing 30×68 px). Jump cancels slide. |
| Air control | Holding slide/down in mid-air fast-falls (airtime ≈ 0.23 s) and slides on landing. |
| Phase Dash | 0.26 s, 168 px forward burst, brief invulnerability, 1.65 s cooldown, afterimage trail, damped return to the runway. |
| Collision | Per-runway AABB collisions using lane-anchored hitboxes and the live dimension; a hazard on a runway you have left cannot hit you. |
| Hazards | Low Barrier (jump), Laser Gate (slide only), Hover Sentry (slide only), Monolith (lane change). Dimension masks per hazard. |
| Near-miss combo | Clearing a hazard in your own lane (jump/slide/dash past it) or switching out of its lane just in time registers a near miss. 3.2 s combo window; multiplier x1 (no combo) up to x5 at 4+ chained near misses; +40 × multiplier points per near miss; HUD combo meter and timer bar. |
| Dynamic difficulty | Speed eases from 560 to 1180 px/s as distance goes 0 → 1500 m; the generator's tier rises with the same difficulty value. |
| Scoring | Distance (1 point per 20 px at x1), coins +15, energy fragments +10, Shadow Prisms +150, power-ups +50, near misses 50 × multiplier; Score X2 doubles all points gained while active. |
| Health / death | One hit ends the run unless a Shield absorbs it or the runner is dashing/invulnerable. Death triggers a 1.05 s sequence (heavy shake, hit flash, "SIGNAL LOST" text, burst/ring particles, slowed world animation, game-over SFX), then Game Over. |

## 1b. Guided first-run tutorial

| Feature | Implementation |
|---|---|
| Trigger | First run on a profile with `tutorialDone=false` (fresh save or upgraded v1 save). `TAB` skips; dying before completion keeps it pending; `Settings → REPLAY TUTORIAL` clears the flag and starts a fresh tutorial run. Tour/autoplay skip it deliberately. |
| Lesson staging | `WorldGenerator::beginTutorial()` clears the track and pauses procedural spawning; five lessons are laid out as tagged objects (`tag` 1–5) at fixed distances on the live scrolling world. `endTutorial()` removes leftover tagged lessons and resumes procedural generation after a ~2.7 s breather. |
| Lessons | 1 Jump over a 3-lane `LowBarrier` + coin arc + energy fragment (`Space`); 2 Slide under a 3-lane `LaserGate` + low coins (`S`); 3 Lane-change around a `Monolith` injected on the player's current lane + coins (`A`/`D`); 4 Reality Shift past a 3-lane `Monolith` whose dimension mask is set to the dimension the player is in at the start of the lesson, plus Shadow Prisms behind it (`E`); 5 Phase Dash through a bonus coin line (`Left Shift`). |
| Completion rule | Lessons 1–4 complete when all tagged hazards in that lesson pass behind the runner (`dx <= -40`); lesson 5 completes when a dash starts during the prompt or its coin line passes. Each success triggers a 0.85 s green sweep and combo-up SFX. |
| Presentation | Top prompt panel (lesson counter `n / 5`, step dots, `TAB SKIP`, keycap-token prompt, hazard title `OBSTACLE AHEAD` / `LOW BEAM AHEAD` / `WALL AHEAD` / `RIFT WALL AHEAD` / `FINAL TEST`, explanation line), world-space beacon (glow, ring, chevrons, marker pill `JUMP!` / `SLIDE!` / `DODGE!` / `SHIFT!` / `DASH!`) over the nearest current hazard, colour-coded per lesson (cyan / gold / violet / magenta / green), quiet `TUTORIAL n/5  TAB SKIP` chip between prompts, 3.4 s `TUTORIAL COMPLETE` banner; normal early-run hint strip is suppressed during the tutorial. |
| Persistence | Completing (or skipping) sets `SaveData::tutorialDone = true`, saved (`version=2`, `tutorialDone=1`). Legacy `version=1` saves without the key load with the tutorial pending and are rewritten as v2 on the next save. |

## 2. Reality Shift

- Two dimensions: **Normal** (`DIM_NORMAL`) and **Shadow** (`DIM_SHADOW`); some objects exist in both (`DIM_BOTH`).
- **Energy**: max 100, cost 20 per shift, cooldown 0.30 s, regeneration 6/s after a 0.35 s delay. Energy fragments give +18, Shadow Prisms +10, Energy Recharge power-up refills to 100.
- **Destination is committed immediately**; a 0.33 s transition animates the visual blend (smoothstep from the current blend to the new target), a full-screen kick (bell curve), particle bursts/rings, screen shake, a "ENTERING SHADOW/NORMAL REALM" banner, floating text, and a layered audio sting.
- **Gameplay consequences**: obstacles and Shadow Prisms from the other dimension are neither drawn nor collidable; hazards unique to the destination dimension are harmless for a short grace period after the shift; the music crossfades between the Normal and Shadow run tracks.
- **Feedback for failure**: denied shift triggers a red energy-bar flash, "NOT ENOUGH ENERGY" text and a dedicated SFX; HUD pill, accent colours, energy bar and "SHADOW ACTIVE" label all reflect the committed dimension immediately.
- **World reaction**: sky gradients, two parallax skyline layers, celestial bodies, fog, runway colours, lane markings, props, the runner's palette/trail and ambient effects all cross-fade continuously with the blend.

## 3. Collectibles & power-ups

| Object | Effect |
|---|---|
| Coin | +1 coin, +15 points, pitch-rising pickup SFX; grouped in authored arcs/rows. |
| Energy Fragment | +18 Shift energy, +10 points. |
| Shadow Prism | Shadow-only; +150 points, +10 energy, particle burst, heavy pickup SFX, tracked as a run stat and for achievements/missions. |
| Power-up orb | One of five power-ups, injected by the generator at a regular cadence (≈ 12 per 60 s at 700 px/s). |

**Five power-ups** (all implemented, with HUD badge + countdown ring):

1. **Magnet** — 8.0 s; accelerates nearby coins, energy fragments and prisms toward the runner.
2. **Shield** — lasts until it absorbs exactly one collision; shield ring around the runner, pulse on absorb, shield-break SFX, then gone.
3. **Speed Boost** — 5.5 s; ×1.30 scroll speed and scoring/distance rate, with streak particles.
4. **Energy Recharge** — instant full Shift energy, no timer.
5. **Score X2** — 10.0 s; doubles points from all sources.

Re-collecting a timed power-up refreshes it without exceeding its normal duration.

## 4. Procedural generation

- **22 hand-authored patterns** in the library, tagged by tier:

  | Tier | Patterns |
  |---|---|
  | 0 — Warm-up | First Steps, High/Low Intro, Sidewinder, Clear Skies |
  | 1 — Building | Low Ropes, Crossroads, Gatekeeper, Jump School (challenge), Slide Tunnel (challenge), Twin Sidestep |
  | 2 — Pressure | Pulse Alley, Mirror Lane, Rift Relay, Grid Lock, Fork in the Road, Rift Gauntlet (challenge), Shadow Circuit |
  | 3 — Mastery | Event Horizon, Spire Alley, Rift Weave, Triple Threat, Null Lattice |

- Patterns contain hazards with dimension masks, coins, energy fragments, Shadow Prisms, power-up slots and pacing hints (breather vs challenge). "Clear Skies" is a breather; challenge patterns force a specific action in every dimension.
- **Generator**: difficulty → tier weights; picks a pattern, applies a short gap (≥ 140 px authored; wave spacing ≥ 440 px; tail ≥ 200 px), spawns the pattern ahead of the camera when the spawn cursor crosses x = 1380 px, grants an opening lead-in before the first hazard, and injects power-up orbs at a steady cadence on a free runway.
- **Despawns** everything behind x = −220 px; fixed-size pools stay small (self-test peak: 28 obstacles, 61 pickups on screen).
- **Pattern validator** runs at load and rejects: overlapping waves, spacing under 440 px, a non-challenge wave leaving no clean lane in either dimension, short tails, illegal forced waves, misplaced Shadow Prisms, and power-up slots that collide with hazards.
- **Fairness solver** (self-test): clusters generated obstacles by absolute world position (so the test is independent of frame timing), then searches the reachable (lane, jump-ready, grounded, slide-ready) state space assuming only legal jump/slide/lane-change timings at maximum boost speed in each dimension separately. 96 generated runs (4 seeds × 4 difficulties × 6 s) are proven passable in both Normal and Shadow.
- Deterministic for a fixed seed (`--seed`), different across seeds.

## 5. Content & progression

- **4 runners**: NOVA (Rift Cadet, free), VOLT (Static Runner, 150), WRAITH (Void Stalker, 350), EMBER (Plasma Bruiser, 600) — distinct procedural models/palettes/trails, identical gameplay stats. Unlock with coins, unlock auto-selects, owned runners can be re-selected freely.
- **4 environments × 2 realms** (names shown in the HUD and Records):
  - Neon Harbor / Crimson Harbor (from 0 m, ringed planet)
  - Ion Gardens / Ash Wilds (350 m best distance, binary moons)
  - Solar Foundry / Azure Foundry (1100 m, eclipse sun)
  - Zenith Core / Null Heart (2200 m, halo gate)
  - In a run, the unlocked environment set rotates every 450 m with a 2.2 s fade between skylines.
- **Daily missions**: 3 per local day drawn deterministically from 8 templates (Coin Rush 30 coins / 60, Close Calls 6 near misses / 80, Phase Walker 8 shifts / 70, Prism Hunter 5 prisms / 100, Long Haul 500 m single run / 90, Power Surge 3 power-ups / 75, High Roller 4000 points single run / 100, Chain Reaction x5 combo / 90). Progress accumulates across runs; single-run goals keep the best value; refresh happens at date change (also before a run is applied if the date rolled over); rewards are claimed manually on the Missions screen and cannot be claimed twice or without completion.
- **10 achievements** with live progress and unlock toasts: First Rift (shift once), Shadow Runner (10 prisms), Close Calls (25 near misses), Combo Architect (x5 combo), Mile Marker (1000 m run), Void Marathon (3000 m run), Score Hunter (10,000 score), Coin Hoarder (250 lifetime coins), Full Roster (all 4 runners), Overcharged (20 power-ups).
- **Persistence** (`%APPDATA%\RiftRush\save.dat`):
  - plain-text `key=value` format, versioned,
  - atomic writes (temp file + replace) with a `.bak` copy kept,
  - if the primary file is corrupt/unreadable, the `.bak` backup is loaded and a warning is logged,
  - missing file → clean default profile; missing directories are created on save,
  - debounced saves (0.05–0.4 s after a change) plus an immediate flush when a run ends and on exit,
  - stores coins (wallet + lifetime), selected/unlocked runners, best score/distance, top-5 high scores, career totals, settings, missions, achievements and `tutorialDone` (format v2; v1 files load cleanly with the tutorial pending and are upgraded on the next save).
- **Records screen** shows the top-5 table (rank, score, distance, runner, date), all achievements with progress bars, and lifetime totals (runs, distance, coins, near misses, shifts, power-ups).

## 6. UI / screens

- **Home** (first screen at launch): animated RIFT RUSH emblem and title, tagline, three feature pills, **ENTER THE RIFT** button, pulsing `CLICK OR PRESS ANY KEY` hint, footer chip (new-runner tutorial note or returning-player stats: best score, coins, runs). Click or any key (after a 0.45 s guard) enters the Main Menu; menu music plays. All returns from Pause, Game Over and sub-screens land on the Main Menu, not Home.
- **Main Menu**: animated emblem + "RIFT RUSH" wordmark, tagline, profile strip (best score, coins, runners unlocked), 7 menu entries (PLAY, RUNNERS, MISSIONS, RECORDS, SETTINGS, HOW TO PLAY, QUIT), live animated runner on the preview runway, keyboard + mouse navigation, mission-ready indicator.
- **Runners**: four preview cards with live runner animation, lock icon and "NEED n MORE COINS" for unaffordable locked runners, UNLOCK / SELECT buttons, coin wallet panel.
- **Missions**: three mission cards with index medallions, description, progress bar and values, reward chip, CLAIM / IN PROGRESS state, explanatory footer.
- **Records**: high-score table with empty state, achievements list with unlock ticks and progress, lifetime totals strip.
- **Settings**: functional Master/Music/SFX volume sliders with percentage readouts, Screen Shake, Show FPS, Fullscreen toggles (all wired to live systems and saved), and a **REPLAY TUTORIAL** button that resets `tutorialDone` and starts a tutorial run.
- **How to Play**: controls keycap list + field guide covering Reality Shift, hazards & scoring, and the five power-ups, with a footer note about the first-run tutorial, `TAB` skip and Settings replay.
- **HUD** (in-run): score, best/NEW BEST, distance chip, dimension pill (dimension + environment name) with environment progress bar, coin counter, pause button, active power-up badges with countdown rings, combo meter, Reality Shift energy bar with cost marker/status/HINTS, Phase Dash cooldown bar, key reminder pill for the first seconds, transition banner, and the guided-tutorial prompt panel / beacon / completion banner when a tutorial is active.
- **Pause overlay**: Resume / Restart / Main Menu, quick stats, keyboard hints.
- **Game Over**: score, NEW BEST badge, six stat tiles (distance, coins, prisms, near misses, best combo, shifts), highlighted new achievements and completed missions, Restart / Main Menu, run time.
- **Toast notifications** for achievements and mission completion, drawn above panels.
- **Screen fades** (0.28 s) between menus and runs, UI hover/click/back sounds, fullscreen toggle (F11 / Alt+Enter / Settings).
- **Show FPS** overlay (Settings toggle).

## 7. Presentation & polish

- Procedural **runner animation**: multi-segment limbs with run cycle, jump/fall/slide poses, landing squash, idle/menu preview, dash afterimages, scarf/accessory secondary motion, character-specific silhouettes (spiked crown, hooded cloak, heavy armor), shield/magnet/trail effects.
- **Parallax background**: per-environment sky gradient, 3-layer parallax (stars/celestial motif, far skyline, near skyline with lit windows), fog, runway planes with scrolling markings, lane separators, chevrons, foreground props, floating motes, all blended between Normal and Shadow and between environments.
- **Particles**: spark/glow/ring/streak/mote textures with additive blending, gravity/drag/turbulence options, coin bursts, pickup rings, dash trails, speed streaks, landing dust, slide sparks, hit bursts, shift shockwaves, ambient motes; floating combo/score texts with tweened scale/fade.
- **Post FX**: trauma-based screen shake (Settings toggle), hit flash / damage vignette, shift flash, vignette, scanlines, film grain, subtle chromatic glow via additive sprites.
- **Audio**: 21 SFX WAVs (44.1 kHz, 16-bit stereo) and 3 looping music tracks (OGG Vorbis, 42.7 s / 65.1 s / 58.2 s) — menu theme, Normal run track, Shadow run track. Master/Music/SFX volumes from settings (applied live), dimension-based music switching/cross-fade, pitch-shifted SFX playback (coin pitch climbs with a streak, near-miss/combo-up pitch rises with combo), and graceful fallback if an asset is missing.
- **Assets**: 25 PNG textures (generic FX + 8 per-environment skyline layers), 2 OFL font families (Orbitron for display, Rajdhani for body), all original/generated or openly licensed.

## 8. Quality / tooling

- **163-check headless self-test** (`--self-test [--verbose]`) covering patterns, generation fairness, generator determinism, tutorial generator hooks, saves (including `tutorialDone`, v1 → v2 upgrade and legacy loading), missions, achievements, unlocks, power-ups, Reality Shift, collisions, player feel, content consistency and utilities.
- **Guided-tutorial end-to-end test** (`--tutorial-test`): the ordinary bot (no god mode, no UI input) clears all five lessons on the real track, and the mode asserts no death, completion within 40 s, `tutorialDone` set and `tutorialDone=1` written to `save.dat`.
- **Unattended autoplay soak** (`--autoplay`): a heuristic bot navigates lanes, jumps, slides, dashes, shifts dimensions safely and restarts after death, while reporting per-run and cumulative statistics and FPS. Runs in a hidden window with a 60 FPS frame timer.
- **Scripted screenshot tour** (`--tour`): 17 captures — Home, Main Menu, Runners, Missions, Records, Settings, How to Play, tutorial prompt, tutorial completion banner, normal run, shift transition, shadow run, jump, slide, near-miss combo, pause and game over; reads back the 1280×720 render target for pixel-exact PNGs. Hidden window + 60 FPS frame timer pacing.
- **Reproducible content pipeline**: `scripts/generate_textures.py` and `scripts/generate_audio.py` regenerate every texture and sound.
- **Visual Studio 2022 solution** with Debug/Release x64 configurations and filters, plus a documented one-line MSBuild command.
- **Documentation**: README, CONTROLS, FEATURES, TESTING, EXTENDING, third-party notices.
