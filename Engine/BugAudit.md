# Engine Bug Audit

Pass over each major system in `Engine/Code/Engine/` looking for bugs and typos.
Scope: bug fixes and typo fixes only, no major refactors.

Status: `[ ]` not started · `[~]` in progress · `[x]` cleared

| # | System | Folder | Files | Status | Date cleared | Notes |
|---|--------|--------|------:|:------:|--------------|-------|
| 1 | Assets / AssetManager | `Assets/` | 25 | [x] | 2026-12-03 | 18 fixes; 35 AssetManager unit tests, all passing |
| 2 | Audio | `Audio/` | 6 | [x] | 2026-12-03 | 4 fixes; builds; not runtime-tested |
| 3 | Core (Name/NameTable, etc.) | `Core/` | 23 | [ ] | | |
| 4 | DataStructures | `DataStructures/` | 4 | [ ] | | |
| 5 | Debug | `Debug/` | 19 | [ ] | | |
| 6 | ECS | `ECS/` | 18 | [ ] | | |
| 7 | Events | `Events/` | 9 | [ ] | | |
| 8 | Input | `Input/` | 6 | [ ] | | |
| 9 | Math | `Math/` | 27 | [ ] | | |
| 10 | Multithreading | `Multithreading/` | 12 | [ ] | | |
| 11 | Performance | `Performance/` | 4 | [ ] | | |
| 12 | Renderer | `Renderer/` | 51 | [ ] | | |
| 13 | Time | `Time/` | 8 | [ ] | | |
| 14 | Window | `Window/` | 6 | [ ] | | |

## Log

<!-- One entry per system pass: what was fixed, anything deferred (e.g. needs a refactor). -->

### 1. Assets — 2026-12-03

Verified: Daley solution (Debug x64) builds and links. Not tested in a running game.

Tests: `EngineUnitTests/Code/Game/Tests/Assets/TestAssetManager.cpp`, 35 tests using fake asset types whose loaders can be held mid-load. They cover loads racing each other, release/reload mid-flight, dependencies, failures, no-job-system fallback, shutdown with pending work, and a seeded random stress test checked against a ref-count model. Every test has a leak check and a hang watchdog. Run with `EngineUnitTests.exe --gtest_filter=AssetManagerTest.*`. All 35 pass (stable over 5 runs).

**Fixed**
- `AssetManager::AsyncReload<T>` always returned `false`, and asserted on the type before checking the asset was found (an unknown ID crashed instead of returning false).
- `AssetManager::AsyncReloadInternal` returned `true` (converted to AssetID 1) instead of the asset ID.
- Ref count doubled when there's no job system: `AsyncLoad` and `AsyncReloadInternal` fall back to `LoadSynchronousInternal`, which also added a ref. The ref is now only added in the public `LoadSynchronous`/`AsyncLoad`.
- `AsyncLoad` added a ref-count entry for `AssetID::Invalid` when loading failed.
- `ChangeRefCount` with a negative delta could wrap the unsigned count to `UINT32_MAX` (an extra `Release`), so the asset never unloaded. Now clamps at 0.
- `LoadSynchronousInternal` leaked the asset when `CompleteSyncLoad` failed, and on failure after cancelling a future it left a stale ID that was neither loaded nor future.
- `ReloadAsset` dev console command crashed (assert) when the named asset wasn't loaded. Now logs an error.
- `ReloadAllAssets` passed `size_t` to `%i`.
- `AsyncLoadAssetJob::GetCompletionDependency` dereferenced a null asset when the load failed or was skipped during shutdown.
- `AsyncLoadAssetJob` checked `g_assetManager` for null only after already using it.
- `GridSpriteSheet::ReleaseResources` released the texture owned by the shared `TextureAsset` directly, which deleted it for every other sheet using the same texture.
- `GridSpriteSheet::Load` appended `.xml` to a copy that was never used, so extensionless names never loaded.
- `Font::Load` leaked the font on XML failure, wrote out of bounds for glyph IDs ≥ 256 (kerning too), crashed on fonts with no `<kernings>` block, and crashed if `count` was larger than the actual element count.
- `TextureAsset::GetImageAssetID` returned the texture's own ID instead of the image's.
- (Found by tests) `TryCancelAsyncLoad` cancelled the job but left the entry in `m_futureAssets`. Nothing ever completed it, and a later `Release`/`LoadSynchronous`/`Shutdown` on that ID called a blocking `CompleteJob` on a job that no longer existed, which spun forever. A successful cancel now removes the future and its ID, like `Release` does. Refs callers still hold become no-ops (`Get` returns nullptr, `Release` does nothing).
- (Found by tests) The sync load path called `CompleteSyncLoad` before setting the asset's `m_name`, unlike the async path. Assets that use their name while completing (e.g. to load a dependency) got an empty name.
- `SpriteAnimation::Update` divided by zero for single-frame anims when the speed multiplier is 0 (made `m_t` NaN).
- Typos: `oneOverLightHeight`, `dimxY`, `defintion`, `representes`, wrong class names in assert messages (`SpriteAnimationGroup`, `SpriteAnimationDef::Init`), signed/unsigned compare in `IsFinished`.

