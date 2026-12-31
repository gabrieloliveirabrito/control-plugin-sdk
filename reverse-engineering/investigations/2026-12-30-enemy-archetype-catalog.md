# 2026-12-30 — Enemy archetypes in content packs and archetype catalog

## Question
The runtime F7 prefab dump (`PrefabNames.txt`) resolved 167 unique archetype names from
`EntityState+0x80 -> GlobalIDMap -> content::EntityArchetype::m_strArchetypeName`,
but none were enemy prefabs (Hiss/Ahti/etc.). Where do enemy archetypes live?

## Findings (CONFIRMED, static content analysis)

### 1. Embedded archetype/content reference table
`data_packfiles/ep100-000-generic.rmdp` contains a plaintext record table embedded at
offsets `0x2b6fb4df`–`0x2b86c409` (1,511,209 bytes, CRLF-separated records):

```
<type>,0000<12-hex-digit id>,<path-or-name>,<uuid>
```

Example:
```
77,00002f377fbd166f,weapons\ai\p7_weapon_ai_rifle,2f83604e-9964-4803-8de7-ee947b516e89
77,0000d40a459b5e84,ag\enemies\guard_base,f34adf08-c63d-4fbc-a2e2-cd4c07eacb75
```

Type `77` appears 3,492 times and enumerates entity archetypes across resource
prefixes: `waves` (1274), `encounters` (1088), `loot` (519), `progression` (194),
`ag` (97), `ability_upgrades` (78), `weapons` (64), `abilities` (55),
`expeditions` (48), `projectiles` (23), `lights` (18), `camera` (8),
`characters` (5), `northlight` (4), `area_effects` (4), `vfx` (3), `grenades` (3),
plus several single entries.

### 2. GlobalID derivation verified against runtime data
For every type-77 record, the archetype `r::GlobalID` is:

```
gid = ((record_id_48 & 0xFFFFFFFFFFFF) << 14) | 0x4D
```

- Class id (`gid & 0x3fff`) is always `0x004D`, matching the class id observed for
  all runtime archetype GlobalIDs in `PrefabNames.txt`.
- All 128 logged runtime prefab entries matched type-77 records by exact computed
  GlobalID (`128/128`, zero unmatched). Some examples:
  - `p7_weapon_ai_rifle`: record id `0x2f377fbd166f` -> GID `0x0BCDDFEF459BC04D`
  - `p7_insignificant_rigid_body_000`: record id `0x4c6bfe2dd182` -> GID `0x131AFF8B7460804D`
  - `energy_item_1`: record id `0xfe896411bd9d` -> GID `0x3FA259046F67404D`

This proves the table is a static catalog of archetype GlobalIDs and resource paths.
The runtime `m_strArchetypeName` is usually the basename of the path, but not always
(e.g. record `loot\energy_item_default_1` has runtime name `energy_item_1`;
`lights\pointlight_mold_one_spore` has runtime name `point_light_000`).

### 3. Enemy archetypes are `ag\enemies\...` entries
The table lists 97 type-77 entries under `ag\enemies\`, including:

- `guard_base` (GID `0x35029166D7A1004D`)
- `guard_base__miniboss` (GID `0x212B12C103D4404D`)
- `guard_base__miniboss__hiss_male_agent` (GID `0x3C24BB97B029004D`)
- `guard_base__hiss_male_default_hatless` (GID `0x208A3DEC6333C04D`)
- `guard_base__hiss_female_default` (GID `0x12655F4B7734004D`)
- `ranger_base` (GID `0x1D7B73E38B49804D`)
- `moldwalker_base` (GID `0x3612C99E427AC04D`)
- `astral_flyer` (GID `0x21EDC5A49D1B004D`)
- `ranger_elite`, `ranger_ultra`, `ranger_flying`
- `knight_base`, `moldturret_base`
- `drifter_launch`, `drifter_charge`, `drifter_hybrid`
- `astral_flyer`, `marksman_base`, `master`, `tempest_base`, `enraged_base`
- `healer_orb_base`, `runner_base`, `turretbullet_base`

Full list of the 97 entries with computed GlobalIDs and UUIDs:
`reverse-engineering/investigations/2026-12-30-enemy-archetypes.tsv`.

### 4. Cross-pack usage (base + DLC)
- The `ag\enemies\` **path table** exists only in `ep100-000-generic.rmdp`
  (zero `ag\enemies` matches in `ep100-000-pc.rmdp`, `ep101-000-generic.rmdp`,
  `ep101-000-pc.rmdp`).
- However, `ep101-000-generic.rmdp` (DLC1) contains binary references to the same
  enemy archetype GlobalIDs (e.g. `guard_base` GID `0x35029166D7A1004D` at 10+
  offsets around `0x27347488c`, and `guard_base__miniboss__hiss_male_agent` GID
  `0x3C24BB97B029004D` at 6 offsets), confirming the GlobalIDs are shared across
  packs and used by DLC level/encounter data.
- `ep100-000-pc.rmdp` and `ep101-000-pc.rmdp` contain no matches for the tested
  enemy GIDs.

### 5. Why F7 missed enemies
- The runtime F7 dump only sees `EntityState` instances currently registered in
  `GlobalIDMap`. Those are entities spawned/loaded in the current area/session.
- It logged 167 unique currently-loaded/preallocated archetypes (rigid bodies,
  items, projectiles, weapons, lights, etc.), not the full 3,492-entry catalog.
- Enemy archetypes are loaded when the relevant area/encounter/Astral Plane mode
  loads them; they are not all resident at once. The 125,188 `GenericEntityState`
  entries that failed at the `EntityState+0x80` read are separate entries without an
  archetype GID at that offset.

## How to use this
- Static: parse type-77 records from `ep100-000-generic.rmdp` at
  `0x2b6fb4df`–`0x2b86c409` to get every archetype path and GlobalID.
- Runtime: call `GlobalIDMap::GetPointer(computed_gid)` after loading the relevant
  map/encounter, then read `content::EntityArchetype::m_strArchetypeName`
  via `EntityArchetype::GetArchetypeNameFromGlobalId`.
- The 97 `ag\enemies\*` GIDs are the identifiers to check/spawn/inspect enemy types.

## Additional check (cross-pack GID scan)
The 8-byte little-endian GlobalIDs for ten enemy archetypes (`guard_base`,
`guard_base__miniboss`, `guard_base__miniboss__hiss_male_agent`,
`guard_base__hiss_female_default`, `ranger_base`, `moldwalker_base`,
`knight_base`, `astral_flyer`, `ranger_flying`, `master`) were searched in all
four main `.rmdp` files:
- `ep100-000-generic.rmdp`: GIDs appear many times (in binary lists/references).
- `ep101-000-generic.rmdp`: same GIDs appear many times (DLC1 references).
- `ep100-000-pc.rmdp` / `ep101-000-pc.rmdp`: no matches.
