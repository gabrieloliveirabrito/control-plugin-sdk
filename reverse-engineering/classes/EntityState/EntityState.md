# EntityState

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1801279d0`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode / get_class_info

## Resumo

Base entity state. getTransform returns the TransformComponentState* via r::GameObjectState::getComponentByTypeId(this, TransformComponentState::getTypeIDStatic()) with a fallback to a raw transform at *(this+0x38)+0xb0..0xdc. Vtable exposes getTransform/getPosition/setTransform.

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `EntityState` | `0x1801279d0` | constructor |
| `getTransform` | `0x180127bc0` | virtual Matrix4x3 getTransform() const; resolves TransformComponentState by type id; fallback reads *(this+0x38)+0xb0..0xdc |
| `instantiate` | `0x180127a60` | GameObject* () |
| `safeCast` | `0x18000f230` | EntityState* (void*) |
| `getTypeIDStatic` | `0x180127570` | uint () |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `vtable+0x290` | `getTransform` | virtual getTransform |
| `vtable+0x298` | `getPosition` | virtual getPosition (Vector3) |
| `vtable+0x2a0` | `getCurrentTime` | virtual float () |
| `vtable+0x2a8` | `setTransform` | virtual setTransform (thunk 0x1805685db JMP [0x1805b5528] to rl implementation) |
| `vtable+0x2e8` | `getCustomTags` | virtual getCustomTags |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
