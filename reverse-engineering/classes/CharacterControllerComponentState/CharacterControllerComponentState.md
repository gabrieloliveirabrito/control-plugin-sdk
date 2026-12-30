# CharacterControllerComponentState

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1800c0fe0`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode / get_class_info

## Resumo

Character controller physics component state (Jesse uses this). Flow pin m_in_funcTeleport invokes private teleport(SIMDTransform), which calls physics::CharacterController::teleportAbsolute on the instantiated component's CharacterController* at instance+0x20. Physical/interpolated transform is stored at +0x1e0..0x21c; fixTransform moves it via moveAbsolute.

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `teleport` | `0x1800c1d90` | private void (SIMDTransform); gets ComponentBase instance, calls physics::CharacterController::teleportAbsolute(*(instance+0x20), transform) |
| `fixTransform` | `0x1800c1ce0` | private void (); reads this+0x1e0..0x1fc, calls physics::CharacterController::moveAbsolute(*(instance+0x20), transform) |
| `snapTransformSet` | `0x1800c1d60` | void () |
| `setKeyframed` | `0x1800c1cd0` | void (bool); writes flag at +0x220 |
| `reset` | `0x1800c1de0` | void () |
| `enableCollisions` | `0x1800c1dd0` | void () |
| `processFlowPins` | `0x1800bfb00` | static void (); pins m_in_tWorldTransform, m_in_tRequestedMovement, m_in_funcTeleport->teleport, m_in_funcEnableCollisions->enableCollisions, m_in_bSnapTransform->snapTransformSet, m_out_funcTeleport, m_out_funcSetWorldTransform, m_out_vVelocity, m_out_vGroundVelocity, m_out_fCapsuleHeight, m_out_funcOnTouch |
| `getInterpolatedTransform` | `0x1800c2cd0` | CharacterControllerComponent method; reads state+0x1e0 transform |
| `getTypeIDStatic` | `0x1800c0940` | uint () |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x1e0..0x21c` | `SIMDTransform` | current physical/interpolated transform (quat +0x1e0..0x1ec, pos +0x1f0..0x1fc) |
| `+0x220` | `bool` | keyframed flag (set by setKeyframed) |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.
