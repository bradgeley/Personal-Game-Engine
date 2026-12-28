# Personal-Game-Engine

## Task list
The user's running task list is at `C:\Users\bradj\OneDrive\Documents\Stuff\Engine Tasks.txt`
(outside the repo). When asked to add something to the tasks list, edit that file, following its
own format: numbered sections, [ ] / [~] / [?] / [-] status marks, and finished items moved to DONE.
Ignore the older copy at `C:\Users\bradj\Documents\Stuff\Engine Tasks.txt`.

## Registering ECS components
For every game that uses this engine, pick the storage by how many entities have the component:
- **Array** (`RegisterComponentArray`): used a LOT, on almost everything. Right now only Render, Transform, Movement and Physics.
- **Pool** (`RegisterComponentPool`): somewhere in between, such as Hull and Projectile.
- **Map** (`RegisterComponentMap`): only on a few things.

Read a component with the matching `GetArrayStorage`, `GetPoolStorage` or `GetMapStorage`. The cast isn't checked, so change
those calls whenever the registration changes. Pools and maps hold nothing for an entity without the component, so only index
them with an entity that has it.

A game only has 64 component slots, and tags take one each too. Singletons don't: they have 64 slots of their own, only for the read
and write dependencies, because no entity ever has one. A game with at most 32 of either can define `ECS_USE_32_BIT_COMPONENT_MASK` or
`ECS_USE_32_BIT_SINGLETON_MASK` in its `EngineBuildPreferences.h`, which are separate settings. So keep one-off components to a
minimum: put new data in a component that already fits, unless a separate one makes more sense. For example, a ship's thrusters could
be part of the ship component.

## Headers for components and systems
New projects should have three headers that only include other headers: `AllComponents.h`, `AllSingletons.h` and `AllSystems.h`.
The file that registers components and systems (such as `FlightState.cpp`) includes those three instead of every component,
singleton and system on its own. Add each new one to the matching file.

Only include them in files that need nearly everything, such as the ones that register or save it all. Everything else includes
just what it uses. For an example, see `Daley/Code/Game/Game/AllComponents.h` and `AllSystems.h`, where the singletons file is
named `AllSingletonComponents.h`.

## Getting components
Get a component or a singleton through a reference on a line above where it's used, so it has a name. When you already know that
the entity has it, use `GetComponentRef` (or `GetComponentRefConst` in a system). It's a crash if the entity doesn't have it, so use
`GetComponent` and check for null when it might not.

```cpp
// Bad
if (g_ecs->GetComponent<CTransform>(asteroid)->m_pos.GetDistanceSquaredTo(cameraPos) > MathUtils::Square(maxDistance))

// Good
CTransform const& transform = g_ecs->GetComponentRef<CTransform>(asteroid);
if (transform.m_pos.GetDistanceSquaredTo(cameraPos) > MathUtils::Square(maxDistance))
```

Put all the component and singleton access of a block together, with an empty line after it:

```cpp
SCScore& score = g_ecs->GetSingleton<SCScore>();
CHealth& health = g_ecs->GetComponentRef<CHealth>(enemy);
CReward const& reward = g_ecs->GetComponentRef<CReward>(enemy);

health.m_current = 0.f;
score.m_points += reward.m_points;
```

Only get what is needed at that point, because each one can be a cache miss. If an early return doesn't need a component, get it after
the return, and if only one branch needs it, get it inside that branch.

To start a component over, use `ReinitializeComponent` instead of getting it only to assign a new one. It takes the same values as the
constructor: `context.ReinitializeComponent<CHealth>(enemy, maxHealth);`

To go through every entity with a component, use `Iterate` or `IterateAll`. Don't gather their IDs in a vector first, because that's
an allocation. It's safe to destroy the entity that the iterator is at.

## Keep lines simple
A line does one thing. Give the values that it needs a name on the lines above, instead of putting calls inside calls, or calls and
conditions inside a `? :`. Never put a `? :` inside another one.

```cpp
// Bad
return enemy.m_isStunned && isInRange ? enemy.m_lastPos : FindClosest(enemies, g_ecs->GetSingleton<SCPlayer>().GetPos());

// Good
if (enemy.m_isStunned && isInRange)
{
	return enemy.m_lastPos;
}
SCPlayer const& player = g_ecs->GetSingleton<SCPlayer>();
Vec2 const playerPos = player.GetPos();
return FindClosest(enemies, playerPos);
```

## Comparing distances
When it only matters if a distance or a length is above or below a limit, or which one is closest, compare the squares:
`GetDistanceSquaredTo` or `GetLengthSquared` with `MathUtils::Square(limit)`. That saves a square root. The limit can't be
negative, so move a radius that's subtracted from the distance to the limit's side.

## Includes
After a refactor, remove the includes that a file doesn't need anymore, to keep compile times down.

Includes that only one platform uses, such as the browser build, go inside the same `#if` as the code that needs them. Then it's clear what
they're for, and nobody removes them because the Windows build doesn't use them.

```cpp
#if defined(__EMSCRIPTEN__)
	#include <emscripten.h>
#endif
```

## Building and checking
Claude builds a game with `BuildScripts\BuildAndCheck.ps1 -Game Daley` instead of calling MSBuild. It also runs the static analysis (clang-tidy), and
exits with 1 if that finds anything. Fix everything that it reports, in new and old code. `-Configuration Debug` builds the other version, and
`-CheckOnly` skips the build.

The checks are in `.clang-tidy`. They are only the ones that were picked for this repo, so don't turn on others without asking. These were turned down on
purpose: upper-case number suffixes, trailing return types, `auto` everywhere, names for every number, `const` on plain variables, private data,
and including everything that a file uses.

## Tuning values
Values that somebody would want to tune go in one header for the whole game, sorted into categories, instead of at the top of each
.cpp file. Things like UI layout, file paths and technical limits can stay in the file that uses them.
