# Enemy Archetype Catalog and F6 Spawn

**Description**: Store the known NPC/enemy archetype GlobalIDs, expose their loaded/runtime names in the F7 dump, and add an F6 path that spawns the next known enemy through `coregame::DynamicEntitySpawner::spawnAt`.

## Dependencies
- Static archetype catalog from `ep100-000-generic.rmdp` (`reverse-engineering/investigations/2026-12-30-enemy-archetypes.tsv`)
- `GlobalIDMap::GetPointer` / `GetValidityNumber` (`src/SDK/Game/Entity/GlobalIDMap.*`)
- `EntityArchetype::ReadArchetypeName` / `GetArchetypeGlobalId` (`src/SDK/Game/Entity/EntityArchetype.*`)
- `PlayerAvatar::GetWorldTransform` / `GetLocalTransform` (`src/SDK/Game/Player/PlayerAvatar.*`)
- Plugin module `EternalFireFix` (`src/Debug/SpawnerDebug.*`, `src/Debug/EnemyArchetypeCatalog.*`, `src/plugin.cpp`)

## Integration
- Embed only the 97 `ag\enemies\...` type-77 records (items and non-NPC paths excluded).
- F7 keeps the loaded prefab-name dump and additionally logs every catalog entry with `loaded=0/1`, resolved archetype pointer, and runtime `m_strArchetypeName` when available.
- F6 cycles through the catalog starting with the common base enemies (`guard_base`, `ranger_base`, `knight_base`, `moldwalker_base`, `marksman_base`, `enraged_base`, `astral_flyer`, `tempest_base`, `drifter_launch`, `runner_base`), then the remaining entries.
- F6 resolves the selected archetype via `GlobalIDMap::GetPointer`, requires it to be loaded, reads the player transform, offsets the spawn by +2 on X, and calls `DynamicEntitySpawner::spawnAt` on unique non-null spawner instances from `getInstance(2/3/1/0)` until one returns an `EntityState*`.

## ABI Notes
- Confirmed via Ghidra in `coregame_rmdwin10_f.dll`:
  - `spawnAt` (`0x18007e5c0`): `RCX=spawner`, `RDX->r::GlobalIDPointer` (0x18 bytes), `R8->m::SIMDTransform` (32 bytes, 16-byte aligned), `R9->std::function` (0x40 bytes, functor pointer at `+0x38`), returns `EntityState*`.
  - `r::GlobalIDPointer`: `+0x00` GlobalID, `+0x08` cached archetype pointer, `+0x10` cached GlobalIDMap validity (`uint32`), `+0x14` spinlock byte.
  - An all-zero `std::function` buffer is a safe empty callback because `spawnAt` and `spawnInternal` check `[callback + 0x38]` before copy/invoke/destroy.

## Runtime Validation (pending)
- Press F7 in a battle with enemies loaded and confirm catalog entries show `loaded=1` and runtime names.
- Press F6 and confirm the selected archetype spawns near the player, `spawnAt` returns a valid `EntityState*`, and the returned entity's archetype GlobalID matches the selected catalog entry.
- If spawn fails, inspect which spawner instance (`getInstance` role) was active and whether the archetype was loaded.

### Evidence
- `ep100-000-generic.rmdp` static type-77 table (`0x2b6fb4df`–`0x2b86c409`); 97 `ag\enemies` entries in `2026-12-30-enemy-archetypes.tsv`.
- Ghidra: `DynamicEntitySpawner::spawnAt`, `spawnInternal`, `findOrCreateAllocator`, `getInstance`; `FUN_18003bc20`, `FUN_18003bca0`, `FUN_180012600`.
- Runtime F6/F7 validation in Control is still required.

---

*This spec is intended to guide development of new features.*
