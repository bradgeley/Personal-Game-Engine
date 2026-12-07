# Engine Bug Audit

Pass over each major system in `Engine/Code/Engine/` looking for bugs and typos.
Scope: bug fixes and typo fixes only, no major refactors.

Status: `[ ]` not started · `[~]` in progress · `[x]` cleared

| # | System | Folder | Files | Status | Date cleared | Notes |
|---|--------|--------|------:|:------:|--------------|-------|
| 1 | Assets / AssetManager | `Assets/` | 25 | [x] | 2026-12-03 | 18 fixes; 35 AssetManager unit tests, all passing |
| 2 | Audio | `Audio/` | 6 | [x] | 2026-12-03 | 4 fixes; builds; not runtime-tested |
| 3 | Core (Name/NameTable, etc.) | `Core/` | 23 | [x] | 2026-12-03 | 9 fixes; 5 new FileUtils tests; Core tests pass |
| 4 | DataStructures | `DataStructures/` | 4 | [x] | 2026-12-03 | Job priority never worked (fixed); 6 new tests |
| 5 | Debug | `Debug/` | 19 | [x] | 2026-12-03 | 8 fixes incl. Escape never reaching games; builds; not runtime-tested |
| 6 | ECS | `ECS/` | 18 | [x] | 2026-12-03 | 9 fixes; 10 new tests (4 fail on old code) |
| 7 | Events | `Events/` | 9 | [x] | 2026-12-03 | 3 fixes; crashing test fixed; full suite now runs (329/330) |
| 8 | Input | `Input/` | 6 | [x] | 2026-12-04 | 3 fixes incl. typing latching keys down; builds; not runtime-tested |
| 9 | Math | `Math/` | 27 | [x] | 2026-12-04 | 10 fixes; 6 new tests; full suite 336/336 |
| 10 | Multithreading | `Multithreading/` | 12 | [x] | 2026-12-04 | 7 fixes; 6 new tests (all fail/hang on old code); 342/342 |
| 11 | Performance | `Performance/` | 4 | [x] | 2026-12-04 | 6 fixes incl. closing the perf window freed it mid-event; builds; not runtime-tested |
| 12 | Renderer | `Renderer/` | 51 | [x] | 2026-12-06 | Split in 3: 12a data/vertex utils/camera (4 fixes, 25 new tests); 12b buffers/resources incl. their `D3D11/` implementations (5 fixes, 10 new tests); 12c Renderer + `D3D11/D3D11Renderer` (6 fixes, no new tests: needs a device). 384/384. Game-space transform and depth settings fixed in follow-ups (3 more tests, 387/387) |
| 13 | Time | `Time/` | 8 | [x] | 2026-12-06 | 6 fixes incl. 2 `UpdateAndCount` crashes; 7 new tests (6 fail/crash on old code); 349/349 |
| 14 | Window | `Window/` | 6 | [x] | 2026-12-06 | 9 fixes incl. close button destroying the window early and stuck keys/buttons; builds; 349/349; not runtime-tested |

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
- **FIXED (deferred follow-up).** - Game side (Daley and Louganis `SBackgroundMusic::PlayBGM`): checks `IsSoundPlaying`, which is false for a paused track, so it starts a second copy of the music while the paused one stays loaded.

### 3. Core — 2026-12-03

Verified: Daley solution (Debug x64) builds. Unit tests for Name, StringUtils, BinaryUtils, NamedProperties, FileUtils and AssetManager all pass (84 tests). The clang/GCC branch of BinaryUtils was **not compiled**: there's no clang or Emscripten on this machine, so build the wasm target to confirm it.

Tests: added `EngineUnitTests/Code/Game/Tests/Core/TestFileUtils.cpp` (5 tests) for the `FileMakeDirsInPath` rewrite: extension, no extension, dots in directory names, backslashes, nothing to create.

