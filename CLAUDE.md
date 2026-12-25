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

A game only has 64 component slots, and singletons and tags take one each too. So keep one-off components to a minimum: put new
data in a component that already fits, unless a separate one makes more sense. For example, a ship's thrusters could be part
of the ship component.

## Headers for components and systems
New projects should have three headers that only include other headers: `AllComponents.h`, `AllSingletons.h` and `AllSystems.h`.
The file that registers components and systems (such as `FlightState.cpp`) includes those three instead of every component,
singleton and system on its own. Add each new one to the matching file.

Only include them in files that need nearly everything, such as the ones that register or save it all. Everything else includes
just what it uses. For an example, see `Daley/Code/Game/Game/AllComponents.h` and `AllSystems.h`, where the singletons file is
named `AllSingletonComponents.h`.
