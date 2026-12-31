# TargetPickerBalancedData (`content::TargetPickerBalancedData`)

## Resumo

Dados de pontuação ("balanced") usados por um target picker (contexto de IA/EQS) para escolher entre alvos com base em vários multiplicadores. Inclui campos explícitos para o jogador estar mirando ou atirando na entidade, o que confirma que o jogo mantém esse conceito para pontuação de alvos de IA.

- **Programa:** `coregame_rmdwin10_f.dll` (`/CoreGameDX10`)
- **Typename:** `content::TargetPickerBalancedData` (`vfunction1` em `0x1804061c0`; `vfunction2` em `0x1804061d0` faz CRC32)
- **Reader de propriedades:** `FUN_180463af0` (`0x180463af0`)
- **Evidência:** CONFIRMED via `ghidra_get_pseudocode_batch` em `0x180463af0` e `ghidra_get_pseudocode` em `0x1804061c0`/`0x1804061d0`; strings via `ghidra_search_strings`.

## Campos confirmados pelo reader `0x180463af0`

`param_1` é `float*` base do objeto; os offsets abaixo são a partir dessa base.

| Offset | Nome | Display name | Descrição |
|---|---|---|---|
| `+0x00` | `m_fTimeSinceLastHitCooldown` | Time Since Last Hit Cooldown | cooldown do último hit |
| `+0x04` | `m_fHaveBeenTargetingForSetTime` | Targeting Time Threshold | tempo que IA mira uma entidade antes de aplicar modificador |
| `+0x08` | `m_fEnemyHealthThreshold` | Enemy Health Threshold | threshold de vida do alvo |
| `+0x0c` | `m_iNumOfAIsTargetingEnemy` | Number Of AI Targeting Enemy Threshold | nº de IAs mirando o alvo |
| `+0x10` | `m_fEnemyDistanceThreshold` | Enemy Distance Threshold | threshold de distância |
| `+0x14` | `m_fEnemyHealthMultiplier` | Enemy Health Score Multiplier | multiplicador |
| `+0x18` | `m_fEnemyDistanceMultiplier` | Enemy Distance Score Multiplier | multiplicador |
| `+0x1c` | `m_fNumOfAITargetingMultiplier` | Number Of Enemies Targeting AI Score Multiplier | multiplicador |
| `+0x20` | `m_fHasLOSToEnemyMultiplier` | Has LOS To Enemy Score Multiplier | linha de visão |
| `+0x24` | `m_fIsTargetedByEnemyMultiplier` | Is Targeted By Enemy Score Multiplier | alvo sendo mirado por inimigo |
| `+0x28` | `m_fMaxTargetingTimeMultiplier` | Max Time To Target Enemy Score Multiplier | tempo máximo mirando |
| `+0x2c` | `m_fPlayerShootingAtEntityMultiplier` | Player Shooting At Enemy | jogador atirando no alvo |
| `+0x30` | `m_fPlayerAimingAtEntityMultiplier` | Player Aiming At Enemy | **jogador mirando no alvo** |
| `+0x34` | `m_fTimeSinceLastHitMultiplier` | Time Since Last Hit Cooldown Multiplier | multiplicador |
| `+0x38` | `m_fTargetSwitchingThresholdMultiplier` | SwitchingThreshold Multiplier | troca de alvo |
| `+0x3c` | `m_fCombatUpdateTime` | Combat Update Time | tempo de atualização em combate |
| `+0x40` | `m_fNonCombatUpdateTime` | Non Combat Update Time | tempo de atualização fora de combate |

Observação: os offsets em bytes são `0x2c` e `0x30` (float index 0xb e 0xc); o resumo anterior citava `+0xb`/`+0xc` como índices de float.

## Interpretação

- `m_fPlayerAimingAtEntityMultiplier` e `m_fPlayerShootingAtEntityMultiplier` provam que o jogo rastreia "jogador está mirando nesta entidade" e "jogador está atirando nesta entidade" ao pontuar alvos de IA.
- Isto é configuração de dados de comportamento (não o estado em si). O estado runtime (quem está mirando quem) é calculado pelo consumidor do picker e ainda não foi localizado nos DLLs.
- Reforça que a detecção de "mira em entidade" é viável no engine, mas o booleano exato que colore o crosshair de vermelho não apareceu em strings/funções de `coregame`/`ui`/`renderer`/`app`/`rl`/`expression` até o momento.

## Pendências
- Localizar o consumidor de `TargetPickerBalancedData` / teste EQS que preenche o estado "player aiming at entity".
- Validar em runtime se `m_in_vAimTarget` de `WeaponComponentState` ou o alvo do raycast do jogador pode ser lido diretamente.
