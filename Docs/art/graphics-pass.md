# Graphics pass — procedural ride presentation

Completed in `feat/gfx-codex`, based on `7b2f055`, on 2026-12-14 (local time).
Changes are uncommitted. This is a procedural-proxy improvement, not final character art.

## Changes

- `Presentation/R8BullActor.{h,cpp}`: rounded barrel, brisket, haunch and shoulder
  hump; muzzle, eyes, ears, swept horns, segmented rope, tail tuft, articulated knees
  and hocks. Profile hide colors apply to all added anatomy.
- `Presentation/R8RiderCharacter.{h,cpp}`: connected upper/lower arms, a render-only
  riding-hand reach, bent legs, chaps/fringe, boots, belt, vest and a broader cowboy
  hat. Existing posture/contact state drives motion. Rider POV hides the head/hat
  and disables rotation lag so those pieces do not enter the view. Chase and
  Broadcast apply a 120 cm rightward `SocketOffset` (`FVector(0.0, 120.0, 0.0)`) so
  the bull and rider sit centre-left, clear of the right-hand Event Night board;
  Rider POV and Orbit reset `SocketOffset` to zero.
- `Presentation/R8ProxyShapes.h`: shared endpoint-based posing for basic mesh segments.
- `Presentation/R8NightRodeoRig.cpp`: narrower exposure range, less grain/bloom,
  reduced fog/dust opacity, and `-R8Quality=0..3` launch selection.
- `Modes/R8ArenaDirector.cpp`: rougher painted steel and a quality-dependent dust
  budget. The simulation still supplies contact events.
- `Config/DefaultScalability.ini` and `DefaultEngine.ini`: four rendering tiers.
  Simulation timing, physics, gameplay, replay and HUD code were not edited.
- `Tools/asset_gen/{capture_graphics,profile_graphics,summarize_profile}.py`:
  repeatable capture, measurement and summary scripts, including optional
  `-R8CaptureEventNight` mode that preserves the HUD and advances Event Night
  rounds cleanly across all four cameras. The material-generation launcher now
  resolves its own worktree instead of hardcoding the main checkout. No material
  assets were regenerated.

## Presets

Select at launch with `-R8Quality=0`, `1`, `2` or `3`. For a running development
build, `Scalability 0` through `Scalability 3` use the same tier definitions.
These are rendering controls; they do not change the ride clock or apply an FPS cap.

| Setting | Low | Medium | High | Epic |
|---|---:|---:|---:|---:|
| Render percentage | 100 | 100 | 100 | 100 |
| Virtual shadow pages | 512 | 1024 | 2048 | 4096 |
| Local shadow rays | 0 | 2 | 4 | 8 |
| Volumetric fog grid | off | 16 px / 32 z | 8 px / 64 z | 8 px / 96 z |
| SSR quality | 0 | 1 | 2 | 3 |
| Motion blur quality | 0 | 0 | 2 | 3 |
| Dust pool used for new puffs | 4 | 8 | 12 | 16 |

UE's remaining scalability groups retain their engine defaults.
Existing puffs finish fading when switching to a lower tier.

## Measured frame times

Linux Unreal Editor 5.8.4 Development, standalone `-game -RenderOffscreen`,
1600×900, Broadcast camera, RTX 2080 SUPER, i9-9900K. VSync and the frame cap were
disabled. Each tier warmed for six seconds, then accumulated ten seconds of live
ride samples over nine attempts using seeds 17, 23 and 41. Held inputs were grip
1.0 and leg squeeze 0.6, with neutral balance and no assistance.

| Tier | Frames | P50 ms | P95 ms | Sim ticks / wall second |
|---|---:|---:|---:|---:|
| Low | 2381 | 3.95 | 5.69 | 118.29 |
| Medium | 2254 | 4.28 | 6.01 | 119.66 |
| High | 1893 | 5.12 | 7.07 | 119.67 |
| Epic | 1729 | 5.63 | 7.29 | 119.68 |

