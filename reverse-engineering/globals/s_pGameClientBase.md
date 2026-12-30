# s_pGameClientBase

- **Símbolo:** `coregame::GameHelper::s_pGameClientBase`
- **Endereço:** `0x18089d7a0`
- **Tipo:** `GameClientBase*`
- **Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)
- **Evidência:** CONFIRMED write/read addresses via ghidra_get_xrefs_to

## Resumo

Global client base pointer. Written by GameHelper::setGameClientBase (0x180051c80). Read by GameHelper::saveGame (0x1800ddaec). Not directly confirmed populated in single-player, but paired with s_pGameServerBase.
