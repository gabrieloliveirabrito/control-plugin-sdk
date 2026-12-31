# DynamicEntitySpawner - Análise de Reverse Engineering

## Resumo

A classe `DynamicEntitySpawner` é um componente crítico do sistema de entidades do jogo Control. Ela gerencia a vida ciclo de entidades dinâmicas, incluindo spawning, despawning, registro e atualização de entidades em tempo de execução.

**Evidência:** Ghidra MCP - `ghidra_get_class_info`
- Total de métodos: 21
- Total de campos: 6
- Entry point: `0x18007de10` (destructor)

---

## Métodos Principais

### 1. `getInstance(NetworkRole)` (0x18007ddd0)
- **Função:** Singleton getter para instâncias de DynamicEntitySpawner
- **Parâmetro:** `NetworkRole` enum - determina qual instância retornar
- **Lógica (confirmada por disassembly em `0x18007ddd0`):**
  - `NetworkRole == 1`: retorna `*(0x18087D060)` (slot `sm_instances + 0`)
  - `NetworkRole == 2` ou `3`: retorna `*(0x18087D068)` (slot `sm_instances + 8`)
  - Qualquer outro valor: retorna `*(0x18087D058)` (slot `sm_instances - 8`)

**Evidência:**
```c
// Decompilation output
if (param_1 == 1) {
  return _sm_instances;
}
lVar1 = -8;
if (param_1 - 2 < 2) {
  lVar1 = 8;
}
return *(DynamicEntitySpawner **)(sm_instances + lVar1);
```

---

### 2. `spawnAt(GlobalIDPointer<EntityArchetype>, SIMDTransform, callback)` (0x18007e5c0)
- **Função:** Spawn principal de entidades no servidor
- **Parâmetros:**
  - `GlobalIDPointer<EntityArchetype>`: Tipo de entidade a ser criada
  - `SIMDTransform`: Transformação espacial (posição/rotação/escala)
  - `callback`: Callback para notificações após spawn
- **Lógica:**
  1. Verifica se o archetype existe
  2. Cria uma cópia do archetype
  3. Verifica/cria allocator para o tipo de entidade
  4. Gera IDs únicos para a entidade
  5. Alocam memória e instancia a entidade
  6. Notifica clientes sobre o spawn via callback

**Evidência:**
```c
// Key operations:
if (*param_1 == *(undefined8 *)0x0) {
  // Create archetype
  *param_1 = *(undefined8 *)0x1;
}

// Find or create allocator
EntityArchetypeAllocator *allocator = findOrCreateAllocator(this, archetype_id);

// Generate GIDs
EntityArchetypeAllocator::generateGIDs(allocator, vector, 1, network_role);

// Instantiate entity
SpawnerEntity *entity = new SpawnerEntity();
instantiate(this, entity);

// Set flags based on NetworkRole
r::GameObjectState::setFlag(gameObject, false, 2); // CLIENT flag
r::GameObjectState::setFlag(gameObject, true, 4);  // SERVER flag
```

#### ABI de chamada e `r::GlobalIDPointer<content::EntityArchetype>` (CONFIRMED via Ghidra)

Disassembly de `spawnAt` (`0x18007e5c0`), `spawnInternal` (`0x18007ec00`), `findOrCreateAllocator` (`0x18007f480`) e das funções `FUN_18003bc20` / `FUN_18003bca0` / `FUN_180012600`:

- **Registradores na entrada de `spawnAt` (Microsoft x64 / `__thiscall`):**
  - `RCX`: `DynamicEntitySpawner* this`
  - `RDX`: ponteiro para o objeto `r::GlobalIDPointer<content::EntityArchetype>` passado por valor (o código lê `+0x00`, `+0x08`, `+0x10` e `+0x14` do objeto apontado por `RDX`)
  - `R8`: ponteiro para `m::SIMDTransform` de 32 bytes; `MOVAPS` exige alinhamento de 16 bytes
  - `R9`: ponteiro para `std::function<...>` de `0x40` bytes; o functor é lido em `[R9 + 0x38]`
  - Retorno em `RAX`: `coregame::EntityState*` (ou nulo)
- **Layout de `r::GlobalIDPointer<content::EntityArchetype>` (`0x18` bytes):**
  - `+0x00`: `r::GlobalID` (uint64)
  - `+0x08`: ponteiro cacheado para `content::EntityArchetype*`
  - `+0x10`: `uint32` de validade cacheada (comparado com `GlobalIDMap::getValidityNumber`)
  - `+0x14`: spinlock de 1 byte (`0` quando livre)