High met the predeclared **P95 ≤ 16.67 ms** bar after adding the 120 cm centre-left
camera framing offset. Every tier reported a simulation target of 120 Hz and
120.0 ticks per simulated second in the recorded data. Wall-clock tick throughput
is shown separately above; it was not exactly 120.

The script measures Slate post-tick wall-clock intervals, including Python overhead,
not isolated GPU time. It excludes screenshots, resets, quality changes, completed
rides and the first 0.2 seconds of each ride. The neutral rider falls after roughly
1.17–1.59 seconds, so this covers repeated early rides, not a full eight-second ride,
late-ride effects, all bulls, or a packaged production build. These results do not
establish a performance improvement over the original build.

Raw data: `Saved/Profiling/Graphics/frame-times.json`.
Log: `/tmp/r8-gfx-profile.log`.
Use `python3 Tools/asset_gen/summarize_profile.py` to reproduce the summary and
derive simulation throughput from the recorded tick/time differences.

## Screenshots and review

All files below are local artifacts under this worktree's `Saved/` directory.
They are not tracked assets. Final captures use High quality, seed 6 and held grip.
The script verifies the held input and rejects a completed ride before capture.
Final requested ride frames were at ticks 138, 126, 126 and 126 respectively
(about 1.05–1.15 simulated seconds); actual screenshot rendering follows the request.

| Camera | Original chute | Final chute | Original live ride | Final live ride |
|---|---|---|---|---|
| Chase | [before](../../Saved/Screenshots/Graphics/before_valid/chase_chute.png) | [after](../../Saved/Screenshots/Graphics/after/chase_chute.png) | [before ride](../../Saved/Screenshots/Graphics/before_valid/chase_ride.png) | [after ride](../../Saved/Screenshots/Graphics/after/chase_ride.png) |
| Broadcast | [before](../../Saved/Screenshots/Graphics/before_valid/broadcast_chute.png) | [after](../../Saved/Screenshots/Graphics/after/broadcast_chute.png) | [before ride](../../Saved/Screenshots/Graphics/before_valid/broadcast_ride.png) | [after ride](../../Saved/Screenshots/Graphics/after/broadcast_ride.png) |
| Rider POV | [before](../../Saved/Screenshots/Graphics/before_valid/rider_pov_chute.png) | [after](../../Saved/Screenshots/Graphics/after/rider_pov_chute.png) | [before ride](../../Saved/Screenshots/Graphics/before_valid/rider_pov_ride.png) | [after ride](../../Saved/Screenshots/Graphics/after/rider_pov_ride.png) |
| Orbit | [before](../../Saved/Screenshots/Graphics/before_valid/orbit_chute.png) | [after](../../Saved/Screenshots/Graphics/after/orbit_chute.png) | [before ride](../../Saved/Screenshots/Graphics/before_valid/orbit_ride.png) | [after ride](../../Saved/Screenshots/Graphics/after/orbit_ride.png) |

### Event Night HUD framing validation (brief v2)

Validated against an isolated local snapshot of `main` (`8e83dd0`, preserving
`R8RideHUD.{h,cpp}`) overlaid with this worktree's graphics files under
`Saved/GraphicsIntegration` (no merge, rebase, or edits to `/home/kill/RANK8`).
Captured at 1600×900, High quality (`-R8Quality=2`), with `-R8NoBullBook` and
`-R8CaptureEventNight` (requested live-ride ticks 77, 66, 66 and 67):

