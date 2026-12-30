# CharacterStatusComponentState

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1800c7ec0`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode / get_class_info

## Resumo

Character status component state exposing position/velocity used by gameplay (e.g. aiming).

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `getPosition` | `0x1800c7d30` | SIMDVector (); reads *(this+0x70)+0x10/+0x18 |
| `getVelocity` | `0x1800c7d20` | SIMDVector (); reads *(this+0x60) |
| `getPredictedPosition` | `0x1800c8ae0` | SIMDVector () |
| `IsCrouching` | `0x1800c7d40` | bool () |
| `getTypeIDStatic` | `0x1800c8390` | uint () |
| `processFlowPins` | `0x1800c7da0` | static void () |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x60` | `pointer` | velocity source pointer |
| `+0x70` | `pointer` | position source pointer (+0x10 / +0x18) |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
