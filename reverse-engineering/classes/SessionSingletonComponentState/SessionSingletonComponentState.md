# SessionSingletonComponentState

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1800b1880`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode / get_class_info

## Resumo

Per-session singleton component state. setGameSession stores GameSession* at +0x78 and registers onAvatarSet/onAvatarCleared callbacks; onAvatarSet/onAvatarCleared only fire flow events (do not store the avatar pointer).

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `SessionSingletonComponentState` | `0x1800b1880` | constructor |
| `setGameSession` | `0x1800b1ac0` | void (GameSession*); stores pointer at +0x78, registers/unregisters callbacks onClientConnected/onClientDisconnected/onAvatarSet/onAvatarCleared/onPlayerNameSet |
| `onAvatarSet` | `0x1800b1d30` | private void (int, EntityState*); fires flow output at +0x5c |
| `onAvatarCleared` | `0x1800b1d60` | private void (int); fires flow output at +0x64 |
| `getTypeIDStatic` | `0x1800b1610` | uint () |
| `processFlowPins` | `0x1800b1160` | static void () |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x78` | `GameSession*` | bound session |
| `+0x5c` | `flow output` | onAvatarSet output |
| `+0x64` | `flow output` | onAvatarCleared output |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
