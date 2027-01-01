# 2026-12-31 — Alvo da mira (inimigo) e NPCManager

## Pergunta

Além da munição, é possível obter o inimigo / o que a Jesse está mirando?

## Resposta curta

- **Sim, há um caminho forte e confirmado estaticamente para "Jesse mirando em
  um NPC/inimigo":** `bonsai::NPCManager` mantém flags por NPC
  (`playerAimingAtAI` em `NPCData+0x70` e `playerShootingAtAI` em
  `NPCData+0x71`), atualizados por métodos explícitos. A validação em runtime
  ainda é necessária.
- **Lista de inimigos/arquetipos:** já existe caminho confirmado/validado para
  resolver arquétipos (`EntityState+0x80 -> GlobalIDMap -> EntityArchetype`) e
  catálogo estático de 97 arquétipos `ag\enemies\*` (`EnemyArchetypeID`).
- **"Inimigo mais próximo" ou "alvo do crosshair" pronto para uso:** não há SDK
  exposto; requer runtime validation do `NPCManager` ou hook/raycast.

## Evidências (Ghidra MCP, `bonsai_rmdwin10_f.dll`)

### NPCManager: flags de mira/tiro do jogador

| Função | Endereço | Efeito confirmado |
|---|---|---|
| `NPCManager::updatePlayerAimingAtAI(GlobalID const&, bool)` | `0x1800120e0` | `*(bool*)(lookup(this+0xc0)+0x70) = param_3` |
| `NPCManager::updatePlayerShootingAtAI(GlobalID const&, bool)` | `0x180012100` | grava bool em `NPCData+0x71` |
| `NPCManager::updateIsAiming(GlobalID const&, bool)` | `0x180012060` | grava bool em `NPCData+0x64` (mira do NPC) |
| `NPCManager::updateAimPosition(GlobalID const&, SIMDVector)` | `0x180011fb0` | grava `SIMDVector` em `NPCData+0x30` |

- `NPCManager::getDataForGivenNPC(GlobalID const&, NPCData&) const`
  (`0x1800c7630`) busca o nó no mapa em `this+0xc0` (chave em `node+0x20`,
  `NPCData` em `node+0x30`) e copia o registro.
- `NPCManager::processFlowPins` (`0x180012200`) registra os pinos de flow do
  gerenciador (health/faction/onNPCDead/coverData etc.).
- Snapshot `std::vector<NPCData>`: ponteiro em `NPCManager+0xe0`, contagem em
  `+0xe8`, capacidade em `+0xec`, stride `0x90`.
- Layout de `NPCData`: `+0x00` GlobalID, `+0x30` aimPosition, `+0x64` isAiming,
  `+0x70` playerAimingAtAI, `+0x71` playerShootingAtAI, `+0x80/+0x88` vetor de
  combate.

### Como chegar ao NPCManager

- `bonsai::BonsaiManager::sm_pInstance`: global RVA `0x6403b0`
  (absoluto `0x1806403b0` em win10), gravado no construtor
  `BonsaiManager::BonsaiManager` (`0x18009cc70`).
- `BonsaiManager::createInstance` (`0x18009d260`).
- `BonsaiManager + 0x48` é o ponteiro para `NPCManager*` (CONFIRMED pelo
  construtor/hexdump).
- As funções de update verificadas e `createInstance` existem também em
  `bonsai_rmdwin7_f.dll` nos mesmos endereços.

### Munição e arma (complemento à pergunta)

Confirmado em `coregame_rmdwin10_f.dll`:

| Função | Endereço | Retorno |
|---|---|---|
| `WeaponComponentState::getAmmoInClip()` | `0x180188c50` | `*(int*)(this+0x110)` |
| `WeaponComponentState::getAmmoCapacity()` | `0x180189680` | `*(int*)(*(long long*)(this+0x38)+0x10)` |
| `WeaponComponentState::processFlowPins()` | `0x180188cc0` | expõe `m_in_bShootInput`, `m_in_bAimDownInput`, `m_in_vNozzlePosition`, `m_in_vAimTarget`, `m_out_vFiredShotTarget`, etc. |
| `WeaponComponentState::getFlowNode()` | `0x180188c90` | retorna `this+0x178` |
| `WeaponComponentState::fireShot` | `0x1801ef8f0` | disparo |
| `WeaponComponentState::updateShooting` | `0x1801f02c0` | atualização de tiro |
| `WeaponComponentState::canShoot` | `0x1801ef8c0` | verificação de disparo |
| `WeaponComponentState::hasAmmo` | `0x1801efc40` | verificação de munição |

`WeaponComponentState::m_in_vAimTarget` e `m_out_vFiredShotTarget` são pontos 3D
de alvo de mira/tiro no flow graph da arma; são candidato secundário para obter
o alvo, mas o vínculo com a arma equipada do jogador ainda precisa de validação
em runtime.

### AimTargetComponentState / TargetPicker

- `AimTargetComponentState::getAimPoint` (`0x1800f68f0`) e
  `searchForBestTargetBone` (`0x1800f6a10`) calculam o ponto de mira do lado do
  alvo (osso), não selecionam o alvo atual do jogador.