**Fixed**
- `FileUtils::FileMakeDirsInPath` built the wrong directories. It split the path on `.`, so:
  - a path with no extension (e.g. Daley's `save` console command given `Save/save`) created the file name as a directory, and the write then failed;
  - a bare `save.txt` created `save/` and `save/txt/`;
  - a path with dots in a directory name (`../Data/x.txt`, `v1.2/file.txt`) split in the wrong places.
  It also used the throwing `create_directory` overload, which terminates the program on any filesystem error because the engine builds with exceptions off. Now uses `parent_path()` + `create_directories` with an `error_code`. The return value now means "created at least one directory" (it used to reflect only the last one).
- `BinaryUtils` clang/GCC path (used by the Emscripten/wasm build): the `__builtin_ctzll` result was assigned to the `found` bool and the index was never set, so `FirstSetBit` returned 0 or -1. `FirstUnsetBit` also scanned `mask` instead of `~mask`.
- `BinaryUtils::FirstSetBit`/`FirstUnsetBit(mask, firstValidIndex)`: shifting by the full bit width (`firstValidIndex >= 64`) is undefined behavior. On x64 the shift wraps to 0 and searches the whole mask. Now returns -1. Also added the missing `<cstddef>` include.
- `StringUtils::StringToUInt` used `atoi`, which overflows (undefined behavior) above `INT_MAX`. It now uses `strtoul`. The dev console uses it for `uint32_t` command args.
- `NamedProperties`: `#ifndef RTTI_ENABLED` was always false, because `EngineCommon.h` always defines it (as 0 or 1), so the non-RTTI fallback could never be used. Now `#if !RTTI_ENABLED`. No behavior change with RTTI on (the current setting).
- `SystemDialogue_YesNoCancel` showed a Yes/No box and returned a bool, so Cancel was impossible. It now shows Yes/No/Cancel and returns 1/0/-1 (documented in the header). No callers.
- `XmlUtils` Rgba8 parsing left channels uninitialized when a number failed to parse (e.g. `"abc,0,0"`). Unparseable channels now fall back to the default value.
- Removed `NameTable::Startup()`, which was declared but never defined.
- Typos: `delimeter` → `delimiter` (StringUtils params/comments), "separated by a commas", "byts", a stale `// Empty` comment in `EngineSubsystem::Shutdown`.

**Deferred / noted**
- `Engine.h` says Render runs in forward registration order, but `Engine::Render` and `Engine::EndFrame` both run in **reverse** order (and `Update` isn't listed). Either the comment or the code is wrong; you decide which order is intended.
- `ERROR_RECOVERABLE` calls `RecoverableWarning`, which doesn't exist anywhere, so the macro fails to compile if used. It's currently unused.
- `TagQuery` with `TagQueryOp::Any`: categories you don't set count as true, so an Any query is true unless all 4 categories are set. Nothing uses `Any` yet (Daley uses the default `All`).
- `StringUtils::StringF` formats into a fixed 1024-byte buffer and silently truncates longer messages (long asserts, dev console logs).
- `NamedProperties` matches types by `typeid(T).hash_code()`. Hash codes aren't guaranteed unique, and a collision would `static_cast` a property to the wrong type.
- `XmlUtils::FindAttribute` creates a `Name` for every attribute on the element it searches, so every attribute name gets added to the NameTable (and may take its write lock). It could compare with `CaseInsensitiveStringEquals` instead. This is performance only, but it's the same concern as the recent "Cut down number of Name objects" commits.
- `Name(const char*)` with `nullptr` crashes (`std::string(nullptr)`).
- `NameTable::Get()` dies after `~Engine` shuts the table down, so any `Name::ToString` in a static destructor or late shutdown log would fatal-error.
- XML `uint8_t` and Rgba8 values above 255 wrap around, while `StringToRgba8` clamps them. These are inconsistent.
- `CountStringsByDelimiter("")` returns 1.

### 4. DataStructures — 2026-12-03

Verified: Daley solution (Debug x64) builds. BitArray, ThreadSafeQueue, ThreadSafePrioQueue, NamedProperties, Core and AssetManager tests all pass (111 tests, 3 runs).

Tests: added `EngineUnitTests/Code/Game/Tests/DataStructures/TestThreadSafePrioQueue.cpp` (5 tests: priority order, random push order, erase keeps order, non-blocking pop on empty, Quit wakes a blocking pop) and `AssetManagerTest.AsyncLoad_QueuedLoadsRunInPriorityOrder`. I confirmed 4 of these fail with the old code and pass with the fix.

**Fixed**
- **`ThreadSafePrioQueue` ignored priority entirely.** It stores `T*` and called `std::push_heap`/`pop_heap`/`make_heap` without a comparator, so the heap compared the **pointer addresses**, not the objects. `Job::operator<` was never called, so `Job::SetPriority` (and `AsyncLoad`'s `priority` argument) had no effect: jobs came out in memory-address order. The heap now compares the pointed-to objects, with the lowest priority value first, matching the "Lower is better" comment on `Job::m_priority`. In practice almost every job uses the default priority, so ordering only changes where priorities differ.
- `ThreadSafePrioQueue.h` and `ThreadSafeQueue.h` used `std::mutex` without including `<mutex>`, and `ThreadSafeQueue.h` used `std::deque` with only `<queue>` included.
- `BitArray::CountSetBits` used `__popcnt`/`__popcnt64` without including `<intrin.h>`.
- Typo: `;;` in `BitArray.h`.

**Deferred / noted**
- `ThreadSafePrioQueue` isn't FIFO among equal priorities (heaps aren't stable). Jobs with the same priority come out in arbitrary order, as they did before.
- `BitArray` `Get`/`Set`/`Unset`/`Flip` don't bounds-check. A negative index or one past `t_size` writes outside the array (or into the trailing bits, which other functions assume are zero).
- `ThreadSafePrioQueue::erase` re-heapifies, so iterators after the erased one aren't meaningful. Callers (`JobSystem`) erase once and stop, which is fine.
- `ThreadSafePrioQueue.cpp` is an empty file.

### 5. Debug — 2026-12-03

Verified: Daley solution (Debug x64) builds with no warnings, and the existing 111 unit tests still pass. Nothing in Debug is unit tested, and none of these fixes were tried in a running game.

**Fixed**
- **Escape never reached the game.** `DevConsole::HandleKeyDown` consumed Escape (returned `true`) even when the console was closed. Daley and Louganis both register the DevConsole before the InputSystem, so it sees key-downs first and stops them, and `g_input->WasKeyJustPressed(KeyCode::Escape)` could never be true. That broke Daley's main menu, game over screen, mod selection cancel and `SInput` pause handling. Louganis only worked because it checks `WasKeyJustReleased`. Escape is now consumed only when it closes an open console.
- **Crash typing after Enter with a selection.** `DevConsoleInput::Enter` cleared the line but kept the selection start, so the next keypress erased a range past the end of the empty string. Enter now clears the selection.
- **Crash on a command of only spaces.** `OnCommandEnteredEvent` stripped empty fragments and then read `commandFragments[0]` from an empty vector.
- **Paste:** didn't replace the current selection, left the caret before the pasted text, and let newlines/tabs into the command. It now deletes the selection, moves the caret after the paste, and keeps only typeable characters (same range as `HandleChar`).
- **Selection highlight** was an inverted box when selecting to the left of where you started, so it drew backwards (or not at all with back-face culling). The edges are now ordered.
- **`DebugDrawMesh2D`** read past the end of the vertex array when the count wasn't a multiple of 3. A partial last triangle is now skipped.
- **`DevConsoleCommandInfo::ArgTypeToString`** had no `UInt` case, so `help` printed `name=` with no type for unsigned args.
- Typos: wrong comment in `DevConsoleCommandHistory::ArrowDown`, stray `;` after the `DevConsoleUtils` namespace.

**Deferred / noted**
- **FIXED (deferred follow-up).** - While the console is open, `HandleKeyUp` consumes every key-up. A key held when you open the console (e.g. W) never gets its release in the game, so it stays "held" until pressed again.
- **FIXED (deferred follow-up).** - Ctrl/Shift are only tracked while the console is open, so holding Ctrl *before* opening it doesn't count for Ctrl+V / Ctrl+Backspace.
- `GuessCommandInput` returns the *last* event whose name contains the input anywhere. With empty input that matches every event, so a random command shows as the grey hint and Tab fills it in. `GetTopInputGuesses` returns nothing for empty input, so the two disagree.
- `GetTopInputGuesses` gives every match the same score (`numInputChars`), so its sort does nothing and "best guess first" isn't true. It's also capped at 10 by `RenderInputGuessesToBox`, which ignores its `maxLines` argument (the console passes 50).
- **FIXED (deferred follow-up).** - `SaveCommandHistory` is an `ASSERT_OR_DIE`, so failing to write the history file (e.g. read-only folder) crashes the game on shutdown.
- `DevConsoleInput::CopyToClipboard` is empty (not implemented).
- `DevConsoleLog` grows without limit.
- Command history loaded from a file edited with Windows line endings keeps a trailing `\r` on each command.

### 6. ECS — 2026-12-03

Verified: Daley solution (Debug x64) builds. Unit tests pass (119 tests, 2 runs). Louganis and GalaxyBrain don't build, with or without these changes, so they couldn't be used to check this pass. Louganis's game code has 830 errors against the current engine (and its game project still targets the v143 toolset). GalaxyBrain is missing `Game/Framework/EngineBuildPreferences.h`.

Tests: added `EngineUnitTests/Code/Game/Tests/ECS/TestAdminSystem.cpp` (10 tests, including remove-by-bit for array/tag/map storage and for a type whose storage is registered after its bit). Four of them fail on the old code: map remove/re-add (both overloads), tag remove, and out-of-range `CreateEntityInPlace`. The array double-destroy and iterator overrun tests pass either way, because MSVC's standard library happens to tolerate that undefined behavior.

**Fixed**
- **`ArrayStorage` destroyed components twice.** `Destroy`/`Clear` called `~CType()` directly on array elements that stay alive. The next `Add` then assigned into a destroyed object, and deleting the storage at shutdown destroyed every one of those elements again. That's undefined behavior for any component with owning members (Daley has array components with `std::vector`s). It works today only because MSVC's vector/string destructors leave the object empty. They now reset the slot to `CType()`.
- **Removing a component left its data behind.** `RemoveComponent<T>` and `RemoveComponent(id, mask)` only cleared the composition bit. A removed tag still read `true` from `GetTagStorage<T>()[id]`, and a removed map component stayed in the map. Then, because `MapStorage::Add` used `emplace` (which does nothing when the key exists), re-adding it returned the **old** value instead of the new one. Remove now clears the stored data, and `MapStorage::Add` overwrites with `insert_or_assign`. `RemoveComponent(id, bit)` asserts that exactly one bit is set and finds the storage through a new bit-to-storage map (`m_componentStorageByBit`, filled at registration).
- **`GroupIter::Next` read one past the end of `m_entityComposition`** when iterating up to the last entity slot (it incremented and read before checking the bound).
- **`CreateEntityInPlace`** didn't bounds-check, so a negative or `>= MAX_ENTITIES` index wrote outside the entity arrays. It now returns `EntityID::Invalid`.
- **`SystemContext::IsComponentAccessValid(mask, ...)`** passed if *any* bit in the mask was allowed, instead of *all* of them. Today's callers only pass one bit, so this only matters for multi-component masks.
- **`SystemContext::GetComponentConstUnsafe`** was declared but never defined, so calling it failed to link.
- **System splitting with no job system:** `RunSystem` split systems whenever multithreading was enabled in the config, even if `g_jobSystem` was null, which would crash calling `PostJob`. It now requires a job system.
- **Unstable system order:** systems with equal local priority were sorted with `std::sort` every frame, so their relative order wasn't guaranteed and could change between frames. Now `std::stable_sort`, which keeps registration order.
- Comments: `EntityID` said generation was "top 8 bits / index bottom 24" (it's 14/18), and `m_entityGeneration` claimed to be 8-bit.

**Deferred / noted**
- `SystemContext::GetComponentUnsafe` returns a mutable `CType*` but only checks **read** access. Changing it to require write access could start asserting in existing game systems, so I left it alone.
- `SystemScheduler::RunSubgraph` (used by `AdminSystem::RunSystemSubgraph`) runs on a *copy* of the subgraph, so a time-stepped subgraph run that way never keeps its accumulated time. Nothing calls `RunSystemSubgraph` today.
- A subgraph with a time step has no cap on catch-up runs per frame, so a long frame can run it many times in a row (a "spiral of death").
- `SystemScheduler` has a member named `g_ecs` that hides the global `g_ecs`. It points at the same object, but the name is misleading.
- Iterating with an empty component list (`IterateAll<>()`) matches every slot up to the high watermark, including dead entities, because iteration doesn't check `m_entities`.
- `TryRunSubgraph` steps while accumulated time is `>` the time step (not `>=`), so accumulated time exactly equal to the step waits another frame.
- Found while here, belongs to Math: the existing test `Vec2.ClampLengthMin` fails (322 of 323 non-Events tests pass).

### 7. Events — 2026-12-03

Verified: Daley solution (Debug x64) builds. The **full** unit test suite now runs to the end for the first time: 329 of 330 pass (2 runs). The only failure is `Vec2.ClampLengthMin` (Math pass).

**The test crash:** `EventSystemTests.MultipleSubscribers` subscribed the *same* function to an event twice. `EventSystem::SubscribeFunction` deliberately treats that as a fatal error ("Double binding"), which exited the test process and skipped every test after it. The engine was right and the test was stale: it now subscribes two different functions.

Tests: added `EventSystemTests.UnsubscribeFunction_WithMethodOnSameEvent` and `EventSystemTests.EventDelegate_UnsubscribeFunction`.

**Fixed**
- **`EventDelegate` could never find or remove a function subscriber.** `UnsubscribeFunction` and `IsFunctionBound` look for subscribers with `DoesObjectMatch(nullptr)`, but `EventSubscriberFunction::DoesObjectMatch` always returned `false`. It now returns true for `nullptr` (a plain function has no object). Nothing subscribes plain functions to delegates today, so no current behavior changes.
- **`EventSystem` function lookups ran on method subscribers too.** `IsFunctionBound`/`SubscribeFunction`'s double-binding check and `UnsubscribeFunction` passed a function pointer to every subscriber's `DoesFunctionMatch`. A method subscriber read that address as a pointer to a member-function pointer, i.e. it read the function's machine code as data (undefined behavior, and in principle a false "double binding" fatal error). They now check `DoesObjectMatch(nullptr)` first, like `EventDelegate` does.
- **`EventDelegate` could be copied** even though it deletes its raw subscriber pointers in its destructor, so two copies would delete them twice. Copy construction and assignment are now deleted. Daley and the tests still build, so nothing was copying one.

**Deferred / noted**
- **FIXED (deferred follow-up).** - `EventDelegate::Broadcast` loops over `m_subs` directly. A callback that subscribes or unsubscribes on the same delegate invalidates the loop (and unsubscribing deletes the subscriber that's running). `EventSystem::FireEvent` avoids this with a shared_ptr snapshot; `EventDelegate` doesn't. Nothing does this today (the window/input delegates only change subscriptions in Startup/Shutdown).
- Method matching compares member-function pointers by reinterpreting one as the other's type. If the same object were subscribed through two different class types (e.g. as base and as derived), MSVC member pointers can be different sizes and the comparison would read the wrong bytes.
- `EventSystem` treats subscribing the same function or method twice as fatal, while `EventDelegate` silently allows duplicates. These are inconsistent.
- Unsubscribe in `EventDelegate` removes only the first match (and the comment says single binding is enforced), but nothing in `EventDelegate` enforces it.

### 8. Input — 2026-12-04

Verified: Daley solution (Debug x64) builds. Full unit test suite unchanged (329/330, only `Vec2.ClampLengthMin`). Nothing in Input is unit tested: the handlers are private and Startup needs a real window. None of this was tried in a running game.

**Fixed**
- **Typing latched unrelated keys down.** `InputSystem::HandleChar` called `m_keyStates[character].Press()`, but `m_keyStates` is indexed by virtual-key codes and the char event carries the *typed character* (`WM_CHAR`). There's no char-up to release it, so the key stayed held. Typing `p` (112) pressed **F1** (112), and `q`…`z` pressed F2…F11. `a`…`o` pressed numpad keys, `.` pressed Delete, and `(` `&` `%` `'` pressed the arrow keys. For example, `PerformanceDebugWindow` checks `WasKeyJustPressed(KeyCode::F1)`, so typing a lowercase `p` toggled it, and F1 then counted as held until really pressed and released. Key states now come only from key down/up. Digits and Space were unaffected, because their character equals their key code and key-down already handles them.
- **Mouse wheel:** `HandleMouseWheel` *assigned* each wheel message to `m_frameMouseWheelChange`, so with several wheel messages in one frame only the last counted. It now accumulates for the frame. The up/down events now use each message's own change rather than the running total.
- **`GetMouseViewportRelativePosition`** divided by zero when the window had no size (e.g. minimized), returning inf/NaN. It now returns zero.
- Removed `IsMouseTouchingTopEdgeOfWindow()`, which was declared but never defined.

**Deferred / noted**
- No handling for losing window focus: a key or mouse button held while alt-tabbing away never gets its release, so it stays down until pressed again. That belongs in the Window pass (`WM_KILLFOCUS` isn't handled).
- `HandleMouseButtonDown`/`Up` return `true` (consumed) even for an unknown button index, so later subscribers never see it.
- `m_timeOfLastMouseClick` is never used.
- `KeyCode` has F1–F11 but no F12.
- ~~Found while here, belongs to Performance: PerformanceDebugWindow compares a typed character to F1.~~ **Retracted in the Performance pass:** that handler (`HandleMainWindowKeyUp`) reads the key-up event's virtual-key code, not a typed character, so comparing it to `KeyCode::F1` is correct.

### 9. Math — 2026-12-04

Verified: Daley solution (Debug x64) builds. **The full unit test suite passes, 336/336** (2 runs), including the previously failing `Vec2.ClampLengthMin`.

Tests: added `MathUtils.Clamp_ReversedRange`, `MathUtils.RangeMapClamped_DescendingOutput`, `GeometryUtils.DoesCapsuleOverlapAABB_WideBox`, `GeometryUtils.ShortestDistanceBetweenSegments_SecondIsPoint`, `GeometryUtils.BounceDiscs_SamePosition_NoNaN`, `Vec2.ClampLength_ZeroVector_StaysZero`. All of these, plus the existing `Vec2.ClampLengthMin`, fail on the old code and pass with the fixes.

**Fixed**
- **`Vec2::ClampLengthMin` never lengthened anything** (the failing test). Inside `Vec2`, the unqualified `IsNearlyZero(length)` resolved to the **member** `Vec2::IsNearlyZero(epsilon)`, so it asked "is this vector within `length` of zero?". That's true for every vector shorter than the minimum, so the clamp was always skipped. Now `MathUtils::IsNearlyZero(length)`.
- **`MathUtils::Clamp` with a reversed range clamped to the wrong end.** It computed the real min/max but returned the original `rangeMin`/`rangeMax`, so `Clamp(-1, 10, 0)` returned 10. That broke `RangeMapClamped` with a descending output range: Daley's `AoEHitAbility` fades alpha with `RangeMapClamped(t, 0.5, 1, maxAlpha, 0)`, and if `t` went past 1 the alpha jumped back to `maxAlpha` instead of staying at 0. Normal-order ranges are unaffected.
- **`GetShortestDistanceSquaredBetweenLineSegments`**: when segment B was a single point, it measured to `aStart → bEnd` instead of `aStart → aEnd` (copy-paste typo).
- **`DoesCapsuleOverlapAABB` missed real overlaps with wide boxes.** Its early-out used `height * √2/2` as the box's bounding radius, which only equals the half-diagonal for a square box. Now uses the half-diagonal.
- **`BounceDiscsOffEachOther2D`** (both overloads) divided by the distance between centers with no zero check, so two discs at the same position got NaN positions/velocities. It now returns false, like `PushDiscsOutOfEachOther2D`.
- **`Vec2::ClampLength(min, max)`** divided a zero vector by its zero length (NaN) when `min > 0`. A zero vector is now left alone, matching `ClampLengthMin`.
- **`Noise::GetRawNoise1D_64`** was defined as a free function without `Noise::`, so the declared `Noise::GetRawNoise1D_64` had no definition and calling it failed to link.
- **Noise renormalize** in `GetFractalNoise1D/2D` and `GetPerlinNoise1D` divided by `maxAmplitude`, which is 0 with 0 octaves (NaN). `GetPerlinNoise2D` already guarded this, and now the rest do too.
- **`RandomNumberGenerator::CoinFlip`** used `<=` against a roll in [0, 1), so `CoinFlip(0.f)` could come up true. Now `<`.
- **`StatisticsUtils::GetAverage<T>`** summed in `T`, so averaging small integer types (`uint8_t`, `int16_t`) overflowed and wrapped. It now sums as `double`.
- **`FastGrid::Initialize`** now asserts that the width is `2^Pow2`. All the index math shifts/masks by `Pow2`, so any other width silently scrambled indices.

**Deferred / noted**
- `RandomNumberGenerator::GetRandomIntInRange` / `GetRandomFloatInRange` pass their arguments straight to `std::uniform_*_distribution`, which requires min ≤ max. Reversed arguments are undefined behavior (MSVC debug asserts).
- `RandomNumberGenerator::Rand()` ignores the seed (it reads `std::random_device`). The header documents it as non-deterministic and Daley uses it to pick a run seed, so it's intended, but the name doesn't say so.
- `MathUtils::QuadraticEquation` divides by `2a` with no check for `a == 0` (a linear equation). `SweepDiscVsPoint` hits this for a disc that isn't moving, which then fails its range check by accident (NaN comparisons are false).
- `SweepDiscVsPoint` takes the smaller root, so a disc that *starts* overlapping the point gets a negative t and reports no hit.
- `GeometryUtils::PushDiscOutOfAABB2D` returns true but doesn't move the disc when its center is inside the box (no direction to push).
- `Vec2::GetProjectedOnto` divides by the target's length squared with no zero check.
- `Grid`'s copy constructor is `explicit`, so `Grid<T> g = other;` and pass/return by value don't compile.

### 10. Multithreading — 2026-12-04

Verified: Daley solution (Debug x64) builds. Full unit test suite passes, 342/342 (3 runs).

Tests: added `EngineUnitTests/Code/Game/Tests/Multithreading/TestJobSystem.cpp` (6 tests, with a leak check on every test). On the old code, 4 fail and 2 hang (`CompleteJob_InvalidID_ReturnsImmediately` and `TryCancelLoadingJobs_CancelsAllQueuedAndDeletesThem`, killed after 10s).

**Fixed** (includes the JobSystem bugs logged during the Assets pass)
- **`PostJobs`** did `resize(n)` and then `emplace_back`, returning n invalid IDs followed by the n real ones. Now `reserve`.
- **Cancelled jobs leaked.** `TryCancelJob` and `TryCancelLoadingJobs` removed jobs from the queue without deleting them. `TryCancelLoadingJob` did delete, but ignored `GetDeleteAfterCompletion()`, so it would delete a job owned by a `JobGraph`. All three now delete exactly when the job system owns the job.
- **`TryCancelLoadingJobs` could skip jobs.** It kept iterating the priority queue after `erase`, which re-heapifies it. It now cancels each ID through `TryCancelLoadingJob`.
- **Cancelling loading jobs without a dedicated loading worker never worked.** `PostLoadingJob` puts them on the general queue in that case, but the cancel functions only searched the loading queue. They now cancel from the general queue.
- **`CompleteJob(JobID::Invalid, true)` spun forever.** `PostJob` returns `Invalid` when it refuses a job (shutting down), so `SplitSystem`'s `CompleteJobs` or `ExecuteJobGraph` could hang on that receipt. An invalid ID now counts as complete, as the header comment already promised ("complete or don't exist").
- **Job IDs came from `g_jobSystem`**, not the JobSystem doing the posting (`GetNextJobUniqueID` was static). Posting crashed when `g_jobSystem` was null and mixed counters with more than one JobSystem. It's now per instance, and skips the invalid ID if the counter ever wraps.
- **`JobGraph` sorted with `std::sort`**, so jobs with equal priority could swap order. Index order decides which of two conflicting jobs runs first. Now `std::stable_sort`.

**Deferred / noted**
- `CompleteJob(id, true)` still spins forever for a **valid** ID that no longer exists anywhere (e.g. a job that was cancelled). Fixing that needs the job system to track which IDs are outstanding, because in Release builds a running job isn't in any list. That's a bigger change. The AssetManager side of this was already fixed in the Assets pass.
- In-progress job tracking (`m_inProgressJobs`) only exists in `_DEBUG` builds.
- `TryDoSpecificJob(s)` only searches the general queue, so blocking on a loading job while the loading worker is busy just yields and waits (expected, but it can't help).
- `JobWorker::m_condVar` is never used.
- Job priority now actually works (fixed in the DataStructures pass), and `JobGraph` posts in priority order, but the general queue is still a heap, so equal-priority jobs come out in no particular order.

### 11. Performance — 2026-12-04

Verified: Daley solution (Debug x64) builds. Full unit test suite unchanged (342/342). Nothing in Performance is unit tested, and opening/closing the perf window wasn't tried in a running game.

Correction: the Input pass logged that the perf window compares a typed character to F1. That was wrong (retracted in the Input entry above). `HandleMainWindowKeyUp` reads the key-up event's virtual-key code, so `KeyCode::F1` is right there.

**Fixed**
- **Closing the perf window freed it while it was still handling its own event.** Escape in the perf window (`HandlePerfWindowKeyUp`) and its close button (`HandleWindowQuit`) called `CloseWindow()` from inside `m_window`'s own `m_keyUpEvent` / `m_quit` broadcast. That unsubscribed from the delegate being looped over, then deleted the Window that owns it, so the broadcast loop continued through freed memory. Both now set `m_wantsToClose`, and `Update` closes the window afterwards. Opening it again before then cancels the close.
- **Item timings were converted to `float`.** `GetItemFrameBounds` stored timestamps (seconds since startup) as floats, which can only resolve about 0.1 ms after half an hour of running and gets coarser after that. Sub-millisecond items in the graph snapped to a coarse grid in long sessions. It's now all `double`, and with nothing logged it returns 0 instead of `FLT_MAX`.
- **`Shutdown` with the window open** shut the window down directly instead of calling `CloseWindow()`, so it never unsubscribed from `g_input->m_keyUpEvent`.
- **Section IDs** came from a `static` counter but are used as indices into `m_perfSections` (`CountNumRowsBeforeSection`), so they stopped matching if the sections were ever recreated. Now the ID is the index.
- **The FPS display** divided by the frame's delta seconds, which is 0 on the first frame (inf).
- **`LogItem`** asserted `rowID < size` but not `>= 0`, so a `-1` row ID (from a timer created before the perf window existed) indexed out of bounds.

**Deferred / noted**
- An item with zero duration that's the only item logged makes the frame range zero, and `GetFractionWithin` divides by it (NaN position).
- `ScopedTimer` logs to the dev console from its destructor, so a timer on a worker thread logs from that thread (fine, the console queues lines thread-safely).
- `AddUntexturedVertsForSection`/`Row` and `AddTextVertsFor*` each recompute the same layout, so there's a lot of duplicated code, but it isn't a bug.

### 13. Time — 2026-12-06

Verified: Daley solution (Debug x64) builds. Full unit test suite passes (349/349). Of the 7 new tests, 6 fail or crash against the pre-fix code; `LoopingUpdateAndCountCountsMultipleLoops` is a plain regression test.

**Fixed**
- **Non-looping timers reported completion every update after finishing.** `Timer::Update(deltaSeconds)` returned true, and `UpdateAndCount` returned 1, on every call once the timer was done. The header says completion is reported once. `Update()` (clock-based) already guarded this; the delta versions now do too.
- **`UpdateAndCount` on a looping timer with zero duration crashed.** It divided by zero, cast infinity to `int`, then hit the "remaining seconds should be positive" assert. Daley allows a wave stream `time` of 0 (`Max(0, …)`), giving a 0-duration spawn timer. It now counts one completion per update, like `Update(deltaSeconds)`.
- **`UpdateAndCount` could also hit that assert from rounding.** An overshoot landing exactly on a multiple of the duration can divide to just under that multiple, leaving 0 remaining. It now adds one more loop instead of dying.
- **A looping timer that was `ForceComplete`d never fired again through `Update()`.** The clock-based `Update()` returned false whenever remaining time was 0, so the timer was stuck. That's the pattern Daley uses to fire the first wave immediately (it happens to use `UpdateAndCount`, so it wasn't hit).
- **`Clock::Update(deltaSeconds)`** set the clock's delta and updated its children but never advanced its own `m_currentTimeSeconds`.
- **`Clock` copy assignment** wasn't deleted (only the copy constructor was), so assigning one clock to another would share and double-delete `m_internalData`.
- Typos: `IndependentClock.h` had a copy-pasted "Only call on parent-most clocks" comment, the `Timer.h` usage example used `timer` instead of `m_timer`, and an existing Timer test's comments said 0.8s where the test (correctly) expects 0.04s.

**Deferred / noted**
- No cycle check when attaching clocks (existing todo): attaching a clock to itself or its own descendant recurses forever on update.
- `Clock::Update(deltaSeconds)` doesn't refresh the stored last-update time, so switching a clock from manual to automatic updates gives one huge delta. The code comment says this is intended.
- `Time::GetDisplayString` formats negative values as seconds and uses singular "year"/"day". Cosmetic.
- **FIXED (deferred follow-up).** - Found while here, belongs to Daley: `SWaveSpawner.cpp:75` uses `m_currentWaveIndex + waveIndex` while also incrementing `m_currentWaveIndex` in the same loop. If two or more waves start in one frame, it skips waves and can index past the end of `m_waves`.

### 14. Window — 2026-12-06

Verified: Daley solution (Debug x64) builds. Full unit test suite unchanged (349/349). Nothing here is unit tested (Win32 message handling, and the InputSystem handlers are private), and none of it was tried in a running game.

**Fixed**
- **The close button destroyed the window immediately.** `WM_CLOSE` broadcast `m_quit` and then fell through to `DefWindowProc`, which calls `DestroyWindow` straight away. Every app (and the perf window) handles `m_quit` by closing on its own schedule, so the rest of that frame rendered to a destroyed HWND. `WM_CLOSE` now returns 0 after the broadcast, and `Shutdown` destroys the window as before.
- **Focus was misread from `WM_ACTIVATE`.** It compared the whole `wParam` to `WA_INACTIVE`, but the high word is the minimized flag, so deactivating while minimized counted as gaining focus. Uses `LOWORD(wParam)` now.
- **Keys and mouse buttons stuck down after losing focus** (logged in the Input pass). A key held while alt-tabbing away never got its release. InputSystem now subscribes to `m_focusChanged` and releases every pressed key and mouse button when focus is lost.
- **Keys released while Alt was held stuck down.** With Alt held, Windows sends `WM_SYSKEYDOWN`/`WM_SYSKEYUP` instead of `WM_KEYDOWN`/`WM_KEYUP`, and those weren't handled. Pressing W, then Alt, then releasing W left W down. Both are now handled like the normal key messages (still passed to `DefWindowProc`, so Alt+F4 works). Alt itself now registers as a key.
- **Mouse buttons released outside the window stuck down.** Without mouse capture, releasing a button after dragging off the window sent no button-up. The window now captures the mouse while any button is held.
- **Leaving fullscreen never left exclusive fullscreen.** `WindowModeChanged` checked `IsFullscreen()` (the new mode) before turning fullscreen off, so switching *to* fullscreen turned it off (a no-op), and switching *from* fullscreen to windowed/borderless never did. It now checks `previousMode`.
- **`Win32Window` shadowed `m_windowHandle` and `m_displayContext`** with its own copies, so the base `Window` members were never set. Removed the duplicates. Also removed `Win32Window::GetCurrentWindowMode()`, which was declared but never defined.
- **`m_takeFocusWhenCreated = false` still activated the window**: both branches called `ShowWindow(SW_SHOW)`. The false branch now uses `SW_SHOWNOACTIVATE`.
- Smaller: `GetMouseClientRelativePosition` divided by a zero client size while minimized; `MakeChildOf` didn't check that the parent is a `Win32Window`; `Shutdown` left `m_renderTargetID` set after releasing it.

**Deferred / noted**
- Mouse wheel deltas are divided by 120 as ints, so high-resolution wheels and touchpads (deltas under 120 per message) never scroll. Fixing it means carrying the remainder or making the wheel value fractional, which changes the input API.
- `RefreshWindowSize` has no callers. It computes an adjusted rect and never uses it, ORs two results together before asserting (so it passes if either succeeded), passes ex-style 0 to `AdjustWindowRectEx`, and moves the window to (0, 0).
- In windowed mode `CreateWindowEx` is given the desired resolution as the outer window size, so the client area comes out smaller by the border. `WindowModeChanged` does adjust for this.
- `WindowModeChanged` updates `GWL_STYLE` but not `GWL_EXSTYLE` (`WS_EX_APPWINDOW`).
- `MakeWindow` calls `RegisterClassEx` with the same class name for every window; it fails harmlessly after the first.
- `SetWindowMode` silently ignores an unknown mode string.

### 12a. Renderer: data, vertex utils, camera — 2026-12-06

Files: `Rgba8`, `Vertex_PCU`, `VertexUtils`, `Camera`, `EngineConstantBuffers`, `RendererSettings.h`, `RendererUtils`.

Verified: Daley solution (Debug x64) builds. Full unit test suite passes (374/374). 25 new tests in `Tests/Renderer/`:
- `TestCamera.cpp` (4): camera ortho center/bounds, screen/world round trip, all texture slots start unbound.
- `TestVertexUtils.cpp` (10): rect, line, wire box, wire grid, grid colors, disc positions and UVs, wire mesh. Uses `FakeVertexBuffer.h`, CPU-only `GPUBuffer`/`VertexBuffer` subclasses (only the GPU upload functions are stubbed), which 12b can reuse.
- `TestRgba8.cpp` (11): `Rgba8` lerp/scale/blend/packing/equality, and that every field of `ModelConstants`, `FontConstants` and the view/projection matrices of `CameraConstants` makes `!=` true (the renderer only re-uploads constants that compare unequal).

The four tests aimed at the fixes (`SetOrthoCenter`, texture slots, disc UVs, wire mesh partial triangle) fail or crash on the old code; the rest are regression tests.

**Fixed**
- **`Camera::SetOrthoCenter`** assigned `center - halfDims` to `m_maxs` instead of `m_mins`, collapsing the bounds to zero size. (`SetOrthoCenter2D` was right.)
- **Texture slots 1–15 started "bound" to texture ID 0.** `m_boundTextures[16] = { InvalidID }` only sets slot 0 and zero-fills the rest, and 0 is a valid texture ID. A forced settings update bound whatever texture had ID 0 to every other slot, and `GetBoundTexture(1..15)` returned it. `m_boundTextures` is now a `std::array` filled with `InvalidID` by a `RendererSettings` constructor in the new `RendererSettings.cpp` (an invalid ID unbinds the slot in D3D11).
- **`AddVertsForDisc2D` ignored the size of the UV box**, always using a radius of 0.5 around its center, so a disc textured from part of a sprite sheet sampled outside that sprite. UVs are now scaled by the box's half dimensions.
- **`AddVertsForWireMesh2D`** read past the end of the buffer when the vert count wasn't a multiple of 3.

**Deferred / noted**
- **Game-space transform is never sent to the shaders. FIXED in the 12 follow-up below.** `Camera::DefineGameSpace` fills `m_gameToRenderTransform`, but `GetCameraConstants` never copies it into `CameraConstants::m_gameToRender`, and `CameraConstants::operator==` ignores that field. The shaders multiply by `gameToRender`, which is therefore always identity. Daley calls `DefineGameSpace` with forward = -Z, so wiring it in would flip Daley's z axis and could change what draws.
- `Rgba8::Blend(start, num)` divides by `num` with no zero check; `Rgba8::Lerp` doesn't clamp `t`, so a `t` outside [0, 1] wraps the bytes.
- `Rgba8::Gold` is (255, 127, 0), which is orange, and `Green` and `Lime` are identical; the "darkest to lightest" ordering doesn't hold in a few groups. Cosmetic.
- `ScreenToWorldOrtho`/`WorldToScreenRelativeOrtho` ignore the camera's 2D rotation.
- `RendererUtils::InvalidID` is a mutable global; nothing writes it, but it could be `const`.
- Found while writing the fake buffer, for 12b: `VertexBuffer`'s destructor is `= default` and doesn't call `ReleaseResources()`, so a `D3D11VertexBuffer` deleted without going through the renderer leaks its `GPUBuffer`. Also, the `const` `GetVertInternal` calls the non-const `GPUBuffer::GetCPUBufferData()`, which marks the buffer dirty, so just reading a vert forces a GPU re-upload.

### 12b. Renderer: buffers and resources — 2026-12-06

Files: `GPUBuffer`, `VertexBuffer`, `InstanceBuffer`, `ConstantBuffer`, `InputLayout`, `Shader`, `Texture`, `RenderTarget`, `Swapchain`, and their `D3D11/` implementations (`D3D11GPUBuffer`, `D3D11VertexBuffer`, `D3D11InstanceBuffer`, `D3D11ConstantBuffer`, `D3D11Shader`, `D3D11Texture`, `D3D11Swapchain`, `D3D11Utils`, `D3D11Internal.h`).

Verified: Daley solution (Debug x64) builds. Full unit test suite passes (384/384). 10 new tests in `Tests/Renderer/TestRendererResources.cpp` (`FakeVertexBuffer.h` gained a `FakeInstanceBuffer`):
- `GPUBuffer` dirty tracking, appending, overwriting from the start.
- `VertexBuffer`/`InstanceBuffer` const reads don't mark the buffer dirty; vertex resize/clear/counts.
- `ShaderConfig::MakeFromXML` reads names, entry points and input layout (per-slot byte offsets), and keeps the default entry points when the attributes are missing.
- `InputLayout` format parsing/sizes and `Combine` slot assignment.

The three tests aimed at the fixes (vertex const read, instance const read, missing entry points) fail on the old code; the rest are regression tests. The D3D11 fixes aren't unit tested (they need a device).

**Fixed**
- **Reading a vert or instance through a `const` buffer marked it dirty.** The `const` `GetVertInternal`/`GetInstanceInternal` called the non-const `GPUBuffer::GetCPUBufferData()`, which sets `m_isDirty`, so every read forced a GPU re-upload. They now call the `const` overload.
- **`ShaderConfig::MakeFromXML`** turned a missing `vertex`/`pixel` attribute into an empty entry point name, which fails to compile, instead of keeping the `VertexMain`/`PixelMain` defaults. Also asserts `inputSlot < 20` instead of writing past the per-slot byte-count array.
- **`D3D11GPUBuffer::UpdateGPUBuffer`** with an empty CPU buffer asked D3D11 for a 0-byte buffer, which fails and dies. It now just clears the dirty flag. (The renderer's draw calls already skip empty buffers; this was reachable through a direct bind.)
- **`D3D11Shader::FullCompileFromSource`**: the error blob and byte code pointers were uninitialized, and a failed compile with no error blob dereferenced it; a successful pixel compile that returned a warnings blob leaked it when the vertex compile overwrote the pointer.
- **`D3D11Texture` mip count** was `floor(log2(smaller dim))` in floats, one short of the full chain (the full-size level wasn't counted) and at risk of float truncation for powers of two. Now counted in integers. Dropped the now-unused `MathUtils` include.

**Deferred / noted**
- `VertexBuffer`/`InstanceBuffer`/`ConstantBuffer` destructors are `= default` and don't call `ReleaseResources()`; the renderer always releases before deleting, but anything else leaks the `GPUBuffer`.
- `D3D11Shader::FullCompileFromSource` doesn't release previously created shader objects, so recompiling one would leak. Not reachable today (`ShaderAsset` compiles each shader once).
- `ResolveSubresource` is used for the backbuffer copy, which requires an MSAA source; the `m_msaaEnabled` setting is ignored.
- `RenderTarget::InitAsBackbuffer`/`InitAsDepthBuffer` don't release existing resources first, and `RenderTarget::ReleaseResources` doesn't reset its texture IDs.
- `D3D11GPUBuffer` recreates the GPU buffer at exactly the CPU size on every growth (no headroom), so a buffer that grows by one vert per frame is recreated every frame.
- `s_inputLayoutAttributeFormatNames` is a `static std::string` array in a header, so every translation unit gets its own copy.
- `ConstantBuffer.cpp` includes a D3D11 header it doesn't need; `CreateFromImage`'s `createMipMap` path ignores `isRenderTarget`.

### 12c. Renderer: Renderer and D3D11Renderer — 2026-12-06

Files: `Renderer.h/.cpp`, `D3D11/D3D11Renderer.h/.cpp`.

Verified: Daley solution (Debug x64) builds and runs (8-second smoke run, no assert). Full unit test suite passes (384/384). No new tests: every fix here needs a D3D11 device, and `Renderer` has too many pure virtuals and startup dependencies (assets, device) for a fake to be worth it. The resize fix wasn't exercised by the smoke run.

**Fixed**
- **`ResizeSwapChainRenderTarget` released the back buffer while its view was still bound to the context.** `UnbindRenderTarget` only clears the ID, so the last `OMSetRenderTargets` kept a reference, and D3D11 requires every back-buffer reference released before `ResizeBuffers`. It now unbinds the render targets first; the next `BindRenderTarget` rebinds.
- **`ResizeSwapChainRenderTarget` used `m_renderTargets[id]`**, which inserts a null entry for an unknown ID (and `MSAAChanged` then iterates it). Now uses `GetRenderTarget`.
- **Render target asserts tested texture IDs as bools** (`BindRenderTarget`, `ResizeSwapChainRenderTarget`, `ClearDepth`), so a back buffer or depth buffer with the valid ID 0 would die. Now compared against `InvalidID`. (Not hit today, because the default texture takes ID 0.)
- **`DepthStencilStateUpdated`** left the stencil fields of `D3D11_DEPTH_STENCIL_DESC` uninitialized; `CreateDepthStencilState` validates them even with stencil disabled. Now filled with the D3D11 defaults.
- **`Renderer::BindShader`** had a dead branch that set the default shader and was then overwritten. Removed; `UpdateShader` already resolves `InvalidID` to the default (and can recreate it).
- **Debug vertex-buffer draw** dereferenced `m_currentCamera` without a check; a draw outside a camera with `DebugDrawVertexBuffers` on would crash. Now skipped when there's no camera.

**Deferred / noted**
- **Game-space transform**: fixed, see the 12 follow-up below.
- **Depth settings are ignored. FIXED in the depth follow-up below.** `RendererSettings` has `m_depthTest` (default `LessOrEqual`) and `m_writeDepth` (default `false`), but `DepthStencilStateUpdated` always uses `LESS_EQUAL` with depth writes on, and `Renderer` has no setter for either. Wiring them in as is would turn depth writes off.
- The debug vertex-buffer draw calls `BindShader()`/`BindTexture()` and leaves them bound, so the caller's next draw uses the default shader and texture.
- `EndFrame` sleeps 1 ms every frame.
- `Present`, `ClearScreen` and `ClearDepth` read `m_renderTargets` without the mutex; `ClearScreen`/`ClearDepth` use `.at()`, which throws instead of asserting when no target is bound.
- `MakeSwapchainRenderTarget` doesn't check the `QueryInterface`/`GetParent` results; `ResizeSwapChainRenderTarget` ignores the `Init*` results.
- `MSAAChanged` recreates the buffers at the same size, but nothing uses MSAA (see 12b).
- `ToggleVSync`/`ToggleMSAA` return `false` while `DebugDrawVertexBuffers` returns `true`; harmless unless the event system treats the return value as "consumed".

### 12 follow-up. Renderer: game-space transform — 2026-12-06

Verified: Daley solution (Debug x64) builds and runs (8-second smoke run). Full unit test suite passes (386/386). Two tests changed or added, and both fail on the old code: `CameraTests.GameSpaceReachesCameraConstants` (x-forward game space maps forward/left/up to render +Z/-X/+Y through `GetCameraConstants`) and `ConstantBufferTests.CameraConstants_EveryFieldCompared` (now covers `m_gameToRender`). Also added `CameraTests.RenderAlignedGameSpaceIsIdentity`.

**Fixed**
- **`Camera::GetCameraConstants` dropped the game-space matrix**, so every shader multiplied by identity and `DefineGameSpace` did nothing. It now copies `m_gameToRenderTransform` into `m_gameToRender`, and `CameraConstants::operator==` compares it (otherwise a change to it alone wouldn't be re-uploaded).
- **The shaders applied `gameToRender` first, in model-local space**, before `localToWorld`. It now comes after `worldToCamera` and before `cameraToClip`, so the model and view matrices work in game axes and only the result is converted to render axes. Updated all 9 shaders that use it (7 in Daley, 2 in Louganis).
- **Daley passed forward = -Z**, which contradicts its own depth convention (higher render depth = deeper into the screen = +Z). This only worked because the matrix was never sent; wired in, it would have pushed everything with depth > 0 outside the [0, 1] ortho z range. Now +Z.

Net effect today: Daley and GalaxyBrain both use the render axes as their game axes, and Louganis never calls `DefineGameSpace`, so all three get the identity matrix and render as before. It only changes anything for a game that defines different axes.

**Deferred / noted**
- Considered removing the model matrix (`ModelConstants::m_modelMatrix`, `SetModelMatrix`) since Daley doesn't use it, but it's still used by `DevConsole.cpp`, GalaxyBrain's per-entity render, and Louganis's storm and UI. Kept.

### 12 follow-up. Renderer: depth settings — 2026-12-06

Verified: Daley solution (Debug x64) builds and runs (8-second smoke run). Full unit test suite passes (387/387). New test `RendererSettingsTests.DepthDefaultsMatchPreviousBehavior` checks the defaults (fails on the old code, where `m_writeDepth` defaulted to `false`).

**Fixed**
- **`DepthStencilStateUpdated` ignored `m_depthTest` and `m_writeDepth`**, always using `LESS_EQUAL` with depth writes on. It now maps `m_depthTest` to the matching `D3D11_COMPARISON_*` (new `GetD3D11DepthFunc`) and `m_writeDepth` to the write mask. Depth stays enabled, since D3D11 won't write depth when it's disabled; `DepthTest::Always` turns the test off.
- **No way to set them.** Added `Renderer::SetDepthTest` and `Renderer::SetWriteDepth`. Like the other settings, they're reset to the defaults at each `BeginCamera`.
- **`m_writeDepth` defaulted to `false`**, the opposite of what the renderer actually did. Now defaults to `true`, so nothing changes for existing games until they call the setters.

### Deferred follow-up: top five — 2026-12-06

Picked from the deferred notes above as the ones worth fixing now (each marked **FIXED (deferred follow-up)** where it was logged).

Verified: Daley solution (Debug x64) builds and runs (8-second smoke run). Full unit test suite passes (390/390). 3 new tests in `TestEvents.cpp` for a delegate changing during its own broadcast: unsubscribe self, unsubscribe a later subscriber, subscribe (with enough subscriptions to reallocate the vector). On the old code the "unsubscribe a later subscriber" test crashes; the other two hit undefined behavior that happened to pass. The Daley, BGM and dev console fixes aren't unit tested (they need the game or a window).

**Fixed**
- **Daley skipped waves** (`SWaveSpawner.cpp`): the index was `m_currentWaveIndex + waveIndex` while `m_currentWaveIndex` also advanced in the same loop, so starting 2+ waves in one frame skipped waves and could index past the end of `m_waves`. Now uses `m_currentWaveIndex` and stops once the last wave has started.
- **BGM could start a second copy while paused** (Daley and Louganis `SBackgroundMusic::PlayBGM`): it checked `IsSoundPlaying`, which is false for a paused track. Now resumes a valid (loaded) track and only plays a new one when the ID is invalid. Not reachable from today's callers (startup, and `ToggleBGM` only when the ID is invalid), but the check was wrong.
- **Keys held when the dev console opened stayed "held" in the game**: the console consumed every key-up and mouse-up while open. It now only consumes a release if it consumed the matching press (`m_consumedKeyDowns`/`m_consumedMouseButtonDowns`), so the game gets releases for keys it saw go down, but not for keys typed into the console (some game handlers act on key-up, e.g. F1 in the performance window). Ctrl/Shift are now tracked while the console is closed too, so holding Ctrl before opening works for Ctrl+V / Ctrl+Backspace. Windows repeats key-downs for a held key, and the repeats reach the console while it is open, so it also tracks which keys the game holds (`m_gameHeldKeys`, presses passed through while closed): their repeats are swallowed but not recorded as consumed, and their release always goes to the game.
- **`EventDelegate::Broadcast` wasn't reentrancy-safe**: a callback that subscribed or unsubscribed on the same delegate invalidated the loop, and unsubscribing deleted the running subscriber. Broadcast now runs a snapshot; subscribers removed mid-broadcast are skipped and deleted when the outermost broadcast ends; subscribers added mid-broadcast first run on the next broadcast.
- **A failed command-history save crashed the game on exit** (`DevConsole::SaveCommandHistory`, `ASSERT_OR_DIE`). Now ignored.

**Also changed**
- Louganis retargeted from the v143 toolset (not installed) to v145, matching the Engine and Daley.

**Deferred / noted**
- **Louganis doesn't compile against the current engine** (unrelated to these fixes): its systems override `Run`/`Shutdown`/`PreRun`/`PostRun` signatures that no longer exist, and `CAnimation.h` uses an old `AssetID` API. Porting it is its own task.

### Found during the Daley audit (pass 5) — 2026-12-06

- **Fixed (2026-12-07):** `Grid` and `FastGrid` now assert valid coords in Debug (`GRID_ASSERT_VALID_COORDS`) in their coord overloads of `Get`, `GetRef` and `Set`; not in `GetIndexForCoords`, because `SCWorld::SetTile` turns maybe-invalid coords into an index and checks that. Was: `Grid<T>::Get` / `GetRef` / `GetIndexForCoords` do no bounds checking, even in debug. Daley's `FlowField::GetInterpDistanceAtWorldPos` read out of range because of it (fixed there). Consider a debug-only `ASSERT_OR_DIE(IsValidCoords(coords))`. Not fixed.

### Found while profiling Daley — 2026-12-07

- **Fixed (2026-12-07):** `SplitSystem` (`ECS/SystemScheduler.cpp`) heap-allocated a `SplitSystemJob` per worker for every split system call, every frame, plus a `std::vector<JobID>` of receipts (~11k allocations a second in a Daley profile). It now reuses a per-thread job list and receipt list; the jobs are marked `SetDeleteAfterCompletion(false)` so the job system never deletes them.
