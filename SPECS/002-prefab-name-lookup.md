# Entity Prefab Name Lookup

**Description**: Add a safe SDK helper to resolve an entity's archetype/prefab name and expose an in-game dump triggered with F7 in the plugin.

## Dependencies
- MinHook (already included in external/minhook; not directly used by this read-only feature)
- GlobalIDMap SDK wrapper (`src/SDK/Game/Entity/GlobalIDMap.h`)
- MemoryDumper readability checks (`src/SDK/Dumper/MemoryDumper.h`)

## Integration
- Add `EntityArchetype` SDK helper in `src/SDK/Game/Entity/EntityArchetype.h/.cpp`
- Use the helper from the plugin's `SpawnerDebug` module
- Trigger the prefab-name dump from `plugin.cpp` on F7

## Implementation Notes
- Read the archetype `r::GlobalID` from `EntityState + 0x80` (`EntityState::getArchetype` / `setArchetype`).
- Resolve the `GlobalID` through `GlobalIDMap::GetPointer` to `content::EntityArchetype*`.
- Read `m_strArchetypeName` (`r::String`) at `EntityArchetype + 0x0`:
  - `+0x08`: data pointer
  - `+0x18`: length (`uint32`)
  - Object size is `0x20` bytes.
- Validate every pointer and length with `MemoryDumper::IsReadable`, cap string length, and require printable ASCII characters.
- The F7 dump snapshots `GlobalIDMap`, filters entity-like entries by RTTI (`EntityState`), deduplicates resolved archetype names, and logs counts plus a bounded list of sample entries.

### Evidence
- `EntityState::getArchetype` `0x18000f340` reads the GlobalID at `+0x80`.
- `content::EntityArchetype` property registration `FUN_1802ab710` places `m_strArchetypeName` at `+0x0`.
- `r::String` layout confirmed from `rl_rmdwin10_f.dll` (`??4String@r@@QEAAAEAV01@PEBD@Z` at `0x18015d780`, `?assign@String@r@@QEAAXPEBD_K1@Z` at `0x18015d9e0`, `??1String@r@@IEAA@XZ` at `0x18015d4c0`).
- Runtime validation of `EntityState + 0x80 -> EntityArchetype -> m_strArchetypeName` remains pending until the F7 dump runs in-game.

---

*This spec is intended to guide development of new features.*
