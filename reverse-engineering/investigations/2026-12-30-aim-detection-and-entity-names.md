# 2026-12-30 — Detecção de mira (aiming at entity) e nomes de entidade

## Perguntas investigadas
1. Precisamos de outro MCP (RIzin/REA etc.) para estudar o jogo?
2. Como estudar o evento de mira e detectar quando o jogador está mirando uma entidade (crosshair fica vermelho)?
3. O `GlobalIDMap` fornece nomes de entidades por ID?

## Evidências confirmadas (Ghidra MCP, `coregame_rmdwin10_f.dll`)

### Caminho de nome de entidade
- `coregame::EntityState::getArchetype` (`0x18000f340`) lê o GlobalID do arquétipo em `EntityState+0x80` (confirmado por `ghidra_get_disassembly`: `LEA RDX, [RCX + 0x80]`; `setArchetype` `0x18000f320`: `MOV [RCX + 0x80], RAX`). O decompilador rotulava o campo como `offset_0x78`, o que causou a primeira falha em runtime no F7 (0 nomes resolvidos).
- `coregame::EntityState::setArchetype` (`0x18000f320`) grava esse GlobalID em `+0x80`.
- `r::GlobalIDMap::getPointer` (`rl_rmdwin10_f.dll`, `0x1801baff0`) resolve GlobalID -> ponteiro.
- `content::EntityArchetype` tem `m_strArchetypeName` (`r::String`) em `+0x0`, registrado por `FUN_1802ab710`; também `m_entityContent` em `+0xa0` e `m_vecComponentContent` em `+0x1f0`.
- Portanto: `GlobalIDMap` em si não tem nomes; o nome vem de `EntityState -> GlobalID(+0x80) -> GlobalIDMap -> EntityArchetype -> m_strArchetypeName`.
- Observação: é nome de arquétipo/tipo, não necessariamente nome único de instância.

### Conceito de mira no engine
- `coregame::AimTargetComponentState` (lado do alvo):
  - `getAimPoint` (`0x1800f68f0`) calcula ponto de mira 3D sobre um osso usando `BoneStorage*` em `this+0x120` e transform em `this+0x110`.
  - índice de osso cacheado em `this+0x38`; `clearAimPoint` (`0x1800f6a00`) grava `0xffffffff`.
  - `initBoneWeights` (`0x1800f6e70`) registra `C_head_JNT` e `C_body_JNT` com peso 1.0.
  - `processFlowPins` (`0x1800f60b0`) expõe `m_in_tWorldTransform`, `m_in_pBoneStorage`.
- `coregame::WeaponComponentState`:
  - `processFlowPins` (`0x180188cc0`) expõe `m_in_bAimDownInput`, `m_in_vAimTarget` (Vector3), `m_out_vFiredShotTarget` (Vector3), `m_in_bShootInput`, etc.
  - `getFlowNode` (`0x180188c90`) retorna `this+0x178`.
- `content::TargetPickerBalancedData` (reader `FUN_180463af0`):
  - `m_fPlayerAimingAtEntityMultiplier` em `+0x30` ("Player Aiming At Enemy")
  - `m_fPlayerShootingAtEntityMultiplier` em `+0x2c` ("Player Shooting At Enemy")
  - Prova que o jogo rastreia "jogador mirando/atirando em entidade" para pontuação de alvos de IA, mas é dado de configuração, não o estado runtime.

### O que NÃO foi encontrado
- Strings/funções `crosshair`, `reticle`, `TargetPending` em `coregame`/`ui`/`app`/`renderer`/`rl`/`expression` não localizaram o booleano exato do crosshair vermelho.
- Apenas 3 strings com "Aiming": descrição de duração de mira de IA e `m_fPlayerAimingAtEntityMultiplier` / "Player Aiming At Enemy".
- O consumidor runtime de `TargetPickerBalancedData` e o dono do estado "player aiming at entity" ainda não foram identificados.

### Layout de `r::String` (confirmado)
- Confirmado em `rl_rmdwin10_f.dll` via `??4String@r@@QEAAAEAV01@PEBD@Z` (`0x18015d780`), `?assign@String@r@@QEAAXPEBD_K1@Z` (`0x18015d9e0`), `?assign@String@r@@QEAAXAEBV12@_K1@Z` (`0x18015da80`), `??1String@r@@IEAA@XZ` (`0x18015d4c0`) e `FUN_18015d610`.
- Objeto de `0x20` bytes: `+0x00` ponteiro base, `+0x08` ponteiro de dados atual, `+0x10` capacidade inline, `+0x14` capacidade total, `+0x18` comprimento `uint32`.
- Leitura segura: `length = *(uint32*)(str+0x18)` bytes em `*(char**)(str+0x08)`.

## Implementação
- SDK: `src/SDK/Game/Entity/EntityArchetype.h/.cpp` com leitura segura de `EntityState+0x80` (`GlobalID`), resolução via `GlobalIDMap::GetPointer`, leitura de `r::String` (`+0x08`/`+0x18`), validação de legibilidade, limite de 256 bytes (máx. absoluto 4096) e ASCII imprimível.
- Plugin `EternalFireFix`: F7 chama `SpawnerDebug::DumpPrefabNames()`, que faz snapshot do `GlobalIDMap`, filtra entradas com RTTI contendo `EntityState`, deduplica nomes de prefab e registra contagens com amostras no log.

## Conclusões / próximos passos
- Nenhum MCP adicional é estritamente necessário; Ghidra MCP + radare2 MCP cobrem análise estática. Ferramenta dinâmica (debugger/memória em runtime) ajuda a validar o estado de mira e o crosshair.
- Para detecção de mira em runtime, candidatos a validar:
  1. Ler `WeaponComponentState` da arma do jogador e inspecionar `m_in_vAimTarget` / flow node.
  2. Raycast da câmera do jogador e casar com entidades via `GlobalIDMap`.
  3. Localizar o consumidor de `TargetPickerBalancedData` para achar o estado "player aiming at entity".
- Caminho `EntityState+0x80 -> GlobalIDMap -> EntityArchetype -> m_strArchetypeName` **validado em runtime** via F7 em 2026-12-30 23:19 (`PrefabNames.txt`): 35590 nomes resolvidos, 167 prefabs únicos, 125188 entradas `GenericEntityState` sem GlobalID de arquétipo em `+0x80` (`resolve=0 name=0`).

## Arquétipos de inimigos (complemento)

Os nomes de prefabs de inimigos (Hiss etc.) não apareceram no F7 porque o dump só cobre arquétipos carregados/instanciados no local atual. O catálogo estático completo está em `ep100-000-generic.rmdp` (`0x2b6fb4df`–`0x2b86c409`): 3.492 registros tipo `77` com `GlobalID = (id48 << 14) | 0x4D`, incluindo 97 entradas `ag\enemies\...`. Ver `2026-12-30-enemy-archetype-catalog.md` e `2026-12-30-enemy-archetypes.tsv`.
