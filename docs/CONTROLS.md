# RIFT RUSH — Controls

All controls work with a keyboard, and every menu is also fully usable with the mouse. The game runs in a fixed 1280×720 canvas; the mouse is mapped into that canvas automatically if the window is resized or fullscreen.

## In a run

| Action | Keys | Notes |
|---|---|---|
| Jump | `W`, `↑`, `Space` | Hold for a full jump (apex ≈ 129 px, ≈ 0.53 s of airtime). Release early for a short hop (≈ 43 px). |
| Slide | `S`, `↓` | Slides under Laser Gates and Hover Sentries. Release to stand after the 0.30 s minimum; hold to keep sliding up to 1.30 s. |
| Air fast-fall / slide-on-landing | `S`, `↓` while airborne | Holding slide in mid-air pulls you down faster; keep holding when you land to slide straight away. |
| Move between runways | `A` / `D` or `←` / `→` | `A` / `←` moves toward the near runway (lane 0), `D` / `→` toward the far runway (lane 2). A lane change takes ≈ 0.115 s; pressing again mid-move re-steers. |
| Reality Shift | `E` or `Q` | Swaps Normal ↔ Shadow. Costs 20 energy, has a 0.30 s cooldown and a 0.33 s visual/audio transition. Energy regenerates at 6/s after a 0.35 s delay. |
| Phase Dash | `Left Shift` or `Right Shift` | 0.26 s forward burst (168 px) with brief invulnerability; 1.65 s cooldown. The runner slides back to their runway after the burst. |
| Pause | `Esc` or `P` | Opens the pause overlay. |
| Instant restart | `R` | Restarts the run immediately, also while paused. |
| Skip the guided tutorial | `TAB` | Only while a first-run (or replayed) tutorial lesson is active; marks the tutorial done and resumes normal play. |

**Useful interactions**

- A jump pressed just before landing is buffered and fires on touchdown; a jump pressed just after running off a height still works (coyote time).
- Jumping cancels a slide.
- Reality Shift is refused (with a red flash and "NOT ENOUGH ENERGY" feedback) when energy is below 20 or during the 0.30 s cooldown.
- Hazards from the other dimension cannot touch you, and **are not drawn** while you are in a different dimension. If a hazard exists only in the dimension you are about to enter, a short grace period protects you during the transition.
- Near misses only count while you are not dashing/invulnerable. Clearing a hazard in your own runway or leaving its runway just in time extends the combo window (3.2 s); the combo raises the score multiplier up to x5.

## Pause overlay

| Action | Mouse | Keyboard |
|---|---|---|
| Resume | **RESUME** button | `Esc` or `P` |
| Restart run | **RESTART** button | `R` |
| Main Menu | **MAIN MENU** button | `M` |

## Game Over

| Action | Mouse | Keyboard |
|---|---|---|
| Restart immediately | **RESTART** button | `Enter`, `Space`, or `R` |
| Return to Main Menu | **MAIN MENU** button | `Esc` |

## Guided tutorial (first play)

The first time you play on a profile (or after **Settings → REPLAY TUTORIAL**), the run starts with a short guided sequence instead of procedural patterns. A prompt panel at the top of the HUD names the upcoming hazard (`OBSTACLE AHEAD`, `LOW BEAM AHEAD`, `WALL AHEAD`, `RIFT WALL AHEAD`, `FINAL TEST`) and shows the key to press, and a glowing beacon marks the hazard in the world:

| Lesson | Prompt | What to do |
|---|---|---|
| 1 / 5 | `PRESS SPACE TO JUMP` | Hold or tap jump to clear the low barrier spanning the track. `W`, `↑` and `Space` all work. |
| 2 / 5 | `PRESS S TO SLIDE` | Slide under the laser gate; coins are placed low behind it. |
| 3 / 5 | `PRESS A OR D TO CHANGE RUNWAY` | Move off the runway with the monolith (it is injected on your current runway). |
| 4 / 5 | `PRESS E TO SHIFT REALITY` | The monolith spans all runways and exists in the realm you are currently in; shift to the other realm to leave it behind. |
| 5 / 5 | `PRESS LEFT SHIFT TO PHASE DASH` | Dash through the bonus coin line to finish. |

