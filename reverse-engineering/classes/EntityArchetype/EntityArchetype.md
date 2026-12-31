# EntityArchetype (`content::EntityArchetype`)

## Resumo

Arquétipo de entidade de conteúdo. Contém o nome do arquétipo em `m_strArchetypeName` no offset `+0x0` (`r::String`). É o objeto para o qual um `r::GlobalID` de arquétipo resolve via `r::GlobalIDMap::getPointer`, e `EntityState::getArchetype()` expõe o GlobalID do arquétipo da entidade.

- **Programa:** `coregame_rmdwin10_f.dll` (`/CoreGameDX10`)
- **Typename:** `content::EntityArchetype` (`vfunction1` em `0x180271ff0`)
- **Registro de propriedades:** `FUN_1802ab710` (`0x1802ab710`)
- **Evidência:** CONFIRMED via `ghidra_get_pseudocode` em `0x1802ab710` e `0x180271ff0`; `ghidra_get_pseudocode` em `EntityState::getArchetype` (`0x18000f340`) e `EntityState::setArchetype` (`0x18000f320`); `ghidra_search_strings` para `"m_strArchetypeName"`; layout de `r::String` confirmado em `rl_rmdwin10_f.dll` via `??4String@r@@QEAAAEAV01@PEBD@Z` (`0x18015d780`), `?assign@String@r@@QEAAXPEBD_K1@Z` (`0x18015d9e0`), `?assign@String@r@@QEAAXAEBV12@_K1@Z` (`0x18015da80`), `??1String@r@@IEAA@XZ` (`0x18015d4c0`) e `FUN_18015d610`.

## Campos confirmados (`FUN_1802ab710`)

| Offset | Tipo | Nome | Descrição |
|---|---|---|---|
| `+0x0` | `r::String` | `m_strArchetypeName` | nome do arquétipo (string registrada como propriedade) |
| `+0xa0` | objeto/ref | `m_entityContent` | conteúdo da entidade |
| `+0x1f0` | vector | `m_vecComponentContent` | lista de conteúdos de componentes |

## Layout confirmado de `r::String`

