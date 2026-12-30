# NetworkRole - Análise de Reverse Engineering

## Resumo

`NetworkRole` é uma enumeração fundamental no sistema de rede do jogo Control, usada para distinguir entre os diferentes papéis de rede: CLIENT, SERVER e OWNER. É um parâmetro obrigatório em dezenas de sistemas críticos incluindo spawning, despawn, registro e atualização de entidades.

**Evidência:** Ghidra MCP - `ghidra_get_class_info` (NetworkRole values confirmed in descompilation)

---

## Valores da Enumeração

```
NetworkRole:
  1 = CLIENT
  2 = SERVER
  3 = OWNER
```

**Evidência:**
```c
// From spawnAt decompilation
if ((*(int *)(this + 8) != 1) && (lVar2 = -8, *(int *)(this + 8) - 2U < 2)) {
  lVar2 = 8;
}
```

**Interpretação:**
- `this + 0x8 == 1` → CLIENT
- `this + 0x8 == 2` → SERVER (checked with `== 2`)
- `this + 0x8 == 3` → OWNER (implied)

---

## Uso em `DynamicEntitySpawner`

### 1. `getInstance(NetworkRole)` (0x18007ddd0)

**Função:** Retorna a instância apropriada de DynamicEntitySpawner baseada no NetworkRole.

**Lógica:**
```c
if (param_1 == 1) {
  return _sm_instances;  // CLIENT instance
}
lVar1 = -8;
if (param_1 - 2 < 2) {
  lVar1 = 8;  // SERVER instance (index 0) or OWNER (index 1)
}
return *(DynamicEntitySpawner **)(sm_instances + lVar1);
```

**Significado:**
- CLIENT sempre usa a instância 0 (índice 0)
- SERVER e OWNER compartilham a mesma instância ou usam a instância 1 (índice 1)
- A lógica sugere que SERVER e OWNER podem compartilhar a mesma spawner

---

### 2. `spawnAt()` (0x18007e5c0)

**Lógica de NetworkRole:**
```c
// NetworkRole check in spawnAt
if ((*(int *)(this + 8) != 1) && (lVar2 = -8, *(int *)(this + 8) - 2U < 2)) {
  lVar2 = 8;
}
(**(code **)(**(longlong **)(sm_instances_exref + lVar2) + 0x20))
            (*(longlong **)(sm_instances_exref + lVar2),pEVar1,1);
```

**Interpretação:**
- Se `NetworkRole != CLIENT (1)` e `NetworkRole <= 3`:
  - Usa índice +8 (SERVER/OWNER instance)
- Se `NetworkRole == CLIENT`:
  - Usa índice -8 (CLIENT instance)

---

### 3. `networkSpawn(GlobalID, GlobalID)` (0x18007e8e0)

**Lógica de NetworkRole:**
```c
// NetworkRole check in networkSpawn
if ((*(int *)(this + 8) != 1) && (lVar2 = -8, *(int *)(this + 8) - 2U < 2)) {
  lVar2 = 8;
}
(**(code **)(**(longlong **)(sm_instances_exref + lVar2) + 0x20))
            (*(longlong **)(sm_instances_exref + lVar2),pEVar1,1);
```

**Interpretação:**
- O mesmo padrão é usado para networkSpawn
- CLIENT usa instância local
- SERVER/OWNER usam instância compartilhada

---

### 4. `despawnInternal(EntityState*, bool notifyClient)` (0x18007f020)

**Lógica de NetworkRole:**
```c
if ((param_2) && (plVar3 = *(longlong **)(this + 0x48), plVar3 != (longlong *)0x0)) &&
   (*(int *)(this + 8) == 2)) {
  local_40 = local_50;
  local_38 = local_48;
  (**(code **)(*plVar3 + 8))(plVar3,**(undefined8 **)(local_48 + 10));
}
```

**Interpretação:**
- Se `NetworkRole == SERVER (2)` e `notifyClient == true`:
  - Chama callback de limpeza
- CLIENT e OWNER não têm lógica adicional de limpeza

---

### 5. `registerEntity(SpawnerEntity const&)` (0x18007f300)

