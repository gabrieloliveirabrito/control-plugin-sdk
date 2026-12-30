# SIMDTransform

- **Tamanho:** 32 bytes
- **Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)
- **Evidência:** CONFIRMED via ghidra_get_pseudocode

## Resumo

32-byte transform: 4-float rotation quaternion at offsets 0x00..0x0f, 4-float position at offsets 0x10..0x1f. Confirmed by TransformComponentState::setLocalTransform/setWorldTransform comparisons and EntityState::getTransform output.

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `0x00` | `float[4]` | rotation quaternion (x,y,z,w) |
| `0x10` | `float[4]` | position (x,y,z, w unused=0) |