Objeto de `0x20` bytes (`rl_rmdwin10_f.dll`):

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x00` | `char*` | ponteiro base do buffer inline/armazenamento |
| `+0x08` | `char*` | ponteiro atual dos dados (usado para leitura) |
| `+0x10` | `uint32` | capacidade inline |
| `+0x14` | `uint32` | capacidade total |
| `+0x18` | `uint32` | comprimento atual em bytes |

O destrutor (`0x18015d4c0`) libera o ponteiro em `+0x08` apenas quando ele difere do ponteiro base em `+0x00`, confirmando que os dados sempre ficam em `+0x08` (inline ou heap). O nome deve ser lido como `length = *(uint32*)(str+0x18)` bytes em `*(char**)(str+0x08)`.

## Caminho GlobalID -> nome do arquétipo

1. `EntityState::getArchetype()` (`0x18000f340`) lê o GlobalID (64 bits) em `EntityState+0x80` e retorna um `r::GlobalIDPointer<content::EntityArchetype>`.
2. Resolver o GlobalID com `r::GlobalIDMap::getPointer(gid)` (`rl_rmdwin10_f.dll`, `0x1801baff0`) para obter `content::EntityArchetype*`.
3. Ler `m_strArchetypeName` em `archetype+0x0` (`r::String`; dados em `+0x08`, comprimento em `+0x18`).

## SDK / Plugin

- SDK: `src/SDK/Game/Entity/EntityArchetype.h/.cpp`
  - `EntityArchetype::GetArchetypeGlobalId(entityState, outGlobalId)` lê `EntityState+0x80`.
  - `EntityArchetype::ReadArchetypeName(archetype, outName, maxLength)` lê `r::String` com `MemoryDumper::IsReadable`, limite de tamanho e validação ASCII imprimível.
  - `EntityArchetype::GetArchetypeNameFromGlobalId(globalId, outName, maxLength)` resolve via `GlobalIDMap::GetPointer`.
  - `EntityArchetype::GetArchetypeName(entityState, ...)` combina os passos.
- Plugin (`EternalFireFix`): F7 chama `SpawnerDebug::DumpPrefabNames()`, que faz snapshot do `GlobalIDMap`, filtra entradas cujo RTTI contém `EntityState`, deduplica nomes e registra contagens/amostras no log.

## Validação em runtime (2026-12-30 23:19)

Execução real do F7 no jogo (`rl_rmdwin10_f.dll`, log `PrefabNames.txt`):

- `Snapshot entries`: `769862`
- Entradas com RTTI contendo `EntityState` (`GenericEntityState`): `160778`
- Nomes resolvidos: `35590`
- Falhas: `125188`, todas na leitura do GlobalID (`Lookup failure stages: globalId=125188 resolve=0 name=0`)
- Prefabs únicos: `167` (128 registrados por limite de log)

Exemplos confirmados em runtime:

| Prefab | Count | Archetype GlobalID |
|---|---|---|
| `p7_insignificant_rigid_body_000` | 24576 | `0x131AFF8B7460804D` |
| `p7_significant_rigid_body_000` | 6144 | `0x2B1730E8608FC04D` |
| `energy_item_1` | 400 | `0x3FA259046F67404D` |
| `point_light_000` | 380 | `0x25F3DD85251AC04D` |
| `p7_weapon_ai_rifle` | 16 | `0x0BCDDFEF459BC04D` |
| `p7_weapon_player_pistol` | 4 | `0x1DA956F4CFD6C04D` |
| `player_forward_shield` | 4 | `0x3895D88D5CA7404D` |

`resolve=0` e `name=0` confirmam que, sempre que `EntityState+0x80` contém um GlobalID não nulo, o caminho `GlobalIDMap::GetPointer -> EntityArchetype+0x0 -> r::String` funciona. As 125188 falhas restantes são entradas `GenericEntityState` cujo campo de arquétipo em `+0x80` está ausente/zero (ou ilegível); não são falhas de resolução nem do layout de `r::String`.

## Limitações / status

- Isto fornece o **nome do arquétipo/tipo** da entidade (ex.: nome de prefab/arquétipo), não necessariamente um nome único de instância.
- Layout de `r::String` confirmado estaticamente (`CONFIRMED`).
- Caminho `EntityState+0x80 -> GlobalIDMap -> EntityArchetype -> m_strArchetypeName` validado em runtime (`CONFIRMED`).
- Nem toda entrada `EntityState` registrada no `GlobalIDMap` possui arquétipo em `+0x80`; o F7 contabiliza essas entradas separadamente.

## Catálogo estático de arquétipos (`ep100-000-generic.rmdp`)

O pack `ep100-000-generic.rmdp` contém uma tabela texto embutida em `0x2b6fb4df`–`0x2b86c409` com registros `<type>,0000<12-hex-id>,<path>,<uuid>`. Os 3.492 registros de tipo `77` são o catálogo de arquétipos:

- GlobalID do arquétipo: `((id48 & 0xFFFFFFFFFFFF) << 14) | 0x4D` (class id `0x004D`).
- Validação: os 128 GIDs de prefab do log F7 (`PrefabNames.txt`) casaram exatamente (`128/128`) com registros tipo `77`.
- 97 registros são inimigos sob `ag\enemies\...` (ex.: `ag\enemies\guard_base` -> `0x35029166D7A1004D`; `ag\enemies\guard_base__miniboss__hiss_male_agent` -> `0x3C24BB97B029004D`).
- O nome de runtime `m_strArchetypeName` costuma ser o basename do path, mas pode divergir (ex.: path `loot\energy_item_default_1` -> nome `energy_item_1`).
- Lista completa dos 97 inimigos: `reverse-engineering/investigations/2026-12-30-enemy-archetypes.tsv`.
- Detalhes: `reverse-engineering/investigations/2026-12-30-enemy-archetype-catalog.md`.

## Pendências
- Validar em runtime (em mapa com inimigos/Astral Plane) a resolução dos GlobalIDs `ag\enemies` via `GlobalIDMap::GetPointer` e a leitura de `m_strArchetypeName`.
