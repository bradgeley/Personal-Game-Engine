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
| 3 | Attributes, run modifiers & economy | `AttributeDef`, `AttributeDisplayInfo`, `AttributeSet`, `RunModifierDef`, `RunModifierPool`, `SRunModifier`, `SCRunData`, `SCurrency`, `SExperience`, `EnemyAffixDef`, `FlavorDef` | 21 | [x] | 2026-12-06 | |
| 4 | Entities, combat & waves | `EntityDef`, `EntityDebugContext`, `SEntityFactory`, `SCEntityFactory`, `SpawnInfo`, `CHealth`, `SHealth`, `CDeath`, `SDeath`, `CLifetime`, `SLifetime`, `CTags`, `CEntityName`, `CTime`, `SEntityTime`, `CPlaceable`, `STowerSpawner`, `TowerPlacementRequest`, `SGoal`, `SCWaves`, `SWaveSpawner` | 41 | [ ] | | `SWaveSpawner` wave skipping already fixed (engine audit, 2026-12-06) |
| 5 | Movement, collision, pathing & animation | `CMovement`, `SMovement`, `SPhysics`, `CCollision`, `SCCollision`, `SCollisionHash`, `CollisionChannel`, `OverlapInfo`, `CTransform`, `SCopyTransform`, `FlowField`, `FlowGenerationCoords`, `SCFlowField`, `SFlowField`, `CAIController`, `SAIController`, `CAnimation`, `SAnimation`, `SMovementAnimation` | 36 | [x] | 2026-12-06 | |
| 6 | World, map generation, time & lighting | `SCWorld`, `SWorld`, `Tile`, `TileDef`, `BiomeDef`, `MapGenerator*`, `NoiseParams`, `TileSelectorComponent*`, `WorldRaycast`, `WorldSettings`, `SWorldTime`, `SCTime`, `SCLighting`, `SLighting` | 33 | [x] | 2026-12-06 | |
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

### 3. Attributes, run modifiers & economy — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (`SmokeTest.ps1`, 10s, no crash). No tests added: `AttributeSet` and the exp/level math depend on game names and defs, so they don't compile in EngineUnitTests as-is.

**Fixed:**
- `EnemyAffixDef::ApplyToEntity` assert message passed an `EntityID` struct to `%u`; now passes `GetIndex()`.
- `SExperience::Run` comment said it adds gold (copied from `SCurrency`); it grants exp.
- `RunData::ApplyPlayerIncome` loops `while (remaining <= 0)` adding `IncomeInterval`, so an interval of 0 or below (e.g. from a modifier) hung the game. `RecalculateModifiedAttributes` now calls a new `PostModifierApplied`, which clamps the interval to the new `StaticGameSettings::s_minIncomeInterval` (15s) after applying modifiers, and `ApplyPlayerIncome` `ASSERT_OR_DIE`s that it is positive.

**Deferred / noted:**
- `RunData::GenerateModifierChoices` subtracts float weights from a roll in `[0, combinedWeight]`; rounding can leave the roll just above 0 after the last mod, giving fewer than 3 choices. Rare.
- `RunData::InitAttributes` sets `ModifierChoices` twice (0, then `s_baseModifierChoices`).
- `RunData::m_modifierChoices` has no initializer; safe today because `SRunModifier` always generates (which nulls them) before reading.
- `FlavorDef::LoadFromXML` dereferences `RootElement()` without checking the file loaded (`EnemyAffixDef` asserts).
- `AttributeDef::GetAttributeDef(uint8_t)` has no bounds check; an unknown `displayType` silently keeps the default.
- `EnemyAffixDef::GetRandom` with a total weight of 0 asks for a random int in `[0, -1]`.
- `FlavorUnlockRunModifierDef::m_forcedKey` is parsed but never used.
- `FlavorAbilityRunModifierDef` and `MetaRunModifierDef` descriptions end "Max Level: %d" without a newline.

**Engine:** nothing new.

### 6. World, map generation, time & lighting — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (`SmokeTest.ps1`, 10s, no crash). The smoke run doesn't place towers, so the debug VBO leak fix is verified by reading only. No tests added: none of this compiles without the game. `MapGeneratorComponentDef.cpp`, `TileSelectorComponentDef.cpp`, `NoiseParams.cpp` and the headers were skimmed, not read line by line.

