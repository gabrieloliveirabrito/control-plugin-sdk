# InstantiationBatch Class Evidence File
## 🏷️ Class Definition
**Programa:** coregame_rmdwin10_f.dll
**Classe:** InstantiationBatch

## 🏛️ Estrutura de Memória
A classe contém, no mínimo, um membro de dados (`NetworkRole`) que define o papel de rede do *batch* em si.

## 📜 Métodos/Referências
*   **Método Chave:** `getNetworkRole` (Ver arquivo de função).
*   **Referências:** A classe é um ponto central de coleta de estado, sendo diretamente referenciada por métodos de gerenciamento de estado de rede.

## 💡 Conclusão
Esta classe atua como um container de estado para operações de *batch* de criação/instanciação, e seu estado de rede (`NetworkRole`) é um atributo primário e facilmente acessível via *getter*.