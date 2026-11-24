# Hand-off — RANK8 (`/home/kill/RANK8`)

## Resume here
**Newest close:** 24 November 2026, 14:50 PST · Claude Code (Opus 5.5) · session `b49eeaa3`
**Where things stand:** RANK8 is a playable F0 Ride Lab. Keyboard and gamepad drive the rider; a placeholder bull, dirt pen and chase camera render the ride; the HUD shows the clock, outcome and telemetry. The simulation step now lives in the engine-independent `R8::Sim::R8RideSimulation`, which both the game and the headless tests run. Rider balance has two axes (sideways and fore-aft), tuned with a 200-seed balance sweep, and the bull has a nose-dive action. Buck-off diagnoses name the fall direction ("Thrown forward over the bull's head at 5.975 s"), and `R8Replay` plays the last ride back, including fore-aft pitch. Six golden runs and a balance-target check pass under clang and g++. Correction to the 2026-11-23 hand-off: Antigravity's UE/F0 files were committed as `6fa6678` right after it was written; they were not left untracked.
**Decision needed:** none. All work is merged into `main` on private GitHub `9x25dillon/RANK8` (PR #1, PR #2).
**Start with:**
1. `cmake -S Tests/Unit -B build/tests -G Ninja && cmake --build build/tests && ctest --test-dir build/tests`: expect 3/3 (core contracts, golden runs, balance targets).
2. `build/tests/rank8_balance_sweep 200`: current qualify rates and fall directions per rider archetype.
3. Read `Docs/physics/balance.md` (targets, tuning log, findings), then pick a next step below.

## Progress track (newest first)
| Date | Session | Shipped (hash / PR) | State after |
|---|---|---|---|
| 2026-11-24 | Opus 5.5 `b49eeaa3` | PR #2 (`af9571c`, merge `0e22e35`): fall direction in diagnosis, pitch in replays, `R8Replay` playback | Failures say which way the rider fell; replays show fore-aft motion |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | private repo `9x25dillon/RANK8`; PR #1 merged | `main` = bootstrap + today's work on GitHub |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | nose-dive bull action, `R8Seed` console command, `nose_dive_over_front` golden, this hand-off (commit after `db4a0ed`) | Lunge throws late riders back, plant throws forward-campers over the front; good riders untouched |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | `db4a0ed` fore-aft rider balance | Passive and squeeze-only riders qualify 0/200 seeds; HUD fore/aft bar |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | `49abb01` balance pass + `rank8_balance_sweep` | Holding Space no longer wins; skill gradient ace > expert > human > slow |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | `0101c24` `R8RideSimulation` + golden runs (R8-014) | Game and tests run the same step code; same-seed replay is bit-exact |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | `adb6386` placeholder bull, dirt pen, chase camera | Ride is visible; rider mounts the saddle |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | `af9fc61` player controller + HUD (R8-011) | Keyboard/gamepad input; clock, outcome slate, telemetry |
| 2026-11-24 | Opus 5.5 `b49eeaa3` | `055d62f` scaffold docs | Repo fully tracked |
| 2026-11-23 | Antigravity `26b9` | `6fa6678` UE 5.8.4 project + F0 pipeline | Builds; no input, no visuals |
| 2026-11-23 | Codex `e51e`/`ffc4` | `02a67c3` Core contracts + clock | `git init`; Core tests pass |

## Decisions (why things are the way they are)
- 2026-11-24 **Input built in C++ at runtime** (`R8PlayerController.cpp`): no editor-authored input assets needed. Rejected: `.uasset` actions, which need the editor.
- 2026-11-24 **Riding hand closed by default; trigger/F opens it**: the sim treats grip <= 0.05 as a release, so the design doc's "hold trigger to grip" would drop the rope at rest. Not yet confirmed by the user.
- 2026-11-24 **SI sign conventions in presentation**: +lean = right (UE +Roll), +twist = left/CCW (UE -Yaw), +pitch = toward the bull's head (UE -Pitch). Right arrow / stick-right sends negative SI twist so it turns right.
- 2026-11-24 **One simulation class for game and tests** (`Source/RANK8/Sim`): goldens test the code that ships, not a copy.
- 2026-11-24 **Posture stiffness below gravity** (lean and pitch kp 210 < m·g·h ≈ 281 N·m/rad): neutral input used to self-balance, which the design forbids as hidden recovery.
- 2026-11-24 **Squeeze damping 35 → 15**: squeeze alone used to qualify about half of all seeds.
- 2026-11-24 **Nose-dive = 0.9 s lunge, then a plant** capped by friction, 6 m/s² and the bull's own speed; lunge share 0.4 (0.5 beats the expert). Separate seeded draw, so other phases on every seed are unchanged.
- 2026-11-24 **Fall direction lives on the event** (`RideEvent.fall_direction`, set by the dynamics; the limit furthest exceeded wins), so rules, HUD, goldens and the sweep all read one source. Rejected: inferring it from final angles in each consumer.
- 2026-11-24 **Replay playback is read-only and minimal**: the session poses actors from recorded frames at 120 Hz; it never steps the simulation or touches events (R8-T010).
- 2026-11-24 **HUD clock truncates** to 0.01 s: rounding showed a 7.995 s buck-off as "8.00".
- 2026-11-24 **Private GitHub repo `9x25dillon/RANK8`, work lands by PR**: user chose private; `origin/main` started at the bootstrap `6fa6678` so today's work could be reviewed as PR #1. Rejected: public (hand-offs contain local paths).
- 2026-11-23 **UE 5.8.4 pinned; XDG redirect for sandboxed builds** (see build command under One-shot check).

## Dead ends (don't retry without new information)
- **Tinting engine BasicShapes via their default material**: Cube's slot 0 is `WorldGridMaterial` with no `Color` parameter; set `BasicShapeMaterial` first (`R8ProxyShapes.h`).
- **Oscillating surge/brake nose-dive**: the bull barely moved (≤ 0.45 m/s), so its brake was ~1 m/s²; the forward falls it caused came from the next 1.5 s phase cutting it off mid-lunge.
- **Raising `max_buck_force_n` for difficulty**: makes rides easier (bull airborne longer, no torque in the air).
- **Passing several sweep overrides in one zsh variable**: zsh doesn't split `$cfg`; use `${=cfg}`. The tool now rejects such arguments.
- **`UnrealEditor-Cmd -run=pythonscript`**: wrote an AndroidFileServer section with a `SecurityToken` into `Config/DefaultEngine.ini`; removed. Check `git diff Config` after any editor run.

## Open questions (settle these first)
- **Grip control**: keep "closed by default, trigger opens" or follow the design doc's hold-to-grip? Ask the user.
- **How hard should fore-aft be?** Steering riders never fall fore-aft except the forward-camper; scripted riders steer both axes perfectly in parallel, humans won't. Settle by playing.
- **Can a human actually qualify?** All tuning used scripted riders. Play seeds 1 and 6 in the Ride Lab.

## State (verified 14:30 PST)
- **RANK8** `main` = `origin/main` at `0e22e35` (PR #2 merged) on private `9x25dillon/RANK8`; feature branches `feat/ride-lab-f0` and `feat/fall-direction-replay-pitch` remain on GitHub (merged, deletable). No CI workflows, so GitHub runs nothing; test locally.

## Project health
- Checks: `checks.sh --run` finds nothing (the CMake project is in `Tests/Unit/`). By hand at 14:45: CTest 3/3 under clang and g++; RANK8Editor build Succeeded; `validate_profiles.py` 5/5.
- Fragile spots:
  - During `R8Replay` the telemetry panel shows the final live state, not the replayed values; the telemetry CSV has no pitch column.
  - Dirt drag clamps to μ·(N + m·g), not μ·N, so stops can beat friction (`R8Dynamics.cpp`, step 1).
  - Bull actions switch every 1.5 s regardless of state (no dwell or exit conditions).
  - Horn `event_id` is `events.size()+1` and could collide with dynamics ids (`R8RideSimulation.cpp`).
  - `Data/*.json` profiles are still not loaded at runtime; `L_RideLab.umap` not saved (needs the editor).

## Next steps, in order
1. Play it: run the game command below, try `R8Seed 6` in the console, and settle the grip and fore-aft questions.
2. Replay polish: bind replay to a key / right bumper (design §5.1), show replayed values in the telemetry panel, add pitch to the telemetry CSV.
3. Fix the drag clamp to μ·N, then rerun `rank8_balance_sweep --check` and `rank8_golden_tests --update` (review the diff).
4. Bull state machine with dwell/exit conditions (design §6.2), replacing the fixed 1.5 s phases.
5. Save `Content/Maps/L_RideLab.umap` in the editor (R8-002) and point `GameDefaultMap` at it.

## One-shot check
    bash ~/.claude/skills/hanoffed/scripts/scan.sh --root /home/kill/RANK8
    cmake -S Tests/Unit -B build/tests -G Ninja && cmake --build build/tests && ctest --test-dir build/tests
    XDG_CONFIG_HOME=/tmp/ue-config XDG_CACHE_HOME=/tmp/ue-cache XDG_DATA_HOME=/tmp/ue-data ~/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Build/BatchFiles/Linux/Build.sh RANK8Editor Linux Development -Project=$HOME/RANK8/RANK8.uproject -WaitMutex -FromMsBuild
    # play: ~/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Binaries/Linux/UnrealEditor $HOME/RANK8/RANK8.uproject -game -windowed -ResX=1600 -ResY=900
    # console commands in game: R8Ready, R8Reset, R8Seed <n>, R8Replay

## Rules that still apply
- Coordinate via Porter (`porter_checkin` with `cwd: "/home/kill/RANK8"`, `porter_claim` before editing, `porter_checkout` at end).
- Work lands by branch → PR → merge. Never commit, push, or merge without the user's explicit word in the active conversation; commits use `196308352+9x25dillon@users.noreply.github.com`.
- Keep `Core/`, `Rules/`, `Dynamics/`, `BullAI/`, `Rider/`, `Sim/` free of Unreal headers.
- After a tuning change: `rank8_balance_sweep --check`, then `rank8_golden_tests --update` and review the golden diff before committing. Goldens also check each scenario's intent, so a regenerated golden must still tell the same story.
- Never claim a build or test passed unless verified.

## Vocabulary so far
debounce (Antigravity, 2026-11-23) · fixed timestep (Antigravity, 2026-11-23) · mutation test (Claude Opus 5.5, 2026-11-24) · word splitting (Claude Opus 5.5, 2026-11-24)

## Opening prompt for next session (edit the brackets)
> Read `/home/kill/RANK8/Hand_off.md` and run its one-shot check. Check into Porter (`cwd: "/home/kill/RANK8"`). Then [replay polish | fix the drag clamp and re-tune | build the bull state machine]. Stipulate: live work; commit only on my word. When we wrap up: /hanoffed RANK8.

Older hand-off: `Docs/handoff-archive/Hand_off-2026-11-23-antigravity.md`.
