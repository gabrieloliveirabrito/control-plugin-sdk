# ServerGameSession.Player

- **Tamanho:** 120 bytes
- **Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)
- **Evidência:** CONFIRMED via ghidra_get_pseudocode (stride 0x78 / 0x1e ints)

## Resumo

Entry of the ServerGameSession player array (+0x670).

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `0x00` | `int` | client index (matched by getAvatarObject/getPlayerController/getPlayerByIndex) |
| `0x08` | `ServerPlayerController*` | player controller |