**Deferred / noted**
- `ShaderAsset::GetImageAssetID` is a copy-paste leftover (shaders have no image) and is unused. Left in place.
- Asset maps (`m_loadedAssets`, `m_futureAssets`, `m_refCounts`) have no locking. Fine as long as the AssetManager is only used from the main thread, which seems to be the intent.
- A failed async load is fatal (`ASSERT_OR_DIE` in `AsyncLoadAssetJob::Complete`), while a failed sync load returns Invalid. These are inconsistent.
- `GridSpriteSheet::Load` and `ShaderAsset::Load` split the path on `.`, so relative paths like `../Data/x.xml` are rejected.
- `Image::Load` only accepts 3- or 4-channel images (grayscale asserts).
- `TextureAsset::CompleteAsyncLoad` and `Font::CompleteAsyncLoad` use `g_renderer` without a null check.
- Iterator invalidation risk: `BeginFrame` iterates `m_futureAssets` while a job's `Complete()` can start a dependency load that inserts into the same map. A rehash invalidates the iterator in standard C++. It happens to be safe with MSVC's `unordered_map`.

**Found while here, belongs to other systems**
- Multithreading: `JobSystem::TryCancelLoadingJobs` and `TryCancelJob` erase jobs without deleting them (leak), unlike `TryCancelLoadingJob`.
- Multithreading: `JobSystem::PostJobs` does `resize(n)` and then `emplace_back`, so it returns n invalid IDs followed by the n real ones.
- Multithreading: `CompleteJob(id, true)` spins forever if the job ID doesn't exist anywhere (root cause of the `TryCancelAsyncLoad` hang, which is fixed on the AssetManager side).
- Core: `NameTable::Startup()` is declared but never defined.
- Renderer (fixed, needed for the test build): `ConstantBuffer.cpp` didn't include `GPUBuffer.h`, and `RendererUtils.cpp` used `UNUSED` without including `EngineCommon.h`. Both only broke builds without `RENDERER_D3D11`.
- Events: the existing test `EventSystemTests.MultipleSubscribers` crashes the test process.

**Unit test project repairs** (it hadn't built in a while)
- `EngineUnitTests.vcxproj`: toolset v143 → v145 (what the Engine uses), C++17, and force-enabled the googletest NuGet package (it switches itself off above v143).
- Stale tests updated for API renames: Noise namespace, `Name::Invalid`, `GetInvalidNameString()`, removed `GetDebugString`, `SplitStringOnDelimiter` spelling, `NamedProperties.h` moved to Core, `DoesDiscOverlapAABB`.
- Test `NameTable` setup helpers are now no-ops, since `NameTable` is a lazily created singleton whose `Shutdown()` deletes itself.

### 2. Audio — 2026-12-03

Verified: Daley solution (Debug x64, audio enabled) builds with no warnings. No unit tests cover Audio, and this was not tested in a running game.

**Fixed**
- `MiniAudioSystem::PlaySoundFromFile` inserted the sound into the map before loading the file, and left it there when the load failed (missing or bad file). The next `EndFrame` called `ma_sound_at_end` on an uninitialized `ma_sound`, and `Shutdown` called `ma_sound_uninit` on it. Reachable from the dev console's open sound with a bad path. Failed entries are now removed.
- `TogglePaused` returned `true` ("playing") after successfully pausing. Now returns whether the sound is playing, like `ResumeSound`. No callers use the return value.
- `AudioSystem.h` used `uint32_t` without including `<cstdint>`.
- Stray `;` after the `AudioUtils` namespace.

**Deferred / noted**
- Every `MiniAudioSystem` function dereferences `m_miniAudioImpl` without a null check, so calling anything before `Startup` (or after `Shutdown`, or if `ma_engine_init` fails with asserts disabled) crashes.
- `MiniAudioSound::m_cursor` is written on pause/resume/toggle but never read. Miniaudio keeps the position across stop/start on its own, so it's dead state.
- `IsSoundPaused` is just `!IsSoundPlaying`, so a sound that finished but hasn't been cleaned up yet by `EndFrame` reports as paused.
- `RequestSoundID` never skips `s_invalidSoundID`, so after ~4 billion sounds an ID would collide with the invalid ID.
- Game side (Daley and Louganis `SBackgroundMusic::PlayBGM`): checks `IsSoundPlaying`, which is false for a paused track, so it starts a second copy of the music while the paused one stays loaded.