Clearing each hazard (or starting the dash) fills the green success sweep and advances; after lesson 5 the **TUTORIAL COMPLETE** banner appears and the flag is saved. `TAB` skips at any point. Procedural spawning resumes a few seconds after the tutorial ends. Dying before finishing leaves the tutorial pending for the next run.

## Home screen

The Home screen is shown once at launch, before the Main Menu:

| Action | Mouse | Keyboard |
|---|---|---|
| Continue to Main Menu | Left click anywhere (after the 0.45 s guard) or **ENTER THE RIFT** | Any key (after the 0.45 s guard) |

The Main Menu, Pause, Game Over and all sub-screens return to the **Main Menu**, never back to Home.

## Menus

### Main Menu

| Action | Mouse | Keyboard |
|---|---|---|
| Move selection | Hover over a button | `W` / `↑` (up), `S` / `↓` (down) |
| Activate | Left click | `Enter`, keypad `Enter`, or `Space` |
| Quit the game | **QUIT** button | Select QUIT and press Enter |

Menu entries: **PLAY**, **RUNNERS**, **MISSIONS**, **RECORDS**, **SETTINGS**, **HOW TO PLAY**, **QUIT**.

### Sub-screens (Runners, Missions, Records, Settings, How to Play)

- **Mouse:** click buttons, sliders and toggles.
- **Back:** click **< BACK** or press `Esc` to return to the Main Menu.
- **Runners:** click **UNLOCK nnn** on a locked runner to buy it (the button is enabled when your coin wallet is large enough); click **SELECT** on an owned runner to make it active. The selected runner is highlighted with a bright border.
- **Missions:** click **CLAIM +nn** when a mission's progress bar is full; completed missions that have not been claimed show a claimable state.
- **Records:** informational only (top-5 scores, achievements, lifetime totals); **< BACK** or `Esc` returns.
- **Settings:**
  - Drag or click on the **MASTER VOLUME**, **MUSIC VOLUME** and **SFX VOLUME** sliders (0–100%).
  - Click **SCREEN SHAKE**, **SHOW FPS** and **FULLSCREEN** to toggle them.
  - Click **REPLAY TUTORIAL** to reset the tutorial flag and start a guided tutorial run immediately.
  - Changes apply immediately and are saved to your profile.
- **How to Play:** informational reference; **< BACK** or `Esc` returns.

## Global

| Action | Keys |
|---|---|
| Toggle fullscreen | `F11`, or `Alt+Enter` |
| Quit | Close the window, or use **QUIT** on the Main Menu |

The fullscreen toggle is also mirrored by the **FULLSCREEN** switch in Settings; both update the same saved setting.

## Command-line (QA / automation)

These flags are optional and intended for testing; normal play needs none of them.

| Flag | Effect |
|---|---|
| `--self-test [--verbose]` | Runs the headless test suite and exits (exit code 0 = all passed). |
| `--autoplay [--run-seconds N] [--seed N]` | A bot plays the game unattended for the given wall-clock duration, logs statistics, and exits. |
| `--god` | Invulnerable runner (works with `--autoplay`/`--tour` or manual play). |
| `--tour [--shot-dir PATH]` | Scripted tour of Home, menus, tutorial, gameplay, pause and game over; writes 17 PNGs (default `docs\screenshots`) and exits. |
| `--tutorial-test` | Bot plays the guided tutorial without invulnerability; exits 0 only if every lesson is cleared without dying and `tutorialDone` is persisted. |
| `--save-dir PATH` | Uses `PATH\save.dat` instead of `%APPDATA%\RiftRush\save.dat`. |
| `--uncapped` | Disables VSync / the 60 FPS cap for performance measurement. |
| `--help` | Prints the flag list. |

In `--autoplay` and `--tour`, the bot also uses `R`/`Enter`-equivalent restarts automatically; see [TESTING.md](TESTING.md). `--autoplay`, `--tour` and `--tutorial-test` run in a hidden window and pace themselves with a 60 FPS frame timer instead of VSync, so they complete reliably even when another window covers the game; normal play keeps VSync enabled and shows the window.