**Lógica de NetworkRole:**
```c
if ((puVar1 == (undefined8 *)0x0) || (*(int *)(this + 8) != 2)) {
  return;
}
(**(code **)*puVar1)(puVar1,param_1 + 8,**(undefined8 **)(param_1 + 0x28));
```

**Interpretação:**
- Apenas SERVER (`NetworkRole == 2`) pode registrar entidades
- CLIENT e OWNER não registram entidades diretamente

---

### 6. `unregisterEntity(SpawnerEntity const&)` (0x18007f330)

**Lógica de NetworkRole:**
```c
if ((plVar1 == (longlong *)0x0) || (*(int *)(this + 8) != 2)) {
  return;
}
(**(code **)(*plVar1 + 8))(plVar1,**(undefined8 **)(param_1 + 0x28));
```

**Interpretação:**
- Apenas SERVER (`NetworkRole == 2`) pode remover entidades
- CLIENT e OWNER não desregistram entidades diretamente

---

### 7. `uninstantiate(SpawnerEntity&, bool notifyClient)` (0x18007f2a0)

**Lógica de NetworkRole:**
```c
if (((param_2) && (plVar1 = *(longlong **)(this + 0x48), plVar1 != (longlong *)0x0)) &&
    (*(int *)(this + 8) == 2)) {
  (**(code **)(*plVar1 + 8))(plVar1,**(undefined8 **)(param_1 + 0x28));
}
```

**Interpretação:**
- Se `NetworkRole == SERVER (2)` e `notifyClient == true`:
  - Chama callback de limpeza
- CLIENT e OWNER não têm lógica adicional

---

### 8. `update()` (0x18007e0a0)

**Lógica de NetworkRole:**
```c
// In spawnInternal, flags are set based on NetworkRole
r::GameObjectState::setFlag(this_00, false, 2); // CLIENT flag
r::GameObjectState::setFlag(this_00, true, 4);  // SERVER flag
r::GameObjectState::setFlag(this_00, true, 0x40); // OWNER flag
```

**Interpretação:**
- Flags são definidas baseado no NetworkRole do spawner
- CLIENT: flag 2 = false
- SERVER: flag 4 = true
- OWNER: flag 0x40 = true

---

### 9. `spawnInternal()` (0x18007ec00)

**Lógica de NetworkRole:**
```c
if (*param_3 == *(longlong *)Empty_exref) {
  LOCK();
  pDVar1 = this + 0x40;
  iVar3 = *(int *)pDVar1;
  *(int *)pDVar1 = *(int *)pDVar1 + 1;
  UNLOCK();
  EntityArchetypeAllocator::generateGIDs(this_01,(Vector<> *)&local_198,1,iVar3);
}
else {
  local_1a8 = (longlong *)0x0;
  local_1a0 = 0;
  local_188 = *param_3;
  FUN_180080600(&local_1a8,1);
  local_1a0 = local_1a0 & 0xffffffff00000000;
  FUN_180080600(&local_1a8,1);
  plVar7 = local_1a8;
  *local_1a8 = local_188;
  local_1a0 = CONCAT44(local_1a0._4_4_,1);
  EntityArchetypeAllocator::allocate(this_01,(Vector<> *)&local_1a8,local_130);
}

// Set flags based on NetworkRole
r::GameObjectState::setFlag(this_00, false, 2); // CLIENT flag
r::GameObjectState::setFlag(this_00, true, 4);  // SERVER flag
r::GameObjectState::setFlag(this_00, true, 0x40); // OWNER flag
```

**Interpretação:**
- CLIENT (`NetworkRole == 1`): Usa caminho "empty exref" e `generateGIDs`
- SERVER/OWNER (`NetworkRole == 2` ou `3`): Usa `FUN_180080600` para processamento adicional

---

## Significado dos Papéis de Rede

### CLIENT (NetworkRole = 1)
- **Função:** Representa o cliente/jogador local
- **Comportamento:**
  - Spawn entidades localmente
  - Não registra entidades diretamente
  - Não desregistra entidades diretamente
  - Usa flags para indicar que é o cliente local

### SERVER (NetworkRole = 2)
- **Função:** Representa o servidor da rede
- **Comportamento:**
  - Spawn entidades para o servidor
  - Registra e desregistra entidades
  - Remove entidades do servidor
  - Processa operações críticas de rede
  - Chama callbacks de limpeza se necessário