| Camera | Event Night chute (board visible) | Event Night live ride (live HUD) |
|---|---|---|
| Chase | [event_night chase chute](../../Saved/Screenshots/Graphics/event_night/chase_chute.png) | [event_night chase ride](../../Saved/Screenshots/Graphics/event_night/chase_ride.png) |
| Broadcast | [event_night broadcast chute](../../Saved/Screenshots/Graphics/event_night/broadcast_chute.png) | [event_night broadcast ride](../../Saved/Screenshots/Graphics/event_night/broadcast_ride.png) |
| Rider POV | [event_night pov chute](../../Saved/Screenshots/Graphics/event_night/rider_pov_chute.png) | [event_night pov ride](../../Saved/Screenshots/Graphics/event_night/rider_pov_ride.png) |
| Orbit | [event_night orbit chute](../../Saved/Screenshots/Graphics/event_night/orbit_chute.png) | [event_night orbit ride](../../Saved/Screenshots/Graphics/event_night/orbit_ride.png) |

Direct inspection of all eight Event Night captures confirmed that Chase (~38% from
the left edge) and Broadcast (~45% from the left edge) keep the bull and rider
centre-left with clear separation from the right-hand Event Night board, top-left
telemetry panel, left callout ticker, bottom beat strip / `TO LEAD` line, and
bottom-right balance trace. Rider POV and Orbit keep zero `SocketOffset` and show
no head/hat clipping.

Reviewed the four camera views for silhouette, exposure and near-plane clipping.
The review found shirt geometry protruding through the vest; the final build widens
the vest to cover it. Head/hat geometry no longer obstructs Rider POV.
The valid original images were recovered by building an isolated snapshot of
`7b2f055` under `Saved/GraphicsBaseline` and running the corrected capture script
at High / 100% resolution. Original ride requests were at ticks 137, 126, 126 and
126: within one tick of the final requests. This preserves the final source and
provides all four before/after camera pairs. The older `before/*_ride.png` trial
files lost grip and captured a finished ride; do not use those for comparison.

The final images still show simple proxy shapes and some bull/chute overlap during
departure. The POV frame mostly shows the arena; further body-awareness framing
would be a separate camera pass. No physics correction is claimed here.

## Reproduction and verification

Run one Unreal process at a time. Commands below work from this worktree; keep
`-MaxParallelActions=8` or lower on the shared machine.

Build (passed; final incremental build 5.01 seconds):

```sh
cd /home/kill/RANK8-gfx
env XDG_CONFIG_HOME=/tmp/ue-config-gfx XDG_CACHE_HOME=/tmp/ue-cache-gfx XDG_DATA_HOME=/tmp/ue-data-gfx \
  nice -n 10 /home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Build/BatchFiles/Linux/Build.sh \
  RANK8Editor Linux Development -Project=/home/kill/RANK8-gfx/RANK8.uproject \
  -WaitMutex -FromMsBuild -MaxParallelActions=8
```

Final capture (exit 0 and `R8_CAPTURE: complete`; eight screenshots saved):

```sh
env XDG_CONFIG_HOME=/tmp/ue-config-gfx XDG_CACHE_HOME=/tmp/ue-cache-gfx XDG_DATA_HOME=/tmp/ue-data-gfx \
  nice -n 10 /home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Binaries/Linux/UnrealEditor \
  /home/kill/RANK8-gfx/RANK8.uproject -game -RenderOffscreen -windowed -ResX=1600 -ResY=900 \
  -unattended -nosplash -nosound -nocrashreports -DisablePlugins=AndroidFileServer \
  '-ExecCmds=py /home/kill/RANK8-gfx/Tools/asset_gen/capture_graphics.py' \
  -R8CaptureLabel=after -R8Quality=2 -abslog=/tmp/r8-gfx-after.log
```

Event Night HUD capture on the isolated `8e83dd0` + graphics snapshot (build passed
in 54.10 seconds; capture exit 0 and `R8_CAPTURE: complete`; eight screenshots copied
to `Saved/Screenshots/Graphics/event_night/`):

