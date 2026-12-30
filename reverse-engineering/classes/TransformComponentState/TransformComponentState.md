# TransformComponentState

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x1801bd540`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode / get_class_info

## Resumo

Entity transform component state. Local transform at +0x60/+0x70, world transform at +0xc0/+0xd0. Public teleport(old,new) updates previous/world transform and fires the m_out_funcTeleport flow output pin (this+0x168). setLocalTransform and setWorldTransform update transforms and mark network dirty.

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `TransformComponentState` | `0x1801bd540` | constructor |
| `getWorldPosition` | `0x1801bda70` | SIMDVector (); returns this+0xd0 (4 floats, w unused) |
| `getWorldRotation` | `0x1801bda80` | SIMDQuaternion (); returns this+0xc0 (4 floats) |
| `getLocalPosition` | `0x1801bda90` | SIMDVector (); returns this+0x70 |
| `getLocalRotation` | `0x1801be550` | SIMDQuaternion (); returns this+0x60 |
| `teleport` | `0x1801be560` | public void (SIMDTransform old, SIMDTransform new); increments byte +0x180, setPreviousWorldTransform(old), setWorldTransform(new), fires flow output handle at +0x168 with new transform (FUN_18003a070) |
| `setLocalTransform` | `0x1801be5e0` | public void (SIMDTransform); updates local + world (recomputed via parent at +0x40), fires data-change flow, notifyOfMove, setDirtyNetworkState |
| `setWorldTransform` | `0x1801be900` | private void (SIMDTransform); writes local + world transforms, fires data-change flow, notifyOfMove, setDirtyNetworkState |
| `setPreviousWorldTransform` | `0x1801beb40` | public void (SIMDTransform) |
| `handleTeleport` | `0x1801bdaa0` | public void (float x, float y, float z, float yaw); builds quaternion from yaw and calls setPreviousWorldTransform/setWorldTransform + fires flow output +0x168 |
| `handleTeleportTo` | `0x1801bdb90` | public void (GameObjectState*); copies target transform and teleports |
| `handleSetPosition` | `0x1801bdee0` | public void (GameObjectState*, bool, bool, float) |
| `onTeleportCounterChanged` | `0x1801be050` | private void (); sets byte flag at +0x181 |= 1 |
| `notifyOfMove` | `0x1801bf0c0` | private void (); forwards move notifications per network role using &GameObjectManager::sm_instances |
| `getParentTransformComponent` | `0x1801bed70` | TransformComponentState* () const |
| `getTypeIDStatic` | `0x1801bd0e0` | uint (); CRC32 of class name, cached in DAT_1808ac08c |
| `processFlowPins` | `0x1800333a0` | static void (); registers m_in_tParentTransform, m_out_tLocalTransform, m_out_tWorldTransform, m_in_funcSetLocalTransform -> setLocalTransform, m_in_funcSetWorldTransform -> setWorldTransform, m_in_funcTeleport -> teleport, m_out_funcTeleport |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0x40` | `TransformComponentState*` | parent transform pointer used in local/world math |
| `+0x60` | `float[4]` | local rotation quaternion |
| `+0x70` | `float[4]` | local position |
| `+0xc0` | `float[4]` | world rotation quaternion |
| `+0xd0` | `float[4]` | world position |
| `+0x168` | `IndirectedHandle` | flow output pin handle fired on teleport (FUN_18003a070) |
| `+0x178` | `GlobalID` | parent GlobalID (used by getParentTransformComponent) |
| `+0x180` | `byte` | teleport counter (incremented by teleport/handleTeleport) |
| `+0x181` | `byte` | flag set by onTeleportCounterChanged (|=1) |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.

## Consumo na SDK
- `src/SDK/Game/Player/PlayerAvatar.cpp` obtem o componente via `getTypeIDStatic` (RVA `0x1BD0E0`) + GOT `getComponentByTypeId` (RVA `0x5B4CC0`).
- Leitura direta dos offsets confirmados: local `+0x60`/`+0x70`, world `+0xC0`/`+0xD0`.
- Movimento/rotacao usa `teleport` (RVA `0x1BE560`, RCX=this, RDX=old*, R8=new*) e `handleTeleport` (RVA `0x1BDAA0`, RCX=this, XMM1..XMM3=x/y/z, yaw no stack). A notificacao de fisica via pinos de fluxo continua `INFERRED`.
