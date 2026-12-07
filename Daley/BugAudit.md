# Daley Bug Audit

A pass over Daley's game code (`Daley/Code/Game`), one area at a time, looking for bugs and typos. No major refactors.

For each pass:
1. Read every file in the area.
2. Fix confirmed bugs and typos.
3. Build Daley (Debug x64) and smoke-run it into the tower defense state (`Daley/Run/SmokeTest.ps1`: start, 1s, Enter, 1s, 1 to pick a modifier).
4. Add tests where worthwhile, and check that they fail on the old code. Daley has no test project, so testable logic gets tests in `EngineUnitTests` only if it can be compiled there without the game; otherwise verify by running the game.
5. Log the pass below: Fixed, Deferred/noted, and anything found in other areas or in the engine.

Engine audit: `Engine/BugAudit.md`. Engine bugs found here get logged there too.

Status: `[ ]` not started · `[~]` in progress · `[x]` cleared

| # | Area | Files | Count | Status | Date cleared | Notes |
|---|------|-------|-------|--------|--------------|-------|
| 1 | Framework & game flow | `Framework/` (incl. `Windows/`, `WASM/`), `Game`, `GameState`, `GameFlow`, `MainMenuState`, `TowerDefenseState`, `GameOverState`, `RunState`, `GameCommon`, `CommonNames`, `AllComponents`, `AllSingletonComponents`, `AllSystems`, `SSaveLoad`, `SCGameState` | 30 | [x] | 2026-12-06 | |
| 2 | Abilities | `Ability*`, `AbilityBuff`, `AbilityComponent*`, `AbilityFlags`, `AdjacentHit*`, `AoEHit*`, `Aura*`, `Laser*`, `PassiveAoE*`, `ProjectileHit*`, `HitPayload`, `CAbility`, `SAbility`, `CProjectile`, `SProjectile`, `CPuddle`, `SPuddle` | 50 | [ ] | | |
| 3 | Attributes, run modifiers & economy | `AttributeDef`, `AttributeDisplayInfo`, `AttributeSet`, `RunModifierDef`, `RunModifierPool`, `SRunModifier`, `SCRunData`, `SCurrency`, `SExperience`, `EnemyAffixDef`, `FlavorDef` | 21 | [ ] | | |
| 4 | Entities, combat & waves | `EntityDef`, `EntityDebugContext`, `SEntityFactory`, `SCEntityFactory`, `SpawnInfo`, `CHealth`, `SHealth`, `CDeath`, `SDeath`, `CLifetime`, `SLifetime`, `CTags`, `CEntityName`, `CTime`, `SEntityTime`, `CPlaceable`, `STowerSpawner`, `TowerPlacementRequest`, `SGoal`, `SCWaves`, `SWaveSpawner` | 41 | [ ] | | `SWaveSpawner` wave skipping already fixed (engine audit, 2026-12-06) |
| 5 | Movement, collision, pathing & animation | `CMovement`, `SMovement`, `SPhysics`, `CCollision`, `SCCollision`, `SCollisionHash`, `CollisionChannel`, `OverlapInfo`, `CTransform`, `SCopyTransform`, `FlowField`, `FlowGenerationCoords`, `SCFlowField`, `SFlowField`, `CAIController`, `SAIController`, `CAnimation`, `SAnimation`, `SMovementAnimation` | 36 | [ ] | | |
| 6 | World, map generation, time & lighting | `SCWorld`, `SWorld`, `Tile`, `TileDef`, `BiomeDef`, `MapGenerator*`, `NoiseParams`, `TileSelectorComponent*`, `WorldRaycast`, `WorldSettings`, `SWorldTime`, `SCTime`, `SCLighting`, `SLighting` | 33 | [ ] | | |
| 7 | Rendering & visual effects | `CRender`, `SRender*`, `*ShaderCPU`, `SInitView`, `SCRenderer`, `SCamera`, `SCCamera`, `SVisualEffects`, `FloatingTextInstance`, `SCFloatingText`, `SFloatingText`, plus `Run/Data/Shaders/*.hlsl` | 42 + 7 shaders | [ ] | | |
| 8 | Input, debug, audio & engine wrappers | `SInput`, `SCInputSystem`, `SDebugCommands`, `SDebugInput`, `SDebugOverlay`, `SDebugRender`, `SCDebug`, `SBackgroundMusic`, `SCAudioSystem`, `SCAssetManager`, `SCEventSystem`, `SCWindow`, `SCRandomNumberGenerator` | 19 | [x] | 2026-12-06 | `SBackgroundMusic::PlayBGM` already fixed (engine audit) |

