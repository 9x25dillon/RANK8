# ADR 0001: Engine and Toolchain

- **Status:** Accepted (baseline pinned for Phase 0–1)
- **Date:** 2026-11-23
- **Issue:** R8-004

## Decision

Use **Unreal Engine 5.8.4** (Epic Games promoted Linux build) as the presentation, Chaos physics, and editor host, paired with a standalone **C++20** simulation core (`Source/RANK8/Core/`, `Source/RANK8/Rules/`) that has zero Unreal Engine header dependencies.

### Verified development environment
- **Engine path:** `/home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4`
- **Engine version:** `5.8.4` (`BranchName: ++UE5+Release-5.8`, `Changelist: 58902052`, `CompatibleChangelist: 55116800`, `IsPromotedBuild: 1`)
- **UE Linux toolchain:** `v26_clang-20.1.8-rockylinux8` (bundled with UE 5.8.4)
- **UBT settings:** `BuildSettingsVersion.V7`, `EngineIncludeOrderVersion.Unreal5_8`, `CppStandardVersion.Cpp20`
- **Host OS kernel:** `7.3.5-2-cachyos` (Arch/CachyOS Linux)
- **Host GPU & driver:** `NVIDIA GeForce RTX 2080 SUPER`, driver `620.73.04` (Vulkan SM6 target)
- **System compiler (for standalone Core unit tests):** `clang++ 23.1.5` (`x86_64-pc-linux-gnu`), `cmake`, `ninja`

## Alternatives considered

1. **Unreal Engine 5.2.0** (also present locally at `/home/kill/UnrealEngine/Linux_Unreal_Engine_5.2.0`): rejected because the master design targets 5.8 features (updated Chaos, Control Rig, Linux Vulkan SM6 defaults) and 5.2 is several releases behind.
2. **Unreal Engine 5.9.0 Preview 2** (partial download present): rejected because preview builds introduce breaking API churn during core architecture work.
3. **Custom engine / Fox Engine:** rejected — Fox Engine is proprietary Konami technology with no public license; a custom renderer would delay the vertical slice.

## Evidence

- Verified `Build.version`, `UnrealEditor`, and `RunUAT.sh` binaries in `/home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4`.
- Verified `TP_Blank` template conventions in UE 5.8.4 (`BuildSettingsVersion.V7`, `EngineIncludeOrderVersion.Unreal5_8`).
- Verified clean `RANK8Editor Linux Development` build via `Build.sh` (21/21 UBA actions, linked `libUnrealEditor-RANK8.so` in 45.21 s with bundled `v26_clang-20.1.8-rockylinux8` and `CppStandardVersion.Cpp20`, including `R8::Core` headers with zero errors or macro collisions).
- Remaining Phase 0 item: open `RANK8.uproject` in `UnrealEditor` and save `Content/Maps/L_RideLab.umap`.

## Migration impact

- All C++ simulation contracts (`Core/`, `Rules/`) remain engine-agnostic C++20 so engine upgrades or a future plugin extraction (`Plugins/R8Simulation/`) only touch adapter layers (`Presentation/`, `Modes/`).
- Upgrading beyond 5.8.4 requires a new ADR and re-running the golden test suite (`Tests/GoldenRuns/`).

## Rollback procedure

- Keep `RANK8.uproject` and `Target.cs` files pinned to UE 5.8.4 (`V7` / `Unreal5_8`).
- If a future UE patch breaks Linux builds or Chaos stability, revert the `.uproject`/target bump in Git and point builds back to `/home/kill/UnrealEngine/Linux_Unreal_Engine_5.8.4`.