- `TargetPickerBalancedData::m_fPlayerAimingAtEntityMultiplier` ("Player Aiming
  At Enemy", `+0x30`) e `m_fPlayerShootingAtEntityMultiplier` (`+0x2c`)
  confirmam que o jogo pontua alvos de IA conforme o jogador mira/atira neles.
- Não foi localizado em `coregame`/`ui`/`app`/`renderer`/`rl`/`expression` um
  símbolo/string de crosshair/reticle que exponha diretamente o booleano do
  crosshair vermelho.

### Caminho de resolução da arma e munição (CONFIRMED estaticamente, win10 + win7)

- `r::GameObjectState::getComponentByTypeId(state, typeId)` é chamado através do
  slot GOT em `coregame+0x5B4CC0` (win10) / `coregame+0x5B4CA0` (win7).
- `FUN_1800f0a30` (win10) / `FUN_1800f0810` (win7) resolvem uma consulta
  `{r::GlobalID em +0, typeId em +8}` para `ComponentStateBase*` via
  `GlobalIDMap` e tabela de entidades.
- O `GameObjectState*` dono de qualquer `ComponentStateBase` fica em
  `ComponentStateBase+0x28` (CONFIRMED pelos chamadores que passam esse valor
  para `getComponentByTypeId`).
- Equipamento da arma: `InventoryComponentState` guarda a consulta inline do
  item equipado em `+0x40` (`GlobalID`) e `+0x48` (`typeId`); `equipItem`
  verifica o mesmo padrão de helper. Resolvendo a consulta para
  `ItemComponentState*`, o dono em `+0x28` então recebe `WeaponComponentState`.
- TypeID statics (RVA win10 / win7):
  - `WeaponComponentState`: `0x1EED20` / `0x1EEA60`
  - `InventoryComponentState`: `0x13D160` / `0x13CF40`
  - `ItemComponentState`: `0x144610` / `0x1443F0`
  - `TransformComponentState`: `0x1BD0E0` / `0x1BCEC0`
- `WeaponComponentState` em win7 (`coregame_rmdwin7_f.dll`) tem o mesmo
  comportamento e os mesmos offsets de campo da versão win10 (`+0x38`, `+0x60`,
  `+0x110`, dono `+0x28`); `getAmmoInClip` não existe como símbolo em win7, mas
  a leitura direta de `+0x110` e `*(+0x38)+0x10` usa os offsets compartilhados
  confirmados.
- `m_in_vAimTarget` em `WeaponComponentState+0x60` segue o padrão de valor de
  input pin `*(T**)(state + pinOffset)`: o campo guarda um ponteiro para o
  `Vector3` do pino. A leitura em runtime do valor permanece INFERRED até ser
  observada em jogo.

### Implementação no SDK (2026-12-31)

- `CoreGame`: detecção de variante (`coregame_rmdwin10_f.dll` /
  `coregame_rmdwin7_f.dll`), resolução de RVA, `CallGetTypeIdStatic`,
  `GetComponentByTypeId` (via GOT), `ResolveComponentStateFromGlobalId` e
  `GetOwnerGameObjectState`.
- `PlayerWeapon`: obtém o `WeaponComponentState` do avatar e, como fallback,
  pelo item equipado no inventário; expõe `GetAmmo`, `GetAmmoInClip`,
  `GetAmmoCapacity`, `HasAmmo` e `GetAimTarget`.
- `NPCManager`: lê o snapshot diretamente, expõe `GetSnapshot`, `GetAimedNPCs`,
  `GetShotNPCs`, `GetCurrentAimedNPC`, `GetArchetypeName` (via coregame +
  `EntityArchetype`) e `GetCurrentAimedEnemy`.
- `EnemyArchetypeID`: catálogo completo com os 97 GlobalIDs únicos da TSV.
- Ainda não houve validação em runtime de nenhum desses wrappers.

## Classificação

- **CONFIRMED:** existência e efeito dos métodos/flags do `NPCManager` e layout
  de `NPCData`; existência dos métodos de munição e pinos de arma.
- **CONFIRMED:** `BonsaiManager::sm_pInstance` e `BonsaiManager+0x48 ->
  NPCManager*`; catálogo estático de inimigos e resolução de nomes de arquétipo.
- **HYPOTHESIS:** `playerAimingAtAI` é o estado que alimenta o picker de IA e/ou
  o feedback de mira no inimigo; falta confirmar em runtime e localizar os
  chamadores dos updates.
- **UNKNOWN:** booleano exato do crosshair vermelho; alvo exato de um raio de
  câmera; se `m_in_vAimTarget` já contém um ponto do inimigo em vez de um ponto
  de mundo.

## Próximos passos

1. Em runtime, localizar `BonsaiManager::sm_pInstance` e `NPCManager`, iterar o
   snapshot em `+0xe0` (stride `0x90`) e logar GlobalID + flags `+0x64/+0x70/+0x71`
   enquanto Jesse mira/atira em um inimigo.
2. Confirmar que `playerAimingAtAI` muda para `true` no NPC sob a mira e
   correlacionar com o nome do arquétipo via `GlobalIDMap`/`EntityArchetype`.
3. Se necessário, hookar `updatePlayerAimingAtAI`/`updatePlayerShootingAtAI`
   (win10 e win7) para capturar o GlobalID exato no momento da atualização.
4. Só então expor API read-only no SDK.
