# GameServerBase

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x180135b90`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode

## Resumo

Server base state machine. Exposes ServerGameSession via getGameSession (reads this+0xe8).

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `GameServerBase` | `0x180135b90` | constructor |
| `create` | `0x180135c40` | virtual void (StateMachineDefinition const&) |
| `destroy` | `0x180135c50` | virtual void () |
| `getGameSession` | `0x180135d20` | ServerGameSession* (); returns *(ServerGameSession**)(this+0xe8) |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0xe8` | `ServerGameSession*` | current server session |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
