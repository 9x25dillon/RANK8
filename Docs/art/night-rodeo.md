# Night Rodeo — art direction & tuning (F0 Ride Lab)

Direction: **premium televised rodeo at night** (design §7). Dark sky, four floodlight
towers with volumetric beams, dust glowing in the light, crowd stands, readable
silhouettes. Approved by the user 2026-11-24.

## Architecture (additive lane)

The presentation actors read simulation state to pose the bull, rider, gate and
cameras. The night-rodeo layer adds venue dressing and rendering controls.
See [graphics-pass.md](graphics-pass.md) for the current proxy and scalability pass.

- `Tools/asset_gen/gen_r8_materials.py` — headless generator for 9 PBR assets in
  `Content/Materials` (idempotent; run via `run_asset_gen.sh` after an editor build).
- `Presentation/R8ProxyShapes.h` — `TintProxy` now applies `M_R8_Surface` (PBR) instead
  of flat `BasicShapeMaterial`; same signature. Helpers: `ApplyMaster`,
  `SetProxyScalar`, `SetProxyVector`.
- `Presentation/R8NightRodeoSubsystem` (tickable world subsystem) spawns
  `AR8NightRodeoRig` at the arena director's transform once it exists.
- `AR8NightRodeoRig` — venue dressing, night rig, post FX and runtime upgrades of
  director materials (found by component name: `DirtFloor`, `DustPuff*`,
  `ArenaKeyLight`). Keep those names stable or update `UpgradeExistingMaterials()`.
  `AR8BullActor::RefreshColors()` owns hide materials so profile changes also tint
  the added anatomy consistently.
- `UR8ImpactCameraShake` — Perlin jolt (EngineCameras plugin) triggered by the rig's
  landing observer (bull body vertical-velocity sign flip near rest height).

## Materials

| Asset | Kind | Key params |
|---|---|---|
| M_R8_Surface | master | Color, Roughness (0.8), Metallic (0), EmissiveColor × EmissiveStrength |
| M_R8_Steel / Wood / Fabric | MICs of Surface | painted metal / bleachers / cloth |
| M_R8_Dirt | master | WorldPosition × NoiseScale → gradient noise → ColorA/B lerp + roughness lerp |
| M_R8_Hide | MIC of Dirt | mottled bull hide, roughness 0.55–0.75 |
| M_R8_Dust | master, unlit, translucent | emissive = Color × Brightness(5); opacity = (1−Fresnel) × DepthFade(40) × wisp noise × Opacity. Unlit on purpose: per-pixel-lit translucency is needlessly expensive for puffs. |
| M_R8_Emissive | master, unlit | EmissiveColor × Strength (lamp lenses) |
| M_R8_Crowd | master | PerInstanceRandom → two-color lerp (ISM crowd) |
| M_R8_ScoreboardText | master, unlit, translucent | FontSampleParameter "Font" × vertex color × Glow(8); opacity = smoothstep(0.4, 0.6, font alpha). Assign via `SetTextMaterial`; the engine's text MID cache binds the font pages automatically. |

Generator gotchas (verified against 5.8.4): Noise input pin is `"World Position"`;
DepthFade input pin is `"Opacity"`; FontSample/VertexColor outputs are mask-named
(`""`, `R`, `G`, `B`, `A` — no `"RGB"`); `MaterialEditingLibrary` scalar/vector MIC
setters **always return False** (engine bug) — don't assert on them. Run editor
commandlets with `-DisablePlugins=AndroidFileServer` and check `git diff Config/` after.

TextRender orientation: glyph front face is local **-X** (reads correctly from that
side), so a board on the +X wall facing the arena needs **identity rotation**.

## Lighting & atmosphere (rig BeginPlay)

- Template sun → 0.02 lux, pitch +15° (below horizon), shadows off; SkyLight 0.3;
  volumetric clouds hidden. SkyAtmosphere renders the night sky naturally.
- Spawned cool moon fill: directional 1.2 lux (0.6, 0.7, 1), pitch −35°, no shadows —
  keeps stands, crowd and silhouettes readable.
- Height fog: density 0.028, falloff 0.25, opacity 0.85, start distance 100 cm,
  inscattering (0.01, 0.012, 0.02); scattering distribution 0.25,
  albedo (210,215,225), extinction 0.9. Volumetrics are off on Low.
- 4 towers at (±16 m, ±16 m), 9 m poles. Per tower: key spot 320 klm warm
  (1, 0.85, 0.65), cone 55/35, **shadows on**, source radius 12, scattering 1.6,
  aimed at (±5 m, ±4 m); fill spot 160 klm cool (0.75, 0.82, 1), cone 65/40, no
  shadows, scattering 0.8, aimed at centre. The director's own ArenaKeyLight is
  retuned to 140 klm warm with shadows. A 30 klm shadowless wash lights the scoreboard.
- Renderer (DefaultEngine.ini): EV100 exposure units
  (`ExtendDefaultLuminanceRange=True`), no Lumen, SSR reflections,
  quality-dependent fog, SSR and motion blur in `DefaultScalability.ini`.
  High uses an 8 px / 64 z fog grid and motion blur quality 2.

## Post-process (unbound volume, priority 100)

Bloom 0.35, vignette 0.18, grain 0.035, fringe 0, motion blur 0.12, white temp 5400 K,
saturation 1.05, contrast 1.04, cool shadow gain (0.95, 0.97, 1.05).
Auto-exposure EV100 window **4.5–6.5**, bias 0.25, speed up 2.5 / down 1.0, percent 70/90.

## Playtest hooks (rig)

`-R8AutoRide` calls `RequestReady()` 2 s after the rig spawns; `-R8Photo` writes
`Saved/Screenshots/LinuxEditor/R8Night_{0,1,2}.png` at 3/6/10 s; the rig logs average
fps once at 12 s. Example:
`UnrealEditor RANK8.uproject -game -windowed -ResX=1600 -ResY=900 -R8AutoRide -R8Photo`.

## Tuning knobs (first things to touch)

- Too dark/bright: EV100 window, then key-spot lumens.
- Beams too strong/weak: `VolumetricScatteringIntensity` per spot, fog density.
- Dust too opaque: `Opacity` on the DustPuff MIDs (0.26 peak); `Brightness` (2.0) for glow.
  Effects quality limits active puffs to 4/8/12/16 on Low/Medium/High/Epic.
- Perf drops: fill-spot scattering → 0.4, `r.VolumetricFog.GridPixelSize=16`,
  `r.SSR.Quality=1`.
- Historical check: **100 fps average** at 1600×900 on RTX 2080 SUPER, before the
  current proxy/preset pass. This is not a percentile result; use the current report
  in [graphics-pass.md](graphics-pass.md) for P50/P95 and measurement limits.
- Ambient haze spheres were tried and removed: against the dark scene any additive
  veil reads as a solid ball; the volumetric fog carries the atmosphere instead.
- Playtest logs: read `Saved/Logs/RANK8.log`, NOT the shell-redirected stdout —
  ShaderCompileWorker shares that pipe and corrupts/loses game log lines.

## Known limits / deferred

- Replay letterbox bars: deferred to the replay-polish lane (HUD is Antigravity's file).
- Dust/shake are live-ride only; replay frames carry no contact events.
- Scoreboard shows phase + official time (0.25 s poll), not a live clock.