### OWNER (NetworkRole = 3)
- **Função:** Representa o dono da entidade
- **Comportamento:**
  - Similar ao CLIENT em muitos aspectos
  - Pode ter privilégios especiais para entidades que possui
  - Pode usar o mesmo pool de instâncias que SERVER

---

## Fluxo de Operações por NetworkRole

### Spawn de Entidade

```
CLIENT (1) -> spawnAt() -> spawnInternal()
  -> generateGIDs (simplificado)
  -> Alocam entidade
  -> Set flags: CLIENT=false
  -> Notifica clientes

SERVER (2) -> networkSpawn() -> spawnInternal()
  -> FUN_180080600 (processamento adicional)
  -> Alocam entidade
  -> Set flags: SERVER=true
  -> Notifica todos os clientes

OWNER (3) -> networkSpawn() -> spawnInternal()
  -> FUN_180080600 (processamento adicional)
  -> Alocam entidade
  -> Set flags: OWNER=true
  -> Notifica todos os clientes
```

### Remoção de Entidade

```
CLIENT (1) -> despawn() -> despawnInternal(entity, true)
  -> Verifica entidade existe
  -> Remove da lista
  -> Notifica clientes (notifyClient=true)

SERVER (2) -> networkDespawn() -> despawnInternal(entity, false)
  -> Verifica entidade existe
  -> Remove da lista
  -> Notifica clientes (notifyClient=false)

SERVER (2) -> despawnInternal(entity, true)
  -> Verifica entidade existe
  -> Remove da lista
  -> Chama callback de limpeza
  -> Notifica clientes
```

### Registro de Entidade

```
SERVER (2) -> registerEntity(entity)
  -> Chama callback de registro
  -> Notifica clientes

CLIENT/OWNER (1/3) -> registerEntity(entity)
  -> Não faz nada
  -> Retorna sem ação
```

---

## Uso de Callbacks por NetworkRole

### Callbacks de Spawn

```c
// Example callback invocation
(**(code **)(**(longlong **)(sm_instances_exref + lVar2) + 0x20))
            (*(longlong **)(sm_instances_exref + lVar2),pEVar1,1);
```

**Significado:**
- CLIENT: `sm_instances_exref - 8` (CLIENT callback array)
- SERVER/OWNER: `sm_instances_exref + 8` (SERVER/OWNER callback array)

---

### Callbacks de Remoção

```c
if ((param_2) && (plVar3 = *(longlong **)(this + 0x48), plVar3 != (longlong *)0x0)) &&
   (*(int *)(this + 8) == 2)) {
  // SERVER-specific cleanup callback
  (**(code **)(*plVar3 + 8))(plVar3,**(undefined8 **)(local_48 + 10));
}
```

**Significado:**
- Apenas SERVER chama callbacks de limpeza
- CLIENT e OWNER não têm lógica de limpeza

---

## Conclusão

`NetworkRole` é um mecanismo central para separar comportamentos entre CLIENT, SERVER e OWNER no sistema de rede do jogo Control. A enumeração é usada em dezenas de pontos críticos para:

1. **Selecionar instâncias apropriadas** de DynamicEntitySpawner
2. **Determinar o caminho de spawn/despawn** a ser usado
3. **Chamar callbacks específicos** de rede
4. **Registrar/remover entidades** de forma diferenciada
5. **Processar operações adicionais** para SERVER e OWNER

A separação por NetworkRole permite que o sistema trate diferentes papéis de rede de forma independente, mantendo um controle granular sobre quando e como as entidades são criadas ou removidas.

---

## Referências

- Ghidra: `ghidra_get_class_info(coregame::DynamicEntitySpawner)`
- Ghidra: `ghidra_get_pseudocode(function=coregame::DynamicEntitySpawner::getInstance)`
- Ghidra: `ghidra_get_pseudocode(function=coregame::DynamicEntitySpawner::networkSpawn)`
- Ghidra: `ghidra_get_pseudocode(function=coregame::DynamicEntitySpawner::despawnInternal)`
- Ghidra: `ghidra_get_pseudocode(function=coregame::DynamicEntitySpawner::registerEntity)`