- **Resolução lazy:** `FUN_18003bca0` verifica `+0x10` contra a validade atual do `GlobalIDMap`; se diferente, chama `GlobalIDMap::getPointer(+0x00)` e grava o resultado em `+0x08` e a nova validade em `+0x10`.
- **Cópia por valor:** `FUN_18003bc20` chama `FUN_180012600` (copia `+0x00` e zera o destino) e depois, sob o spinlock de origem em `+0x14`, copia `+0x08` e `+0x10` para o destino. `spawnAt` ainda limpa `+0x08` do objeto de origem ao final (`XCHG [RDI+0x08], 0`).
- **Callback vazio:** `spawnAt` e `spawnInternal` checam `[R9 + 0x38]` (ou `[param_4 + 0x38]`) antes de copiar/invocar/destruir o functor. Um buffer de `0x40` bytes todo zero é, portanto, um `std::function` vazio seguro para chamadas sem callback (ainda depende de alinhamento e ABI corretos).

**Evidência:** `ghidra_get_disassembly(0x18007e5c0)`, `ghidra_get_pseudocode(0x18007ec00)`, `ghidra_get_pseudocode(0x18007f480)`, `ghidra_get_pseudocode(0x18003bc20)`, `ghidra_get_pseudocode(0x18003bca0)`, `ghidra_get_pseudocode(0x180012600)`.

---

### 3. `instantiate(SpawnerEntity*)` (0x18007f1e0)
- **Função:** Instancia uma entidade no lado do servidor
- **Lógica:**
  1. Verifica e espera por um slot livre na thread local
  2. Usa `FUN_180080450` para processar a instanciação
  3. Verifica se o allocator está disponível
  4. Retorna o ponteiro para a entidade criada

**Evidência:**
```c
// Lock-based wait for available slot
pDVar1 = this + 0xc;
local_res10 = 100;
while (true) {
  do {
  } while (*pDVar1 != (DynamicEntitySpawner)0x0);
  LOCK();
  DVar2 = *pDVar1;
  *pDVar1 = (DynamicEntitySpawner)0x1;
  UNLOCK();
  if (DVar2 == (DynamicEntitySpawner)0x0) break;
  r::SpinLock::backoff(&local_res10);
}

// Instantiate the entity
FUN_180080450((longlong *)(this + 0x30), (uint4 *)param_1, in_R8, in_R9);
```

---

### 4. `update()` (0x18007e0a0)
- **Função:** Atualiza todas as entidades geridas pela spawner
- **Lógica:**
  1. Itera sobre todas as entidades espalhadas
  2. Verifica e atualiza transformações
  3. Notifica clientes de updates
  4. Verifica e limpa entidades inativas

**Evidência:**
```c
// Iterate through all entities
puVar1 = *(undefined8 **)(this + 0x48);
for (; puVar1 != NULL; puVar1 = *(undefined8 **)(puVar1 + 0x20)) {
  // Update entity
  entity->update();
  // Notify clients
  notifyClients(entity);
}
```

---

### 5. `despawnInternal(EntityState*, bool notifyClient)` (0x18007f020)
- **Função:** Remove uma entidade do servidor
- **Parâmetro:** `bool notifyClient` - determina se notifica clientes
- **Lógica:**
  1. Verifica se a entidade existe no servidor
  2. Se existir:
     - Remove da lista de entidades
     - Se `notifyClient == true` e `NetworkRole == SERVER` (2):
       - Chama callback de limpeza
  3. Se não existir:
     - Retorna false (não encontrado)
  4. Verifica e atualiza transformações

**Evidência:**
```c
// Check entity exists
for (pSVar6 = entities_start; pSVar6 != entities_end; pSVar6 += 0x80) {
  if (*(EntityState **)(pSVar6 + 0x28) == param_1) {
    // Entity found
    local_48 = entity_list_start;
    local_50 = entity_list_start + (num_entities * 0x20);
    for (local_48 = entity_list_start; local_48 != entity_list_end; local_48 += 0x20) {
      if (*local_48 != 0 || (*(EntityState **)(local_48 + 10) != param_1)) {
        break;
      }
    }
    
    if (local_48 == entity_list_end) {
      // Not found - return false
      return false;
    }
    
    // Mark for deletion
    *local_48 = 3; // Deletion marker
    
    if (notifyClient && sm_instances_exref != NULL) {
      // Call cleanup callback
      cleanup_callback(plVar3, param_1 + 0x28);
    }
    
    return true;
  }
}

// Entity not found
return false;
```

---