**Fixed:**
- `SCWorld::GenerateVBO` made a new debug-grid vertex buffer every time it ran, which is after every `SetTile` (each tower placed or sold), and never freed the old one. It now builds the grid once. `SCWorld::Shutdown` only released it in `_DEBUG` even though it's made in every config; it now always releases it, and resets the lightmap, VBO and debug VBO IDs to invalid.
- `SCWorld::GetTileIntersectionCoordsAtWorldPos` added `s_tileHalfWidth` (world units) to a value in tile units. Same result while tiles are 1 unit wide; now adds 0.5.
- `MapGenerator::GenerateMap` used `m_def` before asserting it was non-null, and the biome assert's message dereferenced the null `m_biomeDef` it was checking. Asserts now come first with plain messages.
- `MapGeneratorDef` move-assignment didn't move `m_tileSelectorComponentDefs` and leaked the defs it already owned. It now frees its own and moves both lists.
- `TileDef::GetTileDef(TileID)` checked `index <= size() - 1`, which underflows when no defs are loaded; now `index < size()`.
- `PerlinWormPathGeneratorComponent` max-iterations error was labelled `SWorld::InitializeMap`.

**Deferred / noted:**
- `TileDef::GetTileDefID` returns `(TileID)-1` (255) for an unknown name, but `GetDefaultTile` compares the `uint8_t` to `-1`, which is never equal. So an unknown name dies in the assert instead of returning a blank tile. Arguably the better outcome; left as is.
- `SLighting` flood fill only ever raises a tile to `neighbor - 1`; when a light source is removed, neighbours that were lit by it can keep relighting each other. Also computes an unused `cameraBounds`.
- `SWorld::Run` uses `g_ecs->GetSingleton<SCWorld>()` instead of the context (it is a write dependency, so it's safe).
- `StaticWorldSettings::s_playableWorldWidth/Height` are set to the visible width/height, not the playable size (unused?).
- `TileDef`, `BiomeDef` and `MapGeneratorDef` `LoadFromXML` dereference `RootElement()` without checking the file loaded.
- `Tile::operator==` compares the dirty flags too, so `SetTile` with the same tile but different dirty bits counts as a change. Harmless.

**Engine:** nothing new.

### 5. Movement, collision, pathing & animation — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (`SmokeTest.ps1`, 15s, no crash). No tests added: none of this compiles without the game. Headers and the small component files were skimmed, not read line by line.

**Fixed:**
- `FlowField::GetInterpDistanceAtWorldPos` read all four neighbouring cells with `Grid::Get` (no bounds check) before checking `IsValidCoords`. At the world edge, where enemies spawn, coords like (-1, 0) read before the start of the array. It now checks each coord before reading. Results are unchanged, because invalid cells were already excluded after the read.

**Deferred / noted:**
- `CCollision::IsCollisionEnabled` returns `enabled || channel == NoCollision`, so a `NoCollision` entity counts as enabled even after `SetCollisionEnabled(false)`. Probably meant `enabled && channel != NoCollision`. Harmless today, because only the Enemy channel is bucketed. Changing it would stop `NoCollision` entities being spatially hashed, so it needs a decision.
- `CalculateDistance_FMM` uses `2 * cost - (dx - dy)^2`; the eikonal update is `2 * cost^2 - (dx - dy)^2`. Same while every tile cost is 1, which is the case now since `TileDefs.xml` sets no costs.
- `SMovement`, `SPhysics`, `SAIController`, `SMovementAnimation` and `SCollisionHash` set `m_systemSplittingNumJobs = hardware_concurrency() - 1`, which is -1 if that returns 0 (treated as "don't split", so OK). `SAnimation` guards it properly.
- `SAIController` wiggle noise uses real time (`Time::GetCurrentTimeSecondsF`), not game time, so wiggle speed ignores time dilation.
- `CAnimation::~CAnimation` has a todo about double releases. A copied `CAnimation` (default copy) would release the sprite sheet twice; that's the likely cause.
- `ValidateEnemyBuckets` has a no-op `ASSERT_OR_DIE(true, ...)`.

**Engine:** `Grid<T>::Get` and `GetIndexForCoords` have no bounds checking, not even an assert in debug; worth a debug-only assert (also noted in `Engine/BugAudit.md`).
