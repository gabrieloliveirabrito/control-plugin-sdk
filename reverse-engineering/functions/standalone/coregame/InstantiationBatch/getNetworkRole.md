# Função: coregame::InstantiationBatch::getNetworkRole
## 🏷️ Função e Endereço
**Função:** coregame::InstantiationBatch::getNetworkRole
**Endereço:** 0x18003c780
**Assinatura:** NetworkRole getNetworkRole(InstantiationBatch * this)

## ⚙️ Semântica e Implementação (CONFIRMED)
1. **Propósito:** Este método é um *getter* simples que retorna o valor do papel de rede (`NetworkRole`) armazenado no próprio objeto `InstantiationBatch`.
2. **Implementação:** Acessa diretamente o membro de dados do objeto.
3. **Fluxo de Controle:** Não há lógica de decisão; é uma leitura de estado.

## 🔗 Referências (XREFs TO)
É um alvo de chamadas críticas em vários módulos de gerenciamento de estado (ex: `PersistentStateManager`, `GameObjectManager`), confirmando sua função como fonte de estado.

**Origem da Evidência:** Múltiplas referências de código (XREFs) e análise de função.