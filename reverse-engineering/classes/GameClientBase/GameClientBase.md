# GameClientBase

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x180135140`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode

## Resumo

Client base state machine. Exposes ClientGameSession via getGameSession (reads this+0x140).

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `GameClientBase` | `0x180135140` | constructor |
| `create` | `0x1801353e0` | virtual void (StateMachineDefinition const&) |
| `getGameSession` | `0x180135570` | ClientGameSession* (); returns *(ClientGameSession**)(this+0x140) |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x140` | `ClientGameSession*` | current client session |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
