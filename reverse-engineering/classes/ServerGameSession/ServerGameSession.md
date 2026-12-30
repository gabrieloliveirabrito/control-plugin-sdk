# ServerGameSession

**Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)  
**Endereço:** `0x18019b130`  
**Evidência:** CONFIRMED via ghidra_get_pseudocode / get_class_info

## Resumo

Server-side game session. Owns the player array and exposes avatar accessors. getSinglePlayerAvatarObject returns the Jesse EntityState* in single-player (requires *(int*)(this+0xa8)==0 and player count at this+0x678==1).

## Métodos

| Método | Endereço | Descrição |
|---|---|---|
| `ServerGameSession` | `0x18019b130` | constructor(GameSessionParameters const&, GameServerBase*); stores GameServerBase* at +0x668, zeroes player array +0x670 and count +0x678 |
| `getSinglePlayerAvatarObject` | `0x18019bd50` | EntityState* (); if *(int*)(+0xa8)==0 && *(int*)(+0x678)==1 returns ServerPlayerController::getAvatarObject(*(ServerPlayerController**)(*(long long*)(+0x670)+8)) else nullptr |
| `getAvatarObject` | `0x18019bd80` | EntityState* getAvatarObject(int clientIndex); iterates Player array (+0x670, stride 0x78, count +0x678), matches *(int*)entry==clientIndex, calls ServerPlayerController::getAvatarObject(*(ServerPlayerController**)(entry+8)) |
| `getAvatarController` | `0x18019be70` | ServerPlayerController* (EntityState*); returns controller whose getAvatarObject()==param |
| `getPlayerController` | `0x18019c710` | ServerPlayerController* getPlayerController(int clientIndex); scans Player array stride 0x78, returns *(ServerPlayerController**)(entry+8) |
| `getPlayerByIndex` | `0x18019cbc0` | Player* (int clientIndex); scans Player array stride 0x78, returns entry or nullptr |
| `getPlayerCount` | `0x18019c750` | int (); returns *(int*)(this+0x678) |
| `requestAvatarObject` | `0x18019c3b0` | void (GlobalID const&) |
| `trySelectAvatar` | `0x18019c8f0` | bool (int) |
| `refreshAvatars` | `0x18019cb80` | void () |
| `serverLoadingComplete` | `0x18019bb20` | void (); iterates SessionSingletonComponentState list (FUN_180101050) and calls setGameSession(this) on each; also wires flow connections |
| `update` | `0x18019b6f0` | void (float) |

## Campos

| Offset | Tipo | Descrição |
|---|---|---|
| `+0xa8` | `int` | checked ==0 by getSinglePlayerAvatarObject (single-player flag); semantic name UNKNOWN |
| `+0x668` | `GameServerBase*` | owning server base |
| `+0x670` | `Player*` | array of Player structs, stride 0x78; entry+0x00 clientIndex (int), entry+0x08 ServerPlayerController* |
| `+0x678` | `int` | player count |

## Referências
- Ghidra MCP (`grep`/decompilação) em `/CoreGameDX10`.

## Consumo na SDK
- `src/SDK/Game/Player/PlayerAvatar.cpp` resolve `s_pGameServerBase` (RVA `0x89D798`), le `ServerGameSession*` em `+0xE8` e usa `getSinglePlayerAvatarObject` (RVA `0x19BD50`) com fallback pelo array de players (`+0x670`, stride `0x78`) e `ServerPlayerController::getAvatarObject` (RVA `0x1A28C0`).
- `serverLoadingComplete` (RVA `0x19BB20`) e usado como alvo do hook MinHook (`Hook` wrapper) para cachear a sessao em runtime. Evidencia de runtime ainda pendente (`HYPOTHESIS` ate validar em jogo).
