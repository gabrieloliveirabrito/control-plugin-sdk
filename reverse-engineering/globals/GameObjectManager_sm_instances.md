# GameObjectManager_sm_instances

- **Símbolo:** `r::GameObjectManager::sm_instances`
- **Endereço:** `0x1805b4b78`
- **Tipo:** `GameObjectManager*[?]`
- **Programa:** coregame_rmdwin10_f.dll (`/CoreGameDX10`)
- **Evidência:** CONFIRMED via decompiled references

## Resumo

Array of GameObjectManager pointers indexed by network role. Referenced by Server/ClientPlayerController::getAvatarObject, TransformComponentState::notifyOfMove and getParentTransformComponent. Tables at manager+0x310 (pointer) and manager+0x100310 (generation, uint), index = uVar1 & 0x1ffff, generation = (uVar1 >> 0x11) & 0x3fff, uVar1 read from GlobalIDMap entry +0x28.
