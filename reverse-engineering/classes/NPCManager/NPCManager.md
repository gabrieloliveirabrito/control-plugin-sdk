# NPCManager (`bonsai::NPCManager`)

## Resumo

Gerenciador de estado de NPCs do módulo `bonsai` (IA). Mantém um mapa por
`r::GlobalID` e uma cópia em vetor de `NPCData` usada pelo fluxo de IA. Inclui
atualizações explícitas de estado por NPC, entre elas os flags
`playerAimingAtAI` e `playerShootingAtAI`, que representam o jogador mirando ou
atirando naquele NPC.

- **Programa:** `bonsai_rmdwin10_f.dll` (`/bonsai_rmdwin10_f.dll`)
- **Também presente:** `bonsai_rmdwin7_f.dll` (mesmos endereços para as funções de
  update verificadas e para `BonsaiManager::createInstance`)
- **Classe:** `bonsai::NPCManager`
- **Instância:** via `bonsai::BonsaiManager::sm_pInstance` (RVA global
  `0x6403b0`, absoluto `0x1806403b0` em win10); `BonsaiManager + 0x48` é o
  ponteiro para `NPCManager*` (CONFIRMED pelo construtor de `BonsaiManager`).
- **Evidência:** CONFIRMED via Ghidra MCP `list_functions`, `get_pseudocode_batch`
  e `get_hexdump` para as funções abaixo.

## Estrutura / offsets confirmados

### NPCManager

| Offset | Tipo | Descrição |
|---|---|---|
| `+0xb8` | lock | SRW lock usado em `init`/`update` |
| `+0xc0` | mapa | mapa/contêiner de NPCs indexado por `r::GlobalID` |
| `+0xe0` | `NPCData*` | ponteiro de dados do snapshot `std::vector<NPCData>` |
| `+0xe8` | `uint32` | contagem de entradas do snapshot |
| `+0xec` | `uint32` | capacidade do snapshot |
| `+0xf8` | `uint32` | campo de estado (zerado em `init`) |
| `+0x108` | ponteiro | nó sentinela da estrutura de mapa |
| `+0x110` | ponteiro | campo de mapa/iteração |
| `+0x118` | ponteiro | campo de mapa/iteração |
| `+0x128` | `float` | `1.0f` inicializado em `init` |

### NPCData (stride `0x90`)

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x00` | `r::GlobalID` | identidade do NPC |
| `+0x30` | `SIMDVector` | posição de mira (`updateAimPosition`) |
| `+0x64` | `bool` | `isAiming` (`updateIsAiming`) |
| `+0x70` | `bool` | `playerAimingAtAI` (`updatePlayerAimingAtAI`) |
| `+0x71` | `bool` | `playerShootingAtAI` (`updatePlayerShootingAtAI`) |
| `+0x80` / `+0x88` | vetor | vetor de combate (lido em `update`) |

### Nó do mapa interno

`getDataForGivenNPC` (`0x1800c7630`) localiza um nó do mapa em `this+0xc0` cuja
chave `r::GlobalID` fica em `node+0x20`, e copia o valor (`NPCData`) de
`node+0x30` para a saída.

## Métodos confirmados

| Método | Endereço (win10) | Descrição |
|---|---|---|
| `updateAimPosition(GlobalID const&, SIMDVector)` | `0x180011fb0` | grava `SIMDVector` em `NPCData+0x30` |
| `updateIsAiming(GlobalID const&, bool)` | `0x180012060` | grava bool em `NPCData+0x64` |
| `updatePlayerAimingAtAI(GlobalID const&, bool)` | `0x1800120e0` | grava bool em `NPCData+0x70` |
| `updatePlayerShootingAtAI(GlobalID const&, bool)` | `0x180012100` | grava bool em `NPCData+0x71` |
| `processFlowPins()` | `0x180012200` | registra metadados dos pinos de flow do NPCManager (health, faction, onNPCDead, coverData, entre outros) |
| `init()` | `0x1800c6a60` | inicializa lock, mapa e membros |
| `registerNPC(GlobalID const&)` | `0x1800c6bd0` | registra um NPC |
| `update(float)` | `0x1800c6ca0` | atualiza snapshot/estado dos NPCs |
| `getDataForGivenNPC(GlobalID const&, NPCData&) const` | `0x1800c7630` | busca e copia `NPCData` para um GlobalID |

Os updates acima chamam um helper de lookup (`FUN_180016020(this+0xc0)`) e
escrevem diretamente no campo correspondente do `NPCData`.

## Interpretação

- **CONFIRMED:** o engine mantém, por NPC, flags de "jogador está mirando" e
  "jogador está atirando", além de `isAiming` (mira do próprio NPC) e
  `aimPosition`.
- **CONFIRMED:** esses flags são atualizados por métodos explícitos
  (`updatePlayerAimingAtAI` / `updatePlayerShootingAtAI`) ligados ao fluxo de
  flow graph (pinos `m_in_func...` registrados em `processFlowPins`).
- **HYPOTHESIS:** o consumidor de `TargetPickerBalancedData`
  (`m_fPlayerAimingAtEntityMultiplier`) lê esse estado via `NPCManager`; o
  vínculo exato (quem chama os updates e em que momento) ainda precisa de
  validação em runtime.
- **NÃO CONFIRMADO:** o booleano exato do crosshair/reticle vermelho. Os flags
  do `NPCManager` são o candidato mais forte para "Jesse mirando em inimigo".

## Pendências

- Validar em runtime que `playerAimingAtAI` fica `true` no NPC sob a mira e
  volta a `false` ao sair.
- Encontrar os chamadores (flow nodes de conteúdo) de
  `updatePlayerAimingAtAI`/`updatePlayerShootingAtAI`.
- Wrapper read-only já implementado em `src/SDK/Game/AI/NPCManager.h`
  (`GetSnapshot`, `GetAimedNPCs`, `GetShotNPCs`, `GetCurrentAimedNPC`,
  `GetArchetypeName`, `GetCurrentAimedEnemy`); falta apenas validação em runtime
  em win10 e win7.
