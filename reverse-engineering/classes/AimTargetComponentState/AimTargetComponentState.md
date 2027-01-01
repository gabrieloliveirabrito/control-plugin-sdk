# AimTargetComponentState (`coregame::AimTargetComponentState`)

## Resumo

Component state preso a entidades alvo (template `EntityComponentStateT<content::AimTargetComponent>`). Calcula um ponto de mira (`Vector3`) sobre um osso do alvo usando pesos de ossos configuráveis (`C_head_JNT`, `C_body_JNT`) e uma transformação de referência. É a noção de "onde mirar nesta entidade" do lado do alvo.

- **Programa:** `coregame_rmdwin10_f.dll` (`/CoreGameDX10`)
- **Tipo:** `coregame::AimTargetComponentState` (confirmado via `getTypeNameStatic` em `0x1800f63f0`)
- **Endereço base (ctor):** `0x1800f6150`
- **Evidência:** CONFIRMED via `ghidra_search_functions`, `ghidra_get_pseudocode_batch` em `0x1800f68f0`, `0x1800f6a10`, `0x1800f6e70`, `0x1800f6a00`

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `AimTargetComponentState` | `0x1800f6150` | construtor |
| `getAimPoint` | `0x1800f68f0` | `m::Vector3` getAimPoint(const Matrix4x3&) const; usa `BoneStorage*` em `this+0x120`, transform em `this+0x110`, índice de osso cacheado em `this+0x38`; se cache==`0xffffffff`, chama `searchForBestTargetBone` |
| `searchForBestTargetBone` | `0x1800f6a10` | escolhe o osso com maior pontuação de alinhamento angular (peso do osso em `entry+0x40`) |
| `initBoneWeights` | `0x1800f6e70` | inicializa a tabela de pesos de ossos; registra `C_head_JNT` e `C_body_JNT` com peso `1.0` |
| `clearAimPoint` | `0x1800f6a00` | grava `0xffffffff` em `this+0x38` (invalida o osso cacheado) |
| `getTypeNameStatic` | `0x1800f63f0` | retorna `"coregame::AimTargetComponentState"` |
| `getTypeIDStatic` | `0x1800f6460` | CRC32 do typename via `r::makeStringCRC32` |
| `processFlowPins` | `0x1800f60b0` | registra pinos de flow graph: `m_in_tWorldTransform`, `m_in_pBoneStorage` |
| `getFlowNode` | (virtual) | expõe o flow node do componente |

## Campos / offsets confirmados

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x38` | `uint32` | índice do osso alvo cacheado; `0xffffffff` = sem alvo/limpo (`clearAimPoint`) |
| `+0x110` | `Matrix4x3` | transform usada para converter posição do osso (pin `m_in_tWorldTransform`) |
| `+0x120` | `puppet::BoneStorage*` | bone storage do alvo (pin `m_in_pBoneStorage`) |
| `+0xc0..` | `r::String` | nome/chave de configuração de pesos de osso (usado em `initBoneWeights`) |
| `+0x108` | ponteiro | array de entradas de peso de osso (stride `0x48`) |
| `+0xb8` | `int64` | quantidade de entradas na tabela de pesos de osso |

## Interpretação

- O estado `AimTargetComponentState` pertence à entidade que PODE ser mirada (alvo) e fornece o ponto de mira para sistemas que precisam mirar nela (ex.: lock-on/launch, IA, etc.).
- Não é, por si só, um booleano "jogador está mirando nela"; é o ponto de mira do alvo.
- Evidência correlata: `content::TargetPickerBalancedData` possui `m_fPlayerAimingAtEntityMultiplier` ("Player Aiming At Enemy"), provando que o jogo pontua alvos de IA conforme o jogador está mirando neles (ver `TargetPickerBalancedData.md`).

## Referências
- `coregame::WeaponComponentState` (pinos de mira/tiro do jogador/arma)
- `content::TargetPickerBalancedData` (multiplicador "Player Aiming At Enemy")
- `bonsai::NPCManager` (`NPCData+0x70` playerAimingAtAI / `+0x71` playerShootingAtAI)

## Nota de verificação (2026-12-31)

Uma leitura posterior do decompilado de `getAimPoint` sugeriu offsets
`+0x118`/`+0x128`/`+0x40` (em vez de `+0x110`/`+0x120`/`+0x38`) para
transform/BoneStorage/índice de osso. Os offsets da tabela acima devem ser
reconfirmados no Ghidra antes de qualquer uso em runtime.
