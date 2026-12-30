# ClientGameSession

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1800ff9a0`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode

## Resumo

Client-side game session. Holds the ClientPlayerController pointer at +0x6d0.

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `ClientGameSession` | `0x1800ff9a0` | constructor |
| `getPlayerController` | `0x180042840` | ClientPlayerController* (); returns *(ClientPlayerController**)(this+0x6d0) |
| `avatarObjectSet` | `0x180100470` | void (GlobalID const&) |
| `update` | `0x1800fff00` | void (float) |
| `clientLoadingComplete` | `0x1800fffe0` | void (); iterates SessionSingletonComponentState list and calls setGameSession(this) on each |
| `isAvatarSelectionFinished` | `0x180042850` | bool () const |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x6d0` | `ClientPlayerController*` | player controller |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
