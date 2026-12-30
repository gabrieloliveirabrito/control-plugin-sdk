# ServerPlayerController

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1801a28c0`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode

## Resumo

Server-side per-player controller. Resolves the avatar GlobalID stored at +0x78 through r::GlobalIDMap and r::GameObjectManager::sm_instances.

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `getAvatarObject` | `0x1801a28c0` | EntityState* (); validates GlobalID at +0x78 (mask 0x3fff), resolves via r::GlobalIDMap::getPointer, uses generation/index tables in GameObjectManager to return EntityState* |
| `setAvatarObject` | `0x1801a2600` | void (GameObjectState const&) |
| `clearAvatarObject` | `0x1801a2810` | void () |
| `refreshAvatarObject` | `0x1801a2980` | void () |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x78` | `GlobalID` | avatar entity GlobalID |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