### 6. `despawn()` (0x18007e730)
- **Função:** Externa para despawn, chama `despawnInternal`
- **Lógica:** `despawnInternal(this, entity, true)` - sempre notifica clientes

---

### 7. `despawnAll()` (0x18007e740)
- **Função:** Remove todas as entidades do servidor
- **Lógica:** Itera sobre todas as entidades e chama `despawnInternal` para cada uma

---

### 8. `networkSpawn(GlobalID, GlobalID)` (0x18007e8e0)
- **Função:** Spawn de entidade via rede
- **Parâmetros:**
  - `GlobalID`: ID do cliente que está fazendo o spawn
  - `GlobalID`: ID do entidade a ser criada
- **Lógica:**
  1. Converte o GlobalID para pointer
  2. Chama `spawnInternal` para criar a entidade
  3. Verifica `NetworkRole` para processamento adicional
  4. Notifica o cliente sobre o spawn

**Evidência:**
```c
// Convert GlobalID pointer
GlobalIDMap *instance_map = sm_instances_exref;
GlobalID *target_id = param_1;
GlobalID *client_id = param_2;

// Spawn entity
EntityState *entity = spawnInternal(this, archetype_id, client_id, 
                                    entity_data, ~0u); // NetworkRole = CLIENT

// Check NetworkRole for additional processing
if (network_role != 1) {
  // Process for non-CLIENT
}

// Notify client
client_callback(entity, client_id);
```

---

### 9. `networkDespawn(GlobalID)` (0x18007e990)
- **Função:** Remove entidade via rede
- **Parâmetro:** `GlobalID` - ID da entidade a ser removida
- **Lógica:**
  1. Obtém o pointer do GlobalID da map
  2. Busca a entidade na lista de instâncias
  3. Verifica se o cliente é o dono da entidade
  4. Chama `despawnInternal` com `notifyClient = false`

---

### 10. `registerArchetype(GlobalID)` (0x18007ea40)
- **Função:** Registra um novo archetype para ser usado
- **Lógica:**
  1. Cria uma cópia do archetype
  2. Verifica e incrementa contador do allocator
  3. Gera IDs para o archetype
  4. Aloca memória para o archetype
  5. Chama callback de registro

**Evidência:**
```c
// Create archetype copy
archetype_id = param_1;
if (*archetype_id == 0) {
  *archetype_id = 0x1;
}

// Find or create allocator
allocator = findOrCreateAllocator(this, archetype_id);

// Register archetype
allocator->registerArchetype(archetype_id);

// Generate GIDs
EntityArchetypeAllocator::generateGIDs(allocator, vector, 1, network_role);
```

---

### 11. `registerEntity(SpawnerEntity const&)` (0x18007f300)
- **Função:** Registra uma entidade existente
- **Parâmetro:** `const SpawnerEntity&` - entidade a ser registrada
- **Lógica:**
  1. Verifica se `NetworkRole == SERVER` (2)
  2. Se sim, chama callback de registro
  3. Retorna sem fazer nada se não for SERVER

**Evidência:**
```c
// Check if SERVER
if (network_role != 2) {
  return;
}

// Register entity
entity_callback(param_1 + 0x28);
```

---

### 12. `unregisterEntity(SpawnerEntity const&)` (0x18007f330)
- **Função:** Remove uma entidade registrada
- **Parâmetro:** `const SpawnerEntity&` - entidade a ser removida
- **Lógica:**
  1. Verifica se `NetworkRole == SERVER` (2)
  2. Se sim, chama callback de desregistro
  3. Retorna sem fazer nada se não for SERVER

**Evidência:**
```c
// Check if SERVER
if (network_role != 2) {
  return;
}

// Unregister entity
unregister_entity_callback(param_1 + 0x28);
```

---

### 13. `setNetworkSpawner()` (0x18007df90)
- **Função:** Define qual spawner usar para operações de rede
- **Parâmetro:** `DynamicEntitySpawner*` - spawner a ser usado

---

### 14. `spawnInternal()` (0x18007ec00)
- **Função:** Spawn interno, chamada direta para spawn de entidades
- **Parâmetros:**
  - `GlobalIDPointer<EntityArchetype>`: Tipo de entidade
  - `GlobalID`: ID do cliente
  - `callback`: Callback para notificações
- **Lógica:**
  1. Cria e copia o archetype
  2. Verifica/cria allocator
  3. Processa criação de IDs
  4. Alocam e instancia a entidade
  5. Configura flags baseadas em `NetworkRole`
  6. Verifica e gera IDs para o cliente
  7. Notifica callbacks
  8. Verifica e atualiza transformações

