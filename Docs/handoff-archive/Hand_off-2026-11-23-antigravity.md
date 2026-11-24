# Hand-off — RANK8 (`/home/kill/RANK8`)

## Resume here
**Newest close:** 23 November 2026, 12:48 PST · Antigravity (Gemini 4 Neon) · session `antigravity-client-26b9`
**Where things stand:** `/home/kill/RANK8` is now a real, compiling **Unreal Engine 5.8.4** C++20 project with the full **Phase 1 F0 simulation pipeline** wired end-to-end (`InputSampler -> BullPolicy -> RiderController -> DynamicsWorld -> RulesEvaluator -> Presentation/Telemetry/Replay`) and 5 validated JSON profiles under `Data/`. Codex (`codex-ffc4`) initialized Git on `main` and committed `Source/RANK8/Core` + `Tests/Unit` as `02a67c3`; Antigravity's UE project, F0 simulation, Data profiles, and validator remain untracked locally awaiting commit approval.
**Decision needed:** Reply `commit rank8` (or pick in the prompt) to commit Antigravity's untracked UE/F0/Data/Tools files on `main` (and optionally commit `Hand_off.md` + scaffold docs). No GitHub remote exists yet.
**Start with:**
1. `git -C /home/kill/RANK8 status -sb && python3 /home/kill/RANK8/Tools/profile_validation/validate_profiles.py`: confirm repo state and profile validity.
2. Open `Source/RANK8/Modes/R8RideSessionComponent.cpp:125`: inspect the fixed 120 Hz step loop and wire in `AR8PlayerController` input bindings.
3. Open `/home/kill/RANK8/RANK8.uproject` in Unreal Editor 5.8.4 and save `Content/Maps/L_RideLab.umap` (completes **R8-002**), then update `Config/DefaultEngine.ini` `GameDefaultMap` to `/Game/Maps/L_RideLab`.

## Progress track
| Date | Session | Shipped (hash / PR) | State after |
|---|---|---|---|
| 2026-11-23 | `codex-77fc` | Uncommitted 71-file scaffold | Repo skeleton and `RANK8_MASTER_DESIGN.md` in place; no `.uproject` or code. |
| 2026-11-23 | `codex-e51e` / `codex-ffc4` | `02a67c3` (`main`, local) | `git init` done; `Source/RANK8/Core/` (R8-005, R8-007) + standalone `Tests/Unit/` committed and passing strict clang++. |
| 2026-11-23 | `antigravity-client-26b9` | Uncommitted (built & verified) | UE 5.8.4 project (`RANK8.uproject`, `Target.cs`, `Build.cs`, ADR 0001), `Modes/`, `Presentation/`, `Replay/`, plus F0 `Rules/`, `BullAI/`, `Rider/`, `Dynamics/`, 5 `Data/` JSON profiles, and `validate_profiles.py`. `libUnrealEditor-RANK8.so` links cleanly (9/9 actions, 9.80 s). |

## In flight
- **UE 5.8.4 project + F0 simulation pipeline** on `main` (local only, untracked): done: full F0 compile + `validate_profiles.py` (5/5 OK). Left: local commit (after user approval), `L_RideLab.umap` creation in Unreal Editor, `AR8PlayerController` + Ride Lab HUD, and F0 unit/golden tests (`R8-014`). Verify: `python3 /home/kill/RANK8/Tools/profile_validation/validate_profiles.py` and `XDG_CONFIG_HOME=/tmp/ue-config XDG_CACHE_HOME=/tmp/ue-cache XDG_DATA_HOME=/tmp/ue-data /home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Build/BatchFiles/Linux/Build.sh RANK8Editor Linux Development -Project=/home/kill/RANK8/RANK8.uproject -WaitMutex -FromMsBuild`.

## Decisions (why things are the way they are)
- 2026-11-23 **Pinned Unreal Engine 5.8.4** (`/home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4`, CL `58902052`, `BuildSettingsVersion.V7`, `EngineIncludeOrderVersion.Unreal5_8`, `CppStandardVersion.Cpp20`): verified installed and compiling with bundled `v26_clang-20.1.8-rockylinux8`. Rejected: UE 5.2.0 (outdated) and UE 5.9.0-preview-2 (incomplete/unstable).
- 2026-11-23 **Engine-independent C++20 simulation layers** (`Core/`, `Rules/`, `BullAI/`, `Rider/`, `Dynamics/`): zero Unreal headers, explicit SI units (`_m`, `_kg`, `_s`, `_n`, `_nm`, `_rad`), deterministic `SplitMix64` PRNG. Enables fast headless testing and clean future plugin extraction.
- 2026-11-23 **Sandbox UBT config redirect**: pass `XDG_CONFIG_HOME=/tmp/ue-config XDG_CACHE_HOME=/tmp/ue-cache XDG_DATA_HOME=/tmp/ue-data` so `Build.sh` runs inside sandboxed shells without touching `~/.config/Epic`.

