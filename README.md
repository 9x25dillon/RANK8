# RANK//8

An independent bull-riding simulator. Eight seconds. Every movement matters.

Status: folder and filename scaffold only. No playable game, implemented simulation,
buildable Unreal project, or test suite exists yet.

The source of truth is [RANK8_MASTER_DESIGN.md](RANK8_MASTER_DESIGN.md).
The layout follows section 9.5; source filenames reserve the responsibilities in
sections 9.2, 9.3 and 19. Headers and implementations contain TODO comments only.

## Layout

- `Config/`: Unreal engine, game and input settings.
- `Content/`: editor-created arena, bull, rider, material, audio, UI and map assets.
- `Source/RANK8/`: core, dynamics, bull behavior, rider controls, rules, replay,
  presentation and game modes, initially within one planned Unreal module.
- `Plugins/R8Simulation/`: reserved for possible extraction after the vertical slice.
- `Data/`: bull, rider, ruleset and calibration profiles.
- `Tests/`: future unit, integration, golden-run and performance coverage.
- `Tools/`: telemetry viewing, profile validation and reference annotation.
- `Docs/`: architecture, physics, art, rules, decisions and asset provenance.
- `.github/`: issue templates and future automation.

Empty asset/data/test directories use `.gitkeep` so Git can retain them later.
No dummy `.uasset` or `.umap` binaries are created.

## Next implementation step

Verify the engine/toolchain, then create the Unreal Blank C++ project and
`Content/Maps/L_RideLab.umap` (R8-002). Generate the real `.uproject`, target rules
and module startup files during that step, replacing the build-rule placeholder.
The design proposes UE 5.8; no installed version or engine build has been verified.
Then implement core types, the tick clock and event recording in section 19 order.

Licensing is undecided. Git LFS patterns are prepared for Unreal assets, but LFS
has not been installed or initialized. CI and tests have not been implemented.