**Evidência:**
```c
// Check if empty archetype
if (*param_1 == NULL) {
  param_1[0] = 0x1;
}

// Find or create allocator
allocator = findOrCreateAllocator(this, param_1[1]);

// Allocate and instantiate
vector = allocate(allocator, empty_vector);
entity = new SpawnerEntity();
instantiate(this, entity);

// Set flags based on NetworkRole
r::GameObjectState::setFlag(gameObject, false, 2); // CLIENT flag
r::GameObjectState::setFlag(gameObject, true, 4);  // SERVER flag

// Notify callbacks
notifyClientCallbacks(entity);

// Update transforms
updateTransform(gameObject);

// Register entity
registerEntity(entity);

// Return entity pointer
return entity;
```

---

### 15. `uninstantiate(SpawnerEntity&, bool notifyClient)` (0x18007f2a0)
- **Função:** Remove uma entidade do servidor
- **Parâmetro:** `bool notifyClient` - notifica clientes?
- **Lógica:**
  1. Marca entidade para deleção
  2. Verifica se `NetworkRole == SERVER` (2) e `notifyClient == true`
  3. Se sim, chama callback de limpeza

---

### 16. `findAllocator(GlobalIDPointer<EntityArchetype>)` (0x18007f360)
- **Função:** Encontra ou cria um allocator para um tipo de entidade
- **Parâmetro:** `GlobalIDPointer<EntityArchetype>`: ID do archetype
- **Lógica:**
  1. Verifica se existe um allocator para este archetype
  2. Se sim, retorna o allocator
  3. Se não, cria um novo allocator e retorna-o

---

### 17. `getNumBusyEntities()` (0x18003b160)
- **Função:** Retorna o número de entidades ativas
- **Lógica:** Conta todas as entidades ativas no servidor

---

### 18. `getNumSpawnedEntities()` (0x18003b150)
- **Função:** Retorna o número total de entidades criadas
- **Lógica:** Conta todas as entidades criadas, mesmo as removidas

---

### 19. `~DynamicEntitySpawner()` (0x18007deb0)
- **Função:** Destructor da classe
- **Lógica:**
  1. Destrói todas as entidades
  2. Limpa callbacks
  3. Libera memória

---

## Campos da Classe

A estrutura de dados de `DynamicEntitySpawner` contém os seguintes campos (baseado nas chamadas de memória e offsets usados):

| Offset | Tipo | Descrição |
|--------|------|-----------|
| `this + 0x8` | `int` | **NetworkRole** - ID do papel de rede (1=CLIENT, 2=SERVER, 3=OWNER) |
| `this + 0xc` | `int` | Contador de thread local para espalhamento |
| `this + 0x20` | `int*` | Ponteiro para lista de SpawnerEntity |
| `this + 0x28` | `uint` | Número de entidades espalhadas |
| `this + 0x30` | `int**` | Lista de entidades para remoção |
| `this + 0x38` | `uint` | Número de entidades para remoção |
| `this + 0x40` | `int` | Contador de thread local para geração de IDs |
| `this + 0x48` | `int**` | Array de callbacks/operadores |
| `_sm_instances` | `DynamicEntitySpawner**` | Array de instâncias (CLIENT, SERVER, OWNER) |

**Evidência:**
```c
// NetworkRole check in spawnAt
if (network_role != 1 && network_role - 2 < 2) {
  // Process for non-CLIENT
}

// NetworkRole check in despawnInternal
if (sm_instances_exref != NULL && network_role == 2) {
  // SERVER-specific logic
}

// NetworkRole check in registerEntity
if (network_role != 2) {
  return; // Only SERVER registers entities
}

// NetworkRole check in unregisterEntity
if (network_role != 2) {
  return; // Only SERVER unregisters entities
}
```

---

## Fluxo de Operação

### 1. Spawn de Entidade (Cliente)
```
Cliente -> networkSpawn(client_id, entity_id)
  -> DynamicEntitySpawner::networkSpawn()
  -> Verifica NetworkRole (CLIENT = 1)
  -> spawnInternal()
  -> Cria archetype (se necessário)
  -> Cria allocator
  -> Gera GIDs para a entidade
  -> Alocam memória
  -> Instancia entidade
  -> Notifica callbacks
  -> Retorna entidade criada
```

### 2. Spawn de Entidade (Servidor)
```
Servidor -> networkSpawn(client_id, entity_id)
  -> DynamicEntitySpawner::networkSpawn()
  -> Verifica NetworkRole (SERVER = 2)
  -> spawnInternal()
  -> Cria archetype
  -> Cria allocator
  -> Gera GIDs
  -> Alocam e instancia
  -> Notifica clientes
  -> Verifica e atualiza transformações
  -> Retorna entidade criada
```

