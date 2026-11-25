# RANK//8

An independent physically grounded bull-riding simulator. **Eight seconds. Every movement matters.**

The source of truth is [RANK8_MASTER_DESIGN.md](RANK8_MASTER_DESIGN.md).

## Current Architecture & Playable Features

- **Authoritative 120 Hz C++20 Simulation (`Source/RANK8/Sim`, `Dynamics`, `BullAI`, `Rider`, `Rules`, `Core`)**:
  Engine-independent SI physics shared identically between Unreal Engine 5.8.4 and headless test/tuning binaries.
  - **4-Hoof Contact Patch Model**: FL/FR/RL/RR spring-damper dirt contacts, slip speeds, and isotropic `||F_drag_xy|| <= μ·N` Coulomb friction.
  - **Coupled Rider Balance & Free-Arm Poise**: 2-axis inverted pendulum (lateral lean + fore-aft pitch), leg squeeze seat damping, force-limited riding-hand rope grip, and active free-arm counterbalance with debounced `FreeHandContact` disqualification.
  - **Stateful Bull Policy FSM (§6.2)**: `ChuteHold -> Release -> AcquireFooting -> BuckCycle / Kick / SpinLeft / SpinRight / Reverse / NoseDive -> WindDown` with minimum/maximum dwell windows and grounded exit gates (no mid-air phase chopping).
  - **Approximate 100-Point Rodeo Scoring & Replay Bookmarks**: Independent `RANK8_STANDARD` 0–50 Bull + 0–50 Rider scoring (rider/total awarded only on qualified 8.000 s rides; assisted vs. unassisted brackets strictly segregated) plus top-3 destabilizing moment bookmarks.
- **Data-Driven Bull Roster (`Data/bulls/*.json`)**:
  - `PracticeBull_00` — **Schoolmaster** (Practice Chute rhythm bull, no nose-dives)
  - `TestBull_01` — **Iron Chute** (balanced power right-spinner)
  - `Sidewinder_02` — **Sidewinder** (whip-fast left spinner & direction reversals)
  - `Tombstone_03` — **Tombstone** (heavy championship eliminator, violent kicks & front-end plants)
- **Unreal 5.8.4 Presentation & Ride Lab (`Source/RANK8/Modes`, `Presentation`, `Replay`)**:
  - Indoor rodeo arena with steel bucking chute, animated swinging delivery gate, arena lighting, contact-driven hoof dust bursts, articulated procedural bull & rider proxies, and post-ride buck-off dismounts.
  - Four camera perspectives (`Chase`, `Broadcast`, `Rider POV`, `Orbit`).
  - Read-only state replay (`0.1x..1.0x` slow-motion, frame scrubbing, `1/2/3` peak-moment bookmarks, synchronized replay telemetry & rolling oscilloscope chart).

## Controls (Keyboard / Gamepad)

| Action | Keyboard | Gamepad |
|---|---|---|
| Pelvis lean / fore-aft | `A/D`, `W/S` | Left Stick |
| Torso twist / free-arm poise | `Arrow Keys` | Right Stick |
| Leg squeeze | `Space` (hold) | Left Trigger (hold) |
| Riding-hand grip (wrap & hold) | `Right Shift` / `RMB` / `F` (hold) | Right Trigger (hold) |
| Stability Focus (declared assist) | `Left Shift` | Left Bumper (in ride) |
| Release chute / Retry seed | `Enter` | `A` / South |
| New seed variation | `N` | `X` / West |
| Back to chute | `R` | `B` / East |
| Select bull (chute) / Scrub (replay) | `[` and `]` | D-Pad Left / Right |
| Play / Pause Replay | `Tab` | Right Bumper |
| Cycle Replay Speed (`1x..0.1x`) | `V` | Left Bumper (post-ride) |
| Jump to Peak Bookmarks | `1` / `2` / `3` | — |
| Cycle Camera Mode | `C` | `Y` / North |
| Cycle Game Mode (`Ride Lab` / `Practice` / `Event Night`) | `M` | — |
| Toggle Bull Book & Scouting Card | `B` | — |
| Cycle Skill / Assist Preset (chute) | `G` | — |
| Toggle Telemetry / Trace Chart / 3D Vectors | `F1` / `F2` / `F3` | `Back` |

## Build & Launch (Linux, UE 5.8.4)

```fish
# Headless C++20 build (Core, Subsystem, Golden, Balance Sweep)
cmake -S Tests/Unit -B build/tests -G Ninja; and cmake --build build/tests

# Unreal Engine 5.8.4 Editor module build
env XDG_CONFIG_HOME=/tmp/ue-config XDG_CACHE_HOME=/tmp/ue-cache XDG_DATA_HOME=/tmp/ue-data ~/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Build/BatchFiles/Linux/Build.sh RANK8Editor Linux Development -Project=$HOME/RANK8/RANK8.uproject -WaitMutex -FromMsBuild

# Launch playable Ride Lab
~/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Binaries/Linux/UnrealEditor $HOME/RANK8/RANK8.uproject -game -windowed -ResX=1600 -ResY=900
```
