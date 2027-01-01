# WeaponComponentState (`coregame::WeaponComponentState`)

## Resumo

Component state da arma. `processFlowPins` registra os pinos de flow graph usados pela arma, incluindo entrada de mira (`m_in_bAimDownInput`), alvo de mira (`m_in_vAimTarget`, Vector3) e saída do alvo do disparo (`m_out_vFiredShotTarget`, Vector3). `getFlowNode` retorna `this+0x178`.

- **Programa:** `coregame_rmdwin10_f.dll` (`/CoreGameDX10`)
- **Evidência:** CONFIRMED via `ghidra_get_pseudocode_batch` em `0x180188cc0` (`processFlowPins`) e `0x180188c90` (`getFlowNode`), e `ghidra_search_strings` para nomes de pinos.

## Pinos de flow confirmados (`processFlowPins` `0x180188cc0`)

| Pino | Direção/Tipo (inferido do nome) | Notas |
|---|---|---|
| `m_in_bShootInput` | bool | input de disparo |
| `m_in_bAimDownInput` | bool | input de mira (ADS/aim down) |
| `m_in_vAimTarget` | Vector3 | alvo de mira da arma |
| `m_in_vNozzlePosition` | Vector3 | posição do cano |
| `m_out_vFiredShotTarget` | Vector3 | alvo do tiro disparado |
| `m_out_vNozzlePosition` | Vector3 | posição do cano na saída |
| `m_in_funcReload` | function | reload |
| `m_out_funcOnShotFired` | function | callback de disparo |
| `m_out_funcOnMuzzleFlash` | function | callback de muzzle flash |

## Métodos confirmados

| Método | Endereço | Descrição |
|---|---|---|
| `processFlowPins` | `0x180188cc0` | registra metadados dos pinos de flow da arma |
| `getFlowNode` | `0x180188c90` | retorna `&this->offset_0x178` como `r::FlowNode*` |
| `getAmmoInClip` | `0x180188c50` | retorna `*(int*)(this+0x110)` |
| `getAmmoCapacity` | `0x180189680` | retorna `*(int*)(*(long long*)(this+0x38)+0x10)` |
| `fireShot` | `0x1801ef8f0` | executa o disparo |
| `updateShooting` | `0x1801f02c0` | atualização de tiro |
| `canShoot` | `0x1801ef8c0` | verifica se pode disparar |
| `hasAmmo` | `0x1801efc40` | verifica se há munição |

### Munição (CONFIRMED via Ghidra em 2026-12-31)

- `getAmmoInClip` (`0x180188c50`) lê o inteiro em `this+0x110`.
- `getAmmoCapacity` (`0x180189680`) lê `*(int*)(*(long long*)(this+0x38)+0x10)`
  (capacidade obtida indiretamente via ponteiro em `this+0x38`).
- Wrapper read-only no SDK: `PlayerWeapon` (`src/SDK/Game/Player/PlayerWeapon.h`),
  que resolve o estado da arma do avatar (fallback pelo item equipado do
  inventário) e expõe munição e `m_in_vAimTarget` (este último ainda pendente
  de validação em runtime). Veja a investigação
  `reverse-engineering/investigations/2026-12-31-aim-target-and-npc-manager.md`.

## Interpretação

- `m_in_vAimTarget` é um ponto 3D de alvo de mira já resolvido pelo jogo e alimentado no flow graph da arma; é um forte candidato para leitura indireta do alvo atual (via flow node/estado em runtime), mas o vínculo exato com o jogador (qual componente é a arma equipada) ainda precisa de validação em runtime.
- O nome do pino é `AimTarget`, não "player aiming at entity"; o booleano de crosshair vermelho não foi localizado em strings de código.

## Pendências
- Validar em runtime que `PlayerWeapon` resolve o `WeaponComponentState` do
  jogador e que `GetAmmo`/`HasAmmo` refletem os valores em jogo.
- Confirmar em runtime a leitura de `m_in_vAimTarget` em `+0x60` (ponteiro para
  o `Vector3` do pino) e correlacioná-lo com o GlobalID da entidade sob a mira.