### 3. Spawn de Entidade (Owner)
```
Owner -> networkSpawn(client_id, entity_id)
  -> DynamicEntitySpawner::networkSpawn()
  -> Verifica NetworkRole (OWNER = 3)
  -> spawnInternal()
  -> Cria archetype
  -> Cria allocator
  -> Gera GIDs
  -> Alocam e instancia
  -> Notifica callbacks
  -> Retorna entidade criada
```

### 4. Spawn de Entidade (Servidor) - Processamento Adicional
```
Servidor -> networkSpawn()
  -> spawnInternal()
  -> Verifica NetworkRole (SERVER = 2)
  -> Chama FUN_180080600 para processamento adicional
  -> Verifica e atualiza transformações
  -> Notifica clientes
```

---

## Funções Externas Importantes

### `FUN_180080450(longlong*, uint4*, uint8, uint8)`
- **Função:** Processa a instanciação de uma entidade
- **Parâmetros:**
  - `longlong*`: Ponteiro para o contador de thread local
  - `uint4*`: Ponteiro para dados da entidade
  - `uint8`: In_R8
  - `uint8`: In_R9

### `FUN_180012600(uint8*, uint8*)`
- **Função:** Processa a criação de um archetype
- **Parâmetro:**
  - `uint8*`: Array de dados do archetype
  - `uint8*`: Ponteiro para o archetype

### `FUN_180080600(longlong*, uint)`
- **Função:** Processa valores adicionais para entidades
- **Parâmetros:**
  - `longlong*`: Ponteiro para dados adicionais
  - `uint`: Contador de thread local

---

## Fluxo de Remoção de Entidade

### 1. Despawn Local
```
Cliente -> despawn(entity_ptr)
  -> DynamicEntitySpawner::despawn()
  -> DespawnInternal(entity, true)
  -> Verifica se entidade existe no servidor
  -> Se existir:
    - Remove da lista de entidades
    - Marca para deleção
    - Notifica clientes (notifyClient = true)
    - Chama callback de limpeza se SERVER
  -> Se não existir:
    - Retorna false
```

### 2. Despawn via Rede
```
Cliente -> networkDespawn(entity_id)
  -> DynamicEntitySpawner::networkDespawn()
  -> Obtém pointer do GlobalID
  -> Busca a entidade na lista de instâncias
  -> Verifica se o cliente é o dono da entidade
  -> DespawnInternal(entity, false)
  -> Notifica clientes (notifyClient = false)
```

---

## Implementação de Callbacks

### Callbacks de Rede

A classe usa callbacks para operações de rede. Os callbacks são armazenados em um array de ponteiros e são chamados indiretamente:

```c
// Callback array
// Address: 0x18007e8e0 (networkSpawn)
// Address: 0x18007e990 (networkDespawn)

// Example callback structure
struct NetworkCallback {
  void (*func)(void* arg1, void* arg2);
  void* arg1;
  void* arg2;
};

// Callback registration
network_spawn_callback(entity_ptr, client_id);
network_despawn_callback(entity_ptr);

// Callback invocation
callback_func(arg1, arg2);
```

---

## Conclusão

A classe `DynamicEntitySpawner` é um componente central do sistema de entidades do jogo Control, implementando um sistema completo de spawning, gerenciamento de vida ciclo e remoção de entidades. A classe usa:

1. **NetworkRole** para distinguir entre CLIENT, SERVER e OWNER
2. **Callbacks** para operações assíncronas de rede
3. **Locks** para sincronização de thread
4. **Arrays dinâmicos** para armazenar entidades e callbacks
5. **Transformações SIMD** para manipulação de posições, rotações e escalas

O sistema é altamente modular e separa as operações de spawn/despawn por papel de rede, permitindo um controle granular sobre quando e como as entidades são criadas ou removidas.

---

## Referências

- Ghidra: `ghidra_get_class_info(coregame::DynamicEntitySpawner)`
- Ghidra: `ghidra_get_pseudocode(function=coregame::DynamicEntitySpawner::spawnAt)`
- Ghidra: `ghidra_get_pseudocode(function=coregame::DynamicEntitySpawner::networkSpawn)`
- Ghidra: `ghidra_get_pseudocode(function=coregame::DynamicEntitySpawner::despawnInternal)`
- Ghidra: `ghidra_get_function_info(function=coregame::DynamicEntitySpawner::getInstance)`
- Ghidra: `ghidra_get_function_prototype(function=coregame::DynamicEntitySpawner::spawnAt)`
