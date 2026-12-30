# s_pGameServerBase

- **Símbolo:** `coregame::GameHelper::s_pGameServerBase`
- **Endereço:** `0x18089d798`
- **Tipo:** `GameServerBase*`
- **Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)
- **Evidência:** CONFIRMED (write at 180051c70; reads at 1800ac8b4/1800ac92b/1800ddab3/1800ddb43; GameWindow::handleAppEvent decompiled)

## Resumo

Global server base pointer. Written by GameHelper::setGameServerBase (0x180051c70). Read by GameWindow::handleAppEvent (0x1800ac8b4/0x1800ac92b), GameHelper::setGamePaused (0x1800ddb43) and GameHelper::saveGame (0x1800ddab3). handleAppEvent checks *(s_pGameServerBase+0xe8)!=0 before ServerGameSession::requestPauseGame, confirming it is alive and backed by a ServerGameSession at runtime.
