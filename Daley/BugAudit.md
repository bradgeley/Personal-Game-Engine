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
| 2 | Abilities | `Ability*`, `AbilityBuff`, `AbilityComponent*`, `AbilityFlags`, `AdjacentHit*`, `AoEHit*`, `Aura*`, `Laser*`, `PassiveAoE*`, `ProjectileHit*`, `HitPayload`, `CAbility`, `SAbility`, `CProjectile`, `SProjectile`, `CPuddle`, `SPuddle` | 50 | [x] | 2026-12-06 | |
| 3 | Attributes, run modifiers & economy | `AttributeDef`, `AttributeDisplayInfo`, `AttributeSet`, `RunModifierDef`, `RunModifierPool`, `SRunModifier`, `SCRunData`, `SCurrency`, `SExperience`, `EnemyAffixDef`, `FlavorDef` | 21 | [x] | 2026-12-06 | |
| 4 | Entities, combat & waves | `EntityDef`, `EntityDebugContext`, `SEntityFactory`, `SCEntityFactory`, `SpawnInfo`, `CHealth`, `SHealth`, `CDeath`, `SDeath`, `CLifetime`, `SLifetime`, `CTags`, `CEntityName`, `CTime`, `SEntityTime`, `CPlaceable`, `STowerSpawner`, `TowerPlacementRequest`, `SGoal`, `SCWaves`, `SWaveSpawner` | 41 | [x] | 2026-12-06 | `SWaveSpawner` wave skipping already fixed (engine audit, 2026-12-06) |
| 5 | Movement, collision, pathing & animation | `CMovement`, `SMovement`, `SPhysics`, `CCollision`, `SCCollision`, `SCollisionHash`, `CollisionChannel`, `OverlapInfo`, `CTransform`, `SCopyTransform`, `FlowField`, `FlowGenerationCoords`, `SCFlowField`, `SFlowField`, `CAIController`, `SAIController`, `CAnimation`, `SAnimation`, `SMovementAnimation` | 36 | [x] | 2026-12-06 | |
| 6 | World, map generation, time & lighting | `SCWorld`, `SWorld`, `Tile`, `TileDef`, `BiomeDef`, `MapGenerator*`, `NoiseParams`, `TileSelectorComponent*`, `WorldRaycast`, `WorldSettings`, `SWorldTime`, `SCTime`, `SCLighting`, `SLighting` | 33 | [x] | 2026-12-06 | |
| 7 | Rendering & visual effects | `CRender`, `SRender*`, `*ShaderCPU`, `SInitView`, `SCRenderer`, `SCamera`, `SCCamera`, `SVisualEffects`, `FloatingTextInstance`, `SCFloatingText`, `SFloatingText`, plus `Run/Data/Shaders/*.hlsl` | 42 + 7 shaders | [x] | 2026-12-06 | |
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
- **Fixed (2026-12-07, follow-up):** `Framework/WASM/main.cpp`: `emscripten_set_main_loop(MainGameLoop)` called `g_app->Run()`, which loops until quit, so the browser hung on the first frame, and the shutdown after `emscripten_set_main_loop` never ran (it doesn't return). `Application` now has `RunFrame()` (one frame; `Run` loops it), `MainGameLoop` calls it once per browser frame and shuts the app down once it's quitting. Not built for WASM here.
- **Fixed (2026-12-07, follow-up):** `Game.cpp`: `m_threadCount = std::thread::hardware_concurrency()` could be 0; it now falls back to 4. The systems that use `hardware_concurrency() - 1` get -1, which means "don't split", so they were left as is.
- **Fixed (2026-12-06, follow-up):** `GameState::Enter/Exit` added and removed the TimeDilation command info per state, so with stacked states, exiting the top one removed it while the one below was still active. Decided (2026-12-06): the command is only for tower defense, so `TowerDefenseState` now registers and handles it (`GameState` no longer does).
- **Fixed (2026-12-07, follow-up):** `Application::m_gameClock` was unused and is gone. `Game::Quit` and the QuitEvent path both end at `Application::Quit`, so they were left as is.
- **Fixed (2026-12-07, follow-up):** `TowerDefenseState::Restart` destroyed every `CDeath` entity, not only enemies; it now destroys entities tagged Enemy (alive or corpses).
- **Fixed (2026-12-07, follow-up):** `SSaveLoad::SaveGame` wrote the `uint32_t` seed with `%i`; it now writes `%u` and `LoadGame` reads it with `StringToUInt`. Save/load is still a stub (no tiles or entities yet).
- **Fixed (2026-12-07, follow-up):** `StaticGameSettings::s_vulnerabilityExponent` is a `double`; its initializer is now `0.5` instead of `0.5f`.

**Engine:** nothing new.

### 8. Input, debug, audio & engine wrappers — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (`SmokeTest.ps1`, 10s, no crash). No tests added: none of this compiles without the game.

**Fixed:**
- `SCAudioSystem::m_bgmSoundID` had no initializer, and `SBackgroundMusic::PlayBGM` checks it on startup. With 0 or garbage it could "resume" some other sound instead of starting the music. It now starts as `UINT32_MAX` (`AudioSystem::s_invalidSoundID`).
- `SDebugOverlay` level line printed the `double` experience values with `%llu` (garbage numbers); now `%.0f`.
- `SDebugOverlay` info card title passed an `EntityID` struct to `%d`; now prints index and generation.
- `SDebugInput`: the Ctrl+K block was commented "Debug Enemy Spawning" but destroys every entity with health; comment fixed.

**Deferred / noted:**
- **Fixed (2026-12-07, follow-up):** `SDebugCommands::God` was registered with a "duration" arg it ignored; it's now registered with no args (it toggles).
- **Fixed (2026-12-07, follow-up):** `SDebugCommands::Spawn` rolled rarity with `g_rng` instead of the seeded `rng` it already fetched. It still only uses the base rare/magic chances, which is fine for a debug spawn.
- **Fixed (2026-12-07, follow-up):** `SDebugCommands::SetDebugPlacementEntity` silently ignored an unknown name; it now logs an error like `Spawn`.
- **Fixed (2026-12-07, follow-up):** `SDebugRender` drew the debug grid before calling `BeginCamera`, relying on the previous system's camera; it now binds the world camera first.
- **Fixed (2026-12-06, follow-up):** `SDebugOverlay` indexed `m_missionGenData[m_missionIndex]` without a bounds check; it now shows `(none)` when out of range.
- `SCAudioSystem::m_bgmVolume` defaults to 0, so music is silent unless the `volume` console command sets it. Left as is; it looks deliberate (set in an earlier refactor).

**Engine:** nothing new.

### 3. Attributes, run modifiers & economy — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (`SmokeTest.ps1`, 10s, no crash). No tests added: `AttributeSet` and the exp/level math depend on game names and defs, so they don't compile in EngineUnitTests as-is.

**Fixed:**
- `EnemyAffixDef::ApplyToEntity` assert message passed an `EntityID` struct to `%u`; now passes `GetIndex()`.
- `SExperience::Run` comment said it adds gold (copied from `SCurrency`); it grants exp.
- `RunData::ApplyPlayerIncome` loops `while (remaining <= 0)` adding `IncomeInterval`, so an interval of 0 or below (e.g. from a modifier) hung the game. `RecalculateModifiedAttributes` now calls a new `PostModifierApplied`, which clamps the interval to the new `StaticGameSettings::s_minIncomeInterval` (15s) after applying modifiers, and `ApplyPlayerIncome` `ASSERT_OR_DIE`s that it is positive.

**Deferred / noted:**
- **Fixed (2026-12-07, follow-up):** `RunData::GenerateModifierChoices` subtracted float weights from a roll in `[0, combinedWeight]`; rounding could leave the roll just above 0 after the last mod, leaving a choice empty. The last eligible mod now always takes the roll.
- **Fixed (2026-12-07, follow-up):** `RunData::InitAttributes` set `ModifierChoices` twice (0, then `s_baseModifierChoices`); the first, overwritten one is gone.
- **Fixed (2026-12-07, follow-up):** `RunData::m_modifierChoices` had no initializer; it's now `{}`.
- **Fixed (2026-12-06, follow-up):** `FlavorDef::LoadFromXML` dereferenced `RootElement()` without checking the file loaded; it now asserts with the path, like `EnemyAffixDef`.
- **Fixed (2026-12-06, follow-up):** `AttributeDef::GetAttributeDef(uint8_t)` had no bounds check; it now returns null when out of range. An unknown `displayType` still silently keeps the default.
- **Fixed (2026-12-06, follow-up):** `EnemyAffixDef::GetRandom` with a total weight of 0 asked for a random int in `[0, -1]`; it now returns null.
- **Fixed (2026-12-07, follow-up):** removed `m_forcedKey` and its `forcedKey` XML parse. Was: `FlavorUnlockRunModifierDef::m_forcedKey` is parsed but never used, and no XML sets it. It replaced `defaultKey` in 141b16a, the same commit that moved tower hotkeys to `RunData::m_towerPlacementKeyBindings` (by unlock order, so the wall gets T), so it's superseded.
- **Fixed (2026-12-07, follow-up):** `FlavorAbilityRunModifierDef` and `MetaRunModifierDef` descriptions ended "Max Level: %d" without a newline, unlike every other line. It was always the last line, so nothing ran on, but they now end with `\n` too.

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
- **Fixed (2026-12-07, follow-up):** `TileDef::GetTileDefID` returns `(TileID)-1` (255) for an unknown name, but `GetDefaultTile` compared the `uint8_t` to `-1`, so the check never fired and an unknown name died in a vague assert. It now compares against the cast value and asserts with the unknown name.
- **Corrected (2026-12-06):** this note said removed lights could stay lit. They can't: each dirty tile is recomputed from scratch as `max(innate, brightest neighbour - 1)` until nothing changes, and a region with no light source always loses its brightest tile, so it converges to the right values in the same frame. It can take many passes over a large area (count-to-infinity), which is a cost, not a bug. The unused `cameraBounds` (and the `SCCamera` read it needed) is gone (2026-12-07).
- **Checked (2026-12-07):** `SWorld::Run` no longer uses `g_ecs`; the remaining uses are in `Startup`/`Shutdown` and the static `GenerateMap` console command, which have no context.
- **Fixed (2026-12-07, follow-up):** `StaticWorldSettings::s_playableWorldWidth/Height` were set to the visible width/height; they now use the playable tile counts. Nothing reads them yet.
- **Fixed (2026-12-06, follow-up):** `TileDef`, `BiomeDef` and `MapGeneratorDef` `LoadFromXML` dereferenced `RootElement()` without checking the file loaded; they now assert with the path.
- **Fixed (2026-12-07, follow-up):** `Tile::operator==` compared the dirty flags too, so `SetTile` with the same tile but different dirty bits counted as a change and redid the lighting and verts. It now ignores the dirty flags.

**Engine:** nothing new.

### 5. Movement, collision, pathing & animation — 2026-12-06

**Verified:** Daley Debug x64 builds and smoke-runs into the tower defense state (`SmokeTest.ps1`, 15s, no crash). No tests added: none of this compiles without the game. Headers and the small component files were skimmed, not read line by line.

**Fixed:**
- `FlowField::GetInterpDistanceAtWorldPos` read all four neighbouring cells with `Grid::Get` (no bounds check) before checking `IsValidCoords`. At the world edge, where enemies spawn, coords like (-1, 0) read before the start of the array. It now checks each coord before reading. Results are unchanged, because invalid cells were already excluded after the read.

**Deferred / noted:**
- **Fixed after review (2026-12-06):** `CCollision::IsCollisionEnabled` returned `enabled || channel == NoCollision`, so a `NoCollision` entity counted as enabled even after `SetCollisionEnabled(false)`. Now `enabled && channel != NoCollision`. No entity def uses `NoCollision` today, so no visible change.
- **Fixed after review (2026-12-06):** `CalculateDistance_FMM` used `2 * cost - (dx - dy)^2`; the eikonal update is `2 * cost^2 - (dx - dy)^2`, which it now uses. Same when the cost is 1. `TileDefs.xml` gives solid tiles 255 (never in the flow field) and `oceanWater` 50, so it only matters if a non-1 tile is ever path. Corrected 2026-12-06: this note first said no tile had a cost.
- **Checked (2026-12-07):** `SMovement`, `SPhysics`, `SAIController`, `SMovementAnimation` and `SCollisionHash` set `m_systemSplittingNumJobs = hardware_concurrency() - 1`, which is -1 if that returns 0 (treated as "don't split", so OK). `SAnimation` guards it properly.
- **Fixed (2026-12-06, follow-up):** `SAIController` wiggle noise used real time, so wiggle speed ignored game speed and kept going while paused. It now uses game time (`SCTime::m_currentTimeSeconds`).
- **Fixed after review (2026-12-06):** `CAnimation` used the default copy, so a copy shared the sprite sheet ref and both released it, and ECS `Destroy` (`slot = CAnimation()`) overwrote the ID without releasing it, leaking a ref per dead entity. A copy now starts with no sprite sheet (`SAnimation` loads its own), and assignment releases the old ref first. Since sheets can now unload when no entity uses them (e.g. between projectiles), `SAnimation` also holds one ref per sheet for the whole state (`SCAssetManager::m_residentSpriteSheets`, released in `SAnimation::Shutdown`).
- **Fixed (2026-12-07, follow-up):** `ValidateEnemyBuckets` had a no-op `ASSERT_OR_DIE(true, ...)`; it now asserts the real invariant (a bucket starts at the first enemy on that tile or a later one). Nothing calls `ValidateEnemyBuckets` today.

**Engine (fixed 2026-12-07, debug coord asserts in `Grid`/`FastGrid`):** `Grid<T>::Get` and `GetIndexForCoords` had no bounds checking, not even an assert in debug; worth a debug-only assert (also noted in `Engine/BugAudit.md`).

### 4. Entities, combat & waves — 2026-12-06

**Verified:** Daley Debug x64 builds; `SmokeTest.ps1` into the tower defense state passed 4 of 5 runs (12–15s each). The other run crashed about 2s after launch; see the first Deferred item. The smoke run doesn't sell towers or restart, so the removal fix is verified by reading only. No tests added: none of this compiles without the game. `EntityDef.cpp`, `CLifetime`, `CEntityName`, `CPlaceable`, `SpawnInfo` and the headers were skimmed.

**Fixed:**
- `STowerSpawner::ProcessTowerRemovalRequest` applied the sell limit and counted `SellsUsed` for every removal. `TowerDefenseState::Restart` queues a non-sell removal for every tower, so after 5 removals the rest stayed on the map, and the restarted mission began with `SellsUsed` at the limit, so the player couldn't sell. The limit and the counter now apply only when `m_isSell`.
- `ProcessTowerRemovalRequest` read the tower's `CTransform`/`CPlaceable` before checking the entity was valid; the check now comes first.
- `AddFlavorToTower` called `Initialize` on the new ability before asserting it wasn't null, and passed the `EntityID` struct to `%u` in 5 asserts (now `GetIndex()`).
- `CTags::RemoveTag` moved the last tag into the freed slot but left a stale copy past `m_tagCount`. `CTags::GetFlavorDefs` walked the whole `m_tags` array, stale slots included, writing into a 3-element array with no bounds check. `RemoveTag` now clears the old slot, `GetFlavorDefs` only reads the first `m_tagCount` tags and stops when the array is full, and `GetFlavorTint` clamps its flavor count to the size of its `flavorTints` array.

**Deferred / noted:**
- **Marked fixed (2026-12-07), reopen if it happens again:** **Intermittent startup crash (1 of 5 smoke runs):** exception `0x0000087A`, raised in KERNELBASE about 2s after launch, right after Enter (entering tower defense). `0x87A` comes from the DXGI debug layer, not game code, and these fixes don't touch rendering. Not reproduced in 4 retries. Worth investigating with a debugger attached; WER saved a dump. **Update (2026-12-07):** not reproduced in 8 more smoke runs, and no Daley crash reports since 12/06 20:10. The WER archive has this one `0x87A` (12/06 19:19) plus six access violations in game code (12/06 19:33–20:10), all from builds that have since been replaced, so their offsets can't be symbolized. The engine doesn't set break-on-severity on the DXGI info queue. Still open; to catch it, run under the VS debugger with first-chance exceptions on, or keep the next dump with its matching exe and PDB.
- **Decided, keep as is (2026-12-06):** endless mode sets `m_entityMultiplierIncreasePerWave = s_endlessEntityMultiplierIncreasePerWave` (1.1), and `GenerateWaves` adds it to the enemy-count multiplier each wave, so wave N has `1 + 1.1N` times the enemies, not the 10% per wave its comment says. The fast ramp is intended.
- **Fixed (2026-12-06, follow-up):** Endless mode's first three waves picked enemies with `*g_rng` instead of the seeded RNG, so the same seed gave different waves; they now use an RNG seeded with the run seed. Boss waves are skipped if there are no boss defs, instead of indexing an empty list.
- **Fixed after review (2026-12-06):** `SWaveSpawner::Run` added `s_baseMagicEnemyChance`/`s_baseRareEnemyChance` on top of the stream's chance, which in endless mode already starts at the base, so the base was counted twice. The stream chance is now the whole chance; `LevelWaveGenModifiers` defaults (Journey) went from 0.1/0.01 to 0.15/0.02 so Journey keeps its wave-0 chances (later waves scale up very slightly more).
- **Checked (2026-12-07):** `SWaveSpawner::StartWave` builds `Timer(overTime / numEntities)`, so a 0-second stream gives a 0-duration timer. `Timer::UpdateAndCount` already handles that (one spawn per update), and `m_numEntities` is clamped to at least 1, so there's no divide by zero.
- **Fixed (2026-12-07, follow-up):** the console now registers `seed` as a UInt, and `mode` defaults to the current run's mode instead of Journey. Was: `SWaveSpawner::GenerateWaves` (event): the console registration doesn't list `mode` (a `GameMode` enum the console can't parse), and registers `seed` as an int while the handler reads a `uint32_t`, so from the console it's always Journey and probably seed 0. In Journey mode it also looks up and asserts a map gen def it never uses. Debug-only; `TowerDefenseState` passes all of these correctly.
- **Fixed after review (2026-12-06):** `ProcessTowerPlacementRequest` left tiles solid and occupied if `SpawnEntity` failed after `OccupyTilesInWorld`. It now saves the tiles first and puts them back on failure.
- **Fixed (2026-12-06, follow-up):** `AddFlavorToTower` (swirl path) used `CAnimation` without a null check.
- **Fixed (2026-12-07, follow-up):** `SDeath` indexed `CAnimation`/`CCollision` storage for entities it didn't iterate on; it now looks them up and skips them if missing.
- **Fixed after review (2026-12-06):** `SGoal` damaged the player for corpses in the goal. It now skips enemies whose health reached zero.
- **Fixed (2026-12-07, follow-up):** `CHealth::SetImmunityDuration` set `m_immunityDurationLeft`, but nothing counted it down, so an immune enemy would stay untargetable forever. `SHealth` now counts it down in game time. Nothing calls `SetImmunityDuration` yet, so there's no change in play today.

**Engine:** nothing new. The `0x87A` crash may turn out to be a renderer issue.

### 2. Abilities — 2026-12-06

**Verified:** Daley Debug x64 builds; `SmokeTest.ps1` into the tower defense state ran 20s with no crash and no errors in `Run/Logs/DevConsoleLog.txt`. The smoke run doesn't build towers, so the projectile and chain fixes are verified by reading only. No tests added: none of this compiles without the game. `AbilityBuff`, the `*AbilityDef` XML loaders and the headers were skimmed.

**Fixed:**
- `SProjectile` applied the main-target payload to `healthStorage[target]`/`timeStorage[target]` even when the target had died mid-flight (the projectile keeps flying to its last position). The stale `EntityID` indexes a dead slot, or a new entity that reused it, which then took the hit. The main payload now only applies if the target is still valid; splash and puddles at the impact point are unchanged.
- `AbilityChainComponent::GetMaxChains` adds the `ChainCount` attribute (+1 each from the Ube and Coffee flavors, plus run modifiers) on top of the def, with no upper bound. `ProjectileHitAbility` copies `1 + maxChains` targets into `CProjectile::m_targets`, which holds `1 + s_maxChainTargets` (11), so past 10 chains it wrote out of bounds. Now clamped to `[0, s_maxChainTargets]`.
- `CProjectile::AppendDebugString` passed the `EntityID` struct to `%d` (now `GetIndex()` with `%u`) and skipped the last target slot.
- Typos: `AoEHitAbility::Update` assert said `ProjectileHitAbility`; the chain chance debug line printed a percentage without `%`; the puddle debug header passed an unused `radius` arg; `PassiveAoEAbility.h` had `struct CAbility;;`.

**Deferred / noted:**
- **Fixed after review (2026-12-06):** `AbilityCritComponent::GetCritMultiplier` returned `1 + s_baseCritMultiplier (2) + bonuses`, so a base crit was 3x. Decided: base crit is 2x. `s_baseCritMultiplier` is now 1 (a bonus on top of 1x), and the debug string shows the full multiplier (`1 + base + critMulti`).
- **Fixed after review (2026-12-06):** `SPuddle` damaged every enemy in any path tile the puddle's circle touched, without checking distance to the radius. It now skips invalid entities and only hits enemies whose collision disc overlaps the puddle (`DoDiscsOverlap2D`), like AoE hit and aura.
- **Decided, keep as is (2026-12-07):** `LaserAbility::RollDamageAndEffects` gates splash on `Splash || Puddle`. Lasers have no puddles, so the Puddle flag also turns on their splash; this is intended. The variable is now `canSplashOrPuddle`, with a comment.
- **Fixed after review (2026-12-07):** `AuraAbility::Update` used the raw def radius (`m_radius`), while `Render` and the debug circle use `GetMaxRange(ability)`, which includes range/AoE multipliers. The effect now uses `GetMaxRange(ability)` too, so it matches the circle; the unused `m_radius` is gone.
- **Fixed after review (2026-12-06):** `AbilityAoETargetingComponent::FindTargets` and `SPuddle` didn't `IsValid`-check entities from the collision hash; both do now, like the precision targeting, projectile splash and aura paths.
- **Fixed (2026-12-07, follow-up):** `AdjacentHitAbility::DeepCopy` built a fresh copy from the def instead of `*copy = *this` like the others; it now copies its state too.
- **Checked (2026-12-07):** `CAbility::RebuildAttributes` clears `m_attributes` but not `m_globalFlags`. That's correct: global flags come from flavors (`AddFlavorToTower`), not run modifiers, so they must survive a rebuild.
- **Fixed (2026-12-06, follow-up):** `AbilityDef::GetAbilityDef(uint8_t)` had no bounds check; it now returns null when out of range.
- **Checked (2026-12-07):** `AbilityRenderComponentDef` defaults every render depth to `s_defaultPuddleRenderDepth`. The only `<Render>` elements without a depth are puddles, so the default is right.

**Engine:** nothing new.

### 7. Rendering & visual effects — 2026-12-06

**Verified:** Daley Debug x64 builds; `SmokeTest.ps1` into the tower defense state ran 12s with no crash, and `Run/Logs/DevConsoleLog.txt` shows all 7 shaders loaded with no errors or D3D messages. The shutdown fixes are verified by reading only. No tests added: none of this compiles without the game. The HLSL bodies were read for the swirl, sprite and health bar shaders; the others' cbuffers and input layouts were checked against their `*ShaderCPU` structs.

**Fixed:**
- `SRenderModSelection::Startup` made its own `m_hudUntexturedVBO`/`m_hudTextVBO`, overwriting the IDs `SRenderHUD` had just made, so the HUD's first pair leaked and both systems released the same pair on shutdown. It now just uses the HUD's buffers (`SCRenderer` already says SRenderHUD owns them).
- `SRenderEntities::Shutdown` released every sprite sheet in `m_instancesPerSpriteSheet`, but it never loads them: `CAnimation` holds those refs, and `SVisualEffects` holds and releases the status-effects sheet, which was released twice. It now only releases its instance buffers.
- `SRenderHUD` passed `m_waves.size()` (`size_t`) to `%i`; now cast to `int`.
- `SwirlInstance` left `m_numSwirls`, `m_swirlRotation` and unused `m_flavorIndices` uninitialized for 1-flavor towers, so garbage went to the GPU (harmless today, because `% numFlavors` is always 0). They now default to 1, 0 and zeros.
- Typos: `SwirlShader.xml` was named `SpriteShader` (only used in log and error messages); asserts in `SRenderSwirls` and `SVisualEffects` said `SRenderEntities::Run`; a `SRenderUI` assert named the wrong function; "Orange" comments for a yellow tint; `TOOD` ×4 in `SRenderHUD`; `FlavorConstants` comment said 384 bytes (it's 512); `HealthBarShader.hlsl` called `float4` cbuffer fields 8 bytes (they're 16).

**Deferred / noted:**
- **Fixed after review (2026-12-06):** `SVisualEffects` set `m_outlineTint = Purple` when vulnerability saturation was over 0.05 and never set it back, so the enemy stayed purple after vulnerability wore off, and its rare/magic outline was lost for good. `CRender` now keeps `m_baseOutlineTint` (set at spawn with the outline), and the outline goes back to it once vulnerability drops to 0.05 or below.
- **Fixed (2026-12-06, follow-up):** `SRenderModSelection::Run` called `LoadSynchronous` for each card's sprite sheets every frame, adding a ref each time that was never released. It now loads each sheet once into `SCRenderer::m_modSelectionSpriteSheets` and releases them on shutdown. It also made and released 2 vertex buffers per card per frame; it now makes them once in `Startup` (2026-12-07).
- **Fixed (2026-12-06, follow-up):** `FlavorConstants` holds 32 tints, and `SRenderSwirls::Startup` wrote one per `FlavorDef` with no bound check; it now asserts if there are more flavors than tints.
- **Fixed (2026-12-06, follow-up):** The swirl shader does `% numFlavors`: 0 flavors was a divide by zero, and more than 3 read the padding byte. The shader now leaves the sprite untinted with 0 flavors or swirls, and `SRenderSwirls` clamps the flavor count to `s_absoluteSwirlLimit`.
- **Checked (2026-12-07):** `CRender` sets `m_renderRadius = 0.5 * scale`, so an entity with no `scale` would get radius 0.25. Every `<Render>` in `EntityDefs.xml` sets `scale`, so this never happens today.
- **Fixed (2026-12-07, follow-up):** `SRenderHealthBars` counted an icon twice when a tag and a live state set the same bit (e.g. Protected); it now counts the set bits in the mask.
- **Fixed (2026-12-06, follow-up):** `SRenderUI::RenderSwirlPreview` used the tower's `CPlaceable` without a null check.
- **Fixed (2026-12-07, follow-up):** `SRenderPopupOverlay` built its full-screen quad once at startup, and the UI camera was only sized once, so a window resize (e.g. `SetWindowMode`) left both wrong. `SCamera::Run` now sets the UI camera bounds from the render resolution every frame, and the overlay rebuilds its quad when it draws. The world camera now also follows the window aspect, keeping its height unless the new width would show more than the world. Both skip frames where the window is minimized (0 resolution).
- `SInitView`: `hardware_concurrency() - 1` is -1 if the call returns 0, which means "don't split". **Fixed (2026-12-07, follow-up):** the unused `cameraBounds` in `PreRun` and the unused `boolsize` in `WorldShaderCPU.h` are gone.

**Engine:** nothing new.

### Follow-up: profiling — 2026-12-07

**Fixed:**
- A VS diagnostics session (Release, Memory + CPU + GPU) showed 77% of all heap allocations came from `AbilityPrecisionTargetingComponent::FindTargets`: about 240k allocations a second. It called `SCCollision::ForEachEnemyInTile` once per tile in range, per tower, per frame, and `ForEachEnemyInTile` took a `std::function`; the lambda's captures were too big for its small-buffer storage, so every call heap-allocated. `SCWorld::ForEachPlayableTileOverlappingAABB` and the circle/path helpers built on it did the same (about 20% more). `ForEachEnemyInTile` and the per-frame `SCWorld` iterators (AABB, region, circle, tag-query circle, path circle, path ring, capsule) are now templates in their headers that take the callable directly, so they no longer allocate and can inline. The startup-only iterators still take `std::function`.
- The session itself ran slowly because the Memory tool logs every allocation with a stack walk; profile CPU/GPU separately from memory.
- A memory-only session during `StressTest chocolate` showed 19.8 GB allocated in 22s, 93% of it from `STowerSpawner::CanPlaceTower` copying the whole tile grid and the enemy-count grid (256 KB each) into a scratch `SCWorld` for every placement request. It now checks the placement region and `WillChangePath` (an existing, unused helper) on the real world; only if a path tile would become solid does it write the occupied tiles straight into `m_tiles`, run the flow-field check (`CheckPathsWithTowerPlaced`), and put the original tiles back. Verified with a temporary side-by-side check over 73,000 stress-test placements: no differences from the old result (Success, Blocked, OffVisibleMap and 449 BlocksPath), and the world's tiles unchanged afterwards. The check still builds a new `FlowField` (~830 KB) when a path tile would change.
- The same session showed `SLighting::Run` making ~261k allocations: `SCLighting::m_dirtyLightingTiles` was an `std::unordered_set<IntVec2>`, which allocates a node per insert, and the loop re-fetched `begin()` after every erase. It's now `m_dirtyLightingQueue`, a `std::vector<int>` of tile indices processed first in, first out, cleared after each run but keeping its capacity. A tile's `Lighting_Dirty` flag now marks it as queued, so it's never added twice. The order doesn't change the result: lighting settles to the one state where every tile is max(its own light, brightest neighbor − 1). Verified with a temporary side-by-side run of the old code on a copy of the tiles, comparing every tile's lighting after each run: no differences on the initial lighting, after `StressTest chocolate` (darkening) or after `Restart` removed the towers (brightening). Measured in Release on the same three updates, the queue processes 3–8% more tiles than the set (137,770 vs 128,041; 131,304 vs 124,340; 78,865 vs 76,068) but runs 5–7× faster (2.0 vs 14.0 ms, 1.8 vs 10.9 ms, 1.0 vs 7.2 ms).
- **Engine:** the same session's biggest steady per-frame allocator was `SplitSystem` (`Engine/Code/Engine/ECS/SystemScheduler.cpp`): ~240k allocations in 22s, from a `new SplitSystemJob` per worker for every split system call plus a fresh `std::vector<JobID>` of receipts. It now keeps a per-thread `std::vector<SplitSystemJob>` and receipt list that are cleared and reused, with the jobs marked `SetDeleteAfterCompletion(false)` so the job system never deletes them. This is safe because `CompleteJobs` only helps with those jobs and they've all finished before `SplitSystem` returns, and a split job only calls the system's `Run`, so `SplitSystem` never re-enters on the same thread. Also noted in `Engine/BugAudit.md`.