```sh
env XDG_CONFIG_HOME=/tmp/ue-config-gfx XDG_CACHE_HOME=/tmp/ue-cache-gfx XDG_DATA_HOME=/tmp/ue-data-gfx \
  nice -n 10 /home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Build/BatchFiles/Linux/Build.sh \
  RANK8Editor Linux Development -Project=/home/kill/RANK8-gfx/Saved/GraphicsIntegration/RANK8.uproject \
  -WaitMutex -FromMsBuild -MaxParallelActions=8
env XDG_CONFIG_HOME=/tmp/ue-config-gfx XDG_CACHE_HOME=/tmp/ue-cache-gfx XDG_DATA_HOME=/tmp/ue-data-gfx \
  nice -n 10 /home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Binaries/Linux/UnrealEditor \
  /home/kill/RANK8-gfx/Saved/GraphicsIntegration/RANK8.uproject -game -RenderOffscreen -windowed \
  -ResX=1600 -ResY=900 -unattended -nosplash -nosound -nocrashreports -DisablePlugins=AndroidFileServer \
  -R8NoBullBook '-ExecCmds=py /home/kill/RANK8-gfx/Tools/asset_gen/capture_graphics.py' \
  -R8CaptureLabel=event_night -R8CaptureEventNight -R8Quality=2 -abslog=/tmp/r8-gfx-event-night.log
```

Profile (exit 0 and `R8_PROFILE: complete`; all four tiers recorded):

```sh
env XDG_CONFIG_HOME=/tmp/ue-config-gfx XDG_CACHE_HOME=/tmp/ue-cache-gfx XDG_DATA_HOME=/tmp/ue-data-gfx \
  nice -n 10 /home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4/Engine/Binaries/Linux/UnrealEditor \
  /home/kill/RANK8-gfx/RANK8.uproject -game -RenderOffscreen -windowed -ResX=1600 -ResY=900 \
  -unattended -nosplash -nosound -nocrashreports -DisablePlugins=AndroidFileServer \
  '-ExecCmds=py /home/kill/RANK8-gfx/Tools/asset_gen/profile_graphics.py' \
  -abslog=/tmp/r8-gfx-profile.log
python3 Tools/asset_gen/summarize_profile.py
git diff --check
git diff -- Config
```

`git diff --check` passed. Config changes contain only the intended rendering
settings; no AndroidFileServer token was injected. No unit test suites were run,
following the user's standing instruction to build forward until checks are requested.
No commit, push, merge or PR was performed.

The isolated baseline build also passed (66.04 seconds). It used the same build
command with `-Project=/home/kill/RANK8-gfx/Saved/GraphicsBaseline/RANK8.uproject`.
The baseline capture used that project path, the same rendering flags and
`-ExecCmds=Scalability 2,r.ScreenPercentage 100,py /home/kill/RANK8-gfx/Tools/asset_gen/capture_graphics.py`,
with `-R8CaptureLabel=before_valid` and `-abslog=/tmp/r8-gfx-before-valid.log`.
All eight files were copied to the `before_valid` directory linked above after
the log reported completion. The isolated source/build artifacts remain local in
`Saved/GraphicsBaseline` and `Saved/GraphicsIntegration`; no final source files
were reverted.

## Next work

Replace the proxies with original authored meshes when the visual direction is
approved. Revisit POV body awareness and the chute overlap with the owning lane.
Before a production performance claim, measure a packaged build through complete
rides and representative bulls.

Post-integration hooks on `main` (`8e83dd0`) that presentation can react to once
this graphics pass is merged:
- `LastFrontTouchdownS()` / front-hoof landings: trigger scaled dust bursts and a
  subtle landing thump in `R8ArenaDirector` / camera rig.
- `R8RideSimulation::Moments()` (`BigKick`, `SpurOnBeat`, `SpurOffBeat`, `Edge`,
  `Save`, `Horn`): drive brief floodlight/horn flash, crowd bounce swell, and an
  `OPEN SEAT!` camera kick on off-beat spur exposure.
- Spur open-seat window (`0.22 s`) and outcome slow motion (`0.3x` global time
  dilation): add a rider leg spur-kick pose and verify camera shake / dust decay
  read cleanly in slow motion.