Total: 272 source files.

---

## Log

<!-- One entry per pass: ### N. Area — date, then Verified, Fixed, Deferred / noted -->

### 1. Framework & game flow — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (endless mode, modifier picked, 10s, no crash). No tests added: none of this compiles without the game.

**Fixed:**
- `GameFlow::HandlePendingTransition` held a reference to `m_pendingTransitions.front()` while pushing states. `RunState::Enter` fires "PushState" during that push, which appends to the same vector and can reallocate it, leaving the reference (and the props passed down) dangling. It now copies and dequeues the transition before handling it.
- `MainMenuState`, `GameOverState` and `RunState` add a font reference with `LoadSynchronous` in `Enter` but never released it in `Exit`, so each visit leaked a ref and the font could never unload. `Exit` now calls `g_assetManager->Release(m_fontID)`.
- `SSaveLoad::LoadGame` indexed `lines[0]` and `lines[1]` without checking the file was read, so "load" with a missing or empty file crashed. It now logs an error and returns.

**Deferred / noted:**
- `Framework/WASM/main.cpp`: `emscripten_set_main_loop(MainGameLoop)` calls `g_app->Run()`, which loops forever instead of running one frame. Needs a per-frame entry point; WASM build not exercised here.
- `Game.cpp`: `m_threadCount = std::thread::hardware_concurrency()` can be 0 on some platforms.
- `GameState::Enter/Exit` add and remove the TimeDilation command info per state, so with stacked states, exiting the top one removes it while the one below is still active.
- `Application::m_gameClock` is unused; `Game::Quit` duplicates the QuitEvent path.
- `TowerDefenseState::Restart` destroys every `CDeath` entity, not only enemies (fine today since only enemies have one).
- `SSaveLoad::SaveGame` writes the `uint32_t` seed with `%i`; round-trips through `StringToInt` but prints negative above `INT_MAX`. Save/load is a stub (no tiles or entities yet).
- `StaticGameSettings::s_vulnerabilityExponent` is `double` initialised with `0.5f`; harmless.

**Engine:** nothing new.

### 8. Input, debug, audio & engine wrappers — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (`SmokeTest.ps1`, 10s, no crash). No tests added: none of this compiles without the game.

**Fixed:**
- `SCAudioSystem::m_bgmSoundID` had no initializer, and `SBackgroundMusic::PlayBGM` checks it on startup. With 0 or garbage it could "resume" some other sound instead of starting the music. It now starts as `UINT32_MAX` (`AudioSystem::s_invalidSoundID`).
- `SDebugOverlay` level line printed the `double` experience values with `%llu` (garbage numbers); now `%.0f`.
- `SDebugOverlay` info card title passed an `EntityID` struct to `%d`; now prints index and generation.
- `SDebugInput`: the Ctrl+K block was commented "Debug Enemy Spawning" but destroys every entity with health; comment fixed.

**Deferred / noted:**
- `SDebugCommands::God` is registered with a "duration" arg it ignores (it just toggles).
- `SDebugCommands::Spawn` rolls rarity with `g_rng` instead of the `rng` it already fetched, and only uses the base rare/magic chances.
- `SDebugCommands::SetDebugPlacementEntity` silently ignores an unknown name.
- `SDebugRender` draws the debug grid before calling `BeginCamera`, so it relies on the previous system's camera.
- `SDebugOverlay` indexes `m_missionGenData[m_missionIndex]` without a bounds check.
- `SCAudioSystem::m_bgmVolume` defaults to 0 (music silent unless set); left as-is, may be intended.

**Engine:** nothing new.
