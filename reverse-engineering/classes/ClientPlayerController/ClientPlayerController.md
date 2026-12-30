# ClientPlayerController

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1801119f0`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode

## Resumo

Client-side per-player controller. Resolves the avatar GlobalID stored at +0x60 (same GameObjectManager indirection as server side).

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `getAvatarObject` | `0x1801119f0` | EntityState* (); same lookup as ServerPlayerController::getAvatarObject using GlobalID at +0x60 |
| `requestAvatarObject` | `0x180111950` | void (GameObjectState const&) |
| `requestClearAvatarObject` | `0x1801119e0` | void () |
| `avatarObjectSet` | `0x180111ab0` | void (GlobalID const&, bool) |
| `avatarObjectCleared` | `0x180111cd0` | void (GlobalID const&) |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x58` | `ClientGameSession*` | back-pointer to owning session (set from session) |
| `+0x60` | `GlobalID` | avatar entity GlobalID |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