## Dead ends (don't retry without new information)
- Running `Build.sh` without `XDG_CONFIG_HOME` in a sandboxed shell: aborts with `Read-only file system : '/home/kill/.config/Epic'` (2026-11-23). Always redirect `XDG_*` to `/tmp` when building sandboxed.

## Open questions (settle these first)
- **Rules/Dynamics ownership with Codex:** `codex-eb4f` expected to own `Source/RANK8/Rules/` and `Dynamics/`, which Antigravity implemented while `codex-e51e` was checked out. Confirm whether Codex should now write `Tests/Unit/` + `Tests/GoldenRuns/` (`R8-014`) against the existing `Rules/` and `Dynamics/` implementations.
- **GitHub remote & visibility:** `/home/kill/RANK8` has no remote yet (`git remote -v` is empty). Decide whether to keep it local-only for now or create a private/public repo on GitHub (`9x25dillon/RANK8`).
- **F0 tuning values:** All numeric parameters in `Data/bulls/*.json`, `Data/riders/*.json`, and `Data/calibrations/*.json` are unverified placeholder assumptions (`"calibration_verified": false`) until playtested in `L_RideLab`.

## State (verified 12:48 PST)
- **RANK8** (`main`): 1 local commit (`02a67c3`, Codex's `Core/` + `Tests/Unit/`), no remote, ~30+ untracked scaffold/UE/F0/Data/Tools files.

## Project health
- Checks: `checks.sh --run` found 0 auto-discovered runners (no `CMakeLists.txt` or `pyproject.toml` at repo root yet). Verified manually: `validate_profiles.py` PASS (5/5 profiles); `RANK8Editor Linux Development` PASS (9/9 UBA actions, 9.80 s).
- Fragile spots: `R8RideSessionComponent` currently uses hardcoded default `DirtContactProfile` and `RiderBodyParams` rather than loading `Data/*.json` at runtime; `AR8RideGameMode` has no default `AR8PlayerController` or HUD class yet.

## Next steps, in order
1. Commit Antigravity's untracked UE/F0/Data/Tools files locally on `main` (with user approval + noreply email).
2. Add `Tests/Unit/` tests for `R8RulesEvaluator` (`R8-T001`–`R8-T006`) and F0 physical sanity + 5 golden runs (`R8-014`).
3. Open `RANK8.uproject` in Unreal Editor 5.8.4 and save `Content/Maps/L_RideLab.umap` (**R8-002**), then point `Config/DefaultEngine.ini` to `/Game/Maps/L_RideLab`.
4. Implement `AR8PlayerController` (keyboard/gamepad bindings -> `UR8InputSampler`) and a Ride Lab diagnostic HUD showing clock, grip load, lean angle, and post-ride diagnosis.
5. Add `Tools/telemetry_viewer/` to plot exported `Saved/Telemetry/*.csv` traces.

## One-shot check
    bash ~/.agents/skills/hanoffed/scripts/scan.sh --root /home/kill/RANK8
    python3 /home/kill/RANK8/Tools/profile_validation/validate_profiles.py

## Rules that still apply
- Coordinate via Porter (`porter_checkin` with `cwd: "/home/kill/RANK8"`, `porter_claim` before editing, `porter_checkout` at end).
- Build forward: never commit, push, or merge without explicit user approval in the active conversation; commit with `git -c user.email=196308352+9x25dillon@users.noreply.github.com`.
- Never claim a build, asset, or test exists or passed unless verified; keep `Core/` and `Rules/` free of Unreal Engine headers.

## Vocabulary so far
debounce (Antigravity Gemini 4 Neon, 2026-11-23) · fixed timestep (Antigravity Gemini 4 Neon, 2026-11-23)

## Opening prompt for next session (edit the brackets)
> Read `/home/kill/RANK8/Hand_off.md` and run its one-shot check. Check into Porter (`cwd: "/home/kill/RANK8"`), then [implement AR8PlayerController + Ride Lab HUD | add R8-014 golden-run tests]. Stipulate: [live work, no git commit/push unless asked]. When we wrap up: /hanoffed RANK8.
