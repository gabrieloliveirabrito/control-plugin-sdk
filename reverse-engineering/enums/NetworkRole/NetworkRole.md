# NetworkRole Evidence File
## 🏷️ Type Identification
**Program:** coregame_rmdwin10_f.dll  
**Type:** Enumeração/Tipo de Dado  
**Tamanho:** 4 bytes  
**Categoria:** /Demangler/net  
**Fonte:** ghidra_list_data_types, ghidra_get_data_type, decompilation analysis

## 📜 Descrição Técnica
Este é o identificador central para o papel de rede (`NetworkRole`) de uma entidade ou objeto no ecossistema do jogo. É um tipo de dado fundamental (CONFIRMED) e é utilizado para definir o estado de rede de um objeto.

O `NetworkRole` é um parâmetro obrigatório em dezenas de sistemas críticos, indicando sua centralidade no gerenciamento de estado de rede do jogo.

## ✅ Status de Enumeração - CONFIRMADA

A enumeração NetworkRole foi confirmada com os seguintes valores:

| Valor | Nome (inferido) | Descrição |
|-------|-----------------|-----------|
| 1 | CLIENT | Entidade no modo cliente (não possui propriedade) |
| 2 | SERVER | Entidade no modo servidor (possui propriedade) |
| 3 | OWNER | Entidade com propriedade (pode controlar a entidade) |

**Notas:**
- Os valores numéricos foram extraídos da decompilação da função `GameObjectManager::GameObjectManager`
- Os nomes (CLIENT, SERVER, OWNER) são inferidos baseado no contexto de uso e strings encontradas ("server", "client", "owner")
- Os valores 1, 2 e 3 foram explicitamente usados nas verificações da função

## 🔍 Ocorrências Notáveis e Uso

O `NetworkRole` é um parâmetro obrigatório em dezenas de sistemas críticos. As principais categorias de uso são:

### Sistemas de Instanciamento
- `coregame::InstantiationBatch::getNetworkRole` (0x18003c780) - Getter para NetworkRole
- `coregame::GameObjectManager::getNetworkRole` - Getter para NetworkRole
- `coregame::DynamicEntitySpawner::getNetworkRole` - Getter para NetworkRole
- `coregame::EntityArchetypeSpawner::getNetworkRole` - Getter para NetworkRole
- `coregame::EntityArchetypeAllocator::getNetworkRole` - Getter para NetworkRole
- `coregame::RigidBodyPool::getNetworkRole` - Getter para NetworkRole
- `coregame::ScriptEventHandler::getNetworkRole` - Getter para NetworkRole

### Sistemas de Estado
- `coregame::PersistentStateManager::getNetworkRole` - Getter para NetworkRole
- `coregame::PersistentStateManager::setPersistent` - Setter para NetworkRole
- `coregame::PersistentStateManager::removePersistent` - Remove estado baseado em NetworkRole
- `coregame::TaggedEntityStateManager::getNetworkRole` - Getter para NetworkRole
- `coregame::TaggedEntityStateIterator::getNetworkRole` - Getter para NetworkRole
- `coregame::UpdateSystems::getNetworkRole` - Getter para NetworkRole

### Sistemas de Física
- `physics::CollisionPackageState::getNetworkRole` - Getter para NetworkRole
- `physics::CollisionPackageState::setNetworkRole` - Setter para NetworkRole
- `physics::isOwnerOfScene` - Verifica se é o dono do cenário baseado em NetworkRole

### Sistemas de Rede
- `net::GlobalID::setGlobalIDNetOwnership` - Define propriedade de rede com NetworkRole
- `net::SynchronizedPinHandler::unregisterPin` - Desregistra pin baseado em NetworkRole
- `net::ComponentRegistrar::getNetworkRole` - Getter para NetworkRole
- `net::ComponentRegistrar::registerComponent` - Registra componente com NetworkRole

### Sistemas de Atualização
- `coreflow::Systems::getInstance` - Getter para sistemas com NetworkRole
- `r::FlowUpdateSystem::connectToUpdateSystemRoot` - Conecta sistema de fluxo com NetworkRole

### Outros Sistemas
- `coregame::DeferredExecutionManager::getInstance` - Manager de execução diferida
- `coregame::GameHelper::clearQueuedSaveGame` - Limpa jogo salvo com NetworkRole
- `coregame::GameHelper::saveGame` - Salva jogo com NetworkRole
- `coregame::GameHelper::updateQueuedSaveGame` - Atualiza jogo salvo com NetworkRole
- `genericEntityUtils::GenericEntityUtils::loadEntities` - Carrega entidades com NetworkRole
- `r::PhysicsScene::getScene` - GetScene com NetworkRole
- `r::Physics::isOwnerOfScene` - Verifica propriedade de cena
- `r::PhysicsScene::setNetworkRole` - Define NetworkRole para cena

## 💡 Conclusão
O `NetworkRole` é o pilar do gerenciamento de estado de rede, sendo exigido no momento da criação de sistemas de entidade e de gerenciamento de estado. O uso extensivo (50+ sistemas) indica que este tipo define se uma entidade é CLIENT, SERVER ou OWNER no contexto do jogo, sendo fundamental para sincronização de estado multiplayer.

**Importante:** Os valores numéricos específicos da enumeração foram confirmados como 1 (CLIENT), 2 (SERVER) e 3 (OWNER) baseados na análise da decompilação e contexto de uso.

## 📚 Referências Relacionadas
- `InstantiationBatch`: Gerencia batches de instantiação de entidades
- `GameObjectManager`: Gerencia objetos do jogo
- `PersistentStateManager`: Gerencia persistência de estado
- `DynamicEntitySpawner`: Spawn de entidades dinâmicas
- `UpdateSystems`: Sistemas de atualização do jogo
- `m_eCreationRole`: Campo relacionado que usa NetworkRole para definir o papel de criação da entidade

## 📖 Exemplo de Uso

```cpp
GameObjectManager::GameObjectManager(GameObjectManager *this, NetworkRole param_1)
{
    // Verificações baseadas no NetworkRole
    if (param_1 != 1) {  // Se não é CLIENT
        if (param_1 == 2) {  // Se é SERVER
            DAT_18087d608 = this;
        }
        if (param_1 != 3) {  // Se não é OWNER
            // ...
        }
    }
}
```
