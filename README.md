# ControlPluginSDK

**SDK para desenvolvimento de plugins e mods do [Control Ultimate Edition](https://www.ea.com/games/control/control-ultimate-edition)**

---

## 🎮 Sobre o Jogo

**Control Ultimate Edition** é um jogo de ação RPG em primeira pessoa desenvolvido pela Remedy Entertainment, estrelado por **Jesse Faden**. O jogo ocorre no Departamento de Controle (The Division), um escritório surrealista flutuante.

### Características Principais

- **Ambientação**: Escritório arquitetônico surrealista em escala vertical
- **Poderes Psicocinéticos**: Manipulação de realidade através do Ouroboros
- **Narrativa Não-linear**: Múltiplas finais baseadas nas ações do jogador
- **Quebra-cabeças Complexos**: Integração física-mágica única
- **Mundo Interconectado**: Ambientes verticais que se conectam dinamicamente

### Edições Disponíveis

- **Standard Edition**: Jogo base
- **Ultimate Edition**: Inclui DLCs adicionais e conteúdo expandido



---

## 📚 Documentação

### Arquivos Principais

| Arquivo | Descrição |
|---------|-----------|
| `docs/architecture.md` | Arquitetura do SDK - estrutura modular e responsabilidades |
| `docs/code_patterns.md` | Padrões de código - métodos do SDK e hooks via MinHook |
| `docs/build_configuration.md` | Build - pré-requisitos, CMake/Makefile, outputs |
| `docs/roadmap_and_specs.md` | Roadmap - templates de SPECS para novos recursos |
| `docs/reverse_engineering_database.md` | Database - uso do index e endereços conhecidos |
| `docs/code_guidelines.md` | Diretrizes - naming, erros, platform handling |
| `docs/build_and_debugging.md` | Debugging - builds limpos, símbolos debug |
| `docs/important_notes.md` | Avisos críticos - Windows target, MinHook apenas |
| `docs/support_and_contribution.md` | Contribuição - docs, features, process |
| `docs/game_info.md` | Game Info - specs de Control Ultimate Edition |

### Estrutura de SPECS

Novas features serão documentadas em `SPECS/`:
- Especificações numéricas (00X-feature-name.md)
- Design de interfaces públicas
- Dependencies e integrações requeridas

---

## 🏗️ Arquitetura

### Estrutura do Projeto

```
ControlPluginSDK/
├── include/           # Headers públicos (API)
│   └── plugin.h      # Interface principal
├── src/               # Implementação
│   ├── Core/          # Logger, utilitários essenciais
│   ├── Dumper/        # Memory analysis tools
│   ├── hooking/       # MinHook management
│   └── loader/        # Plugin initialization
├── external/          # Dependencies (MinHook)
└── build/             # Artifacts (.dll, .pdb)
```

### Componentes Principais

| Componente | Responsabilidade | Arquivos |
|------------|-----------------|----------|
| **Core** | Logger singleton, utilitários | `src/Core/Logger.cpp` |
| **Dumper** | Memory dump/VTable analysis | `src/Dumper/MemoryDumper.cpp` |
| **Hook Manager** | MinHook wrapper | `src/hooking/` |
| **Plugin Loader** | Init/cleanup flow | `src/loader/` |

### Dependências

- **MinHook**: Hooking (incluída via submodules)
- **CMake**: Build system (primeiro) / Makefile wrapper
- **Compiler**: MinGW-w64 GCC 16.2+ (Linux build host)
- **Target Platform**: Windows x64 (runtime)

---

## 🔧 Instalação e Build

---

## 🔧 Instalação e Build

### Pré-requisitos

- CMake 3.20+
- GCC ou Clang com suporte a C++17
- Windows (para builds nativos no jogo)

### Comandos de Build

```bash
# Criar diretório build
mkdir build && cd build

# Compilar (CMake)
cmake .. -DCMAKE_CXX_COMPILER=g++
cmake --build .

# Ou usando Makefile wrapper
make

# Rebuild completo (limpa cache)
rm -rf build/* && mkdir build && cd build && make
```

### Exportação DLL

Após o build, os arquivos serão gerados em `build/`:
- `ControlPluginSDK.dll` - Plugin principal (Windows x64)
- `DebugSymbols.pdb` - Debug symbols (se enable build-type Debug)

**Importante:** A SDK gera binaries Windows (.dll/.exe). Quando executada no Linux via Wine, usa os mesmos arquivos Windows.

---

## 📁 Estrutura do Projeto

```
ControlPluginSDK/
├── AGENTS.md                    # Guidelines para agentes AI
├── CMakeLists.txt               # Configuração de build
├── Makefile                     # Wrapper para build Linux
├── README.md                     # Documentação principal
├── reverse-engineering/         # Database de endereços
│   ├── index.md
│   └── addresses.md
├── docs/                        # Documentação técnica
│   ├── architecture.md          # Estrutura modular do SDK
│   ├── code_patterns.md         # Métodos e hooks patterns
│   ├── build_configuration.md   # Pré-requisitos, CMake
│   ├── roadmap_and_specs.md     # Templates de SPECS
│   ├── reverse_engineering_db.md # Uso do database
│   ├── code_guidelines.md       # Naming, erros, platform
│   ├── build_and_debugging.md   # Builds limpos, debug
│   ├── important_notes.md       # Avisos críticos
│   ├── support_and_contribution.md # Docs e contribuição
│   └── game_info.md             # Specs do Control Ultimate Edition
├── external/                    # Dependências externas
│   └── minhook/                # Biblioteca de hooking
├── include/                     # Headers públicos (API)
├── src/                         # Implementação SDK
│   ├── Core/                   # Logger, utilitários essenciais
│   ├── Dumper/                 # Memory analysis tools
│   ├── hooking/                # MinHook management
│   └── loader/                 # Plugin init/cleanup
└── SPECS/                       # Especificações de features
    └── 00X-feature-name.md
```

**Arquivos principais:**
- `include/plugin.h` - Interface pública principal
- `src/plugin.cpp` - Implementação da interface
- `build/ControlPluginSDK.dll` - Plugin final (Windows x64)

---


## 💡 Exemplo Básico

```cpp
#include <plugin.h>
#include "ControlPluginSDK/SDK/Core/Logger.h"

using namespace ControlPluginSDK;

int main() {
    auto& logger = Logger::Instance();
    
    logger->Info("SDK inicializada com sucesso");
    logger->Warn("Alguns warnings não críticos");
    logger->Error("Erro na inicialização do hook");
    logger->Critical("Falha crítica - limpando recursos");
    
    return 0;
}
```

---


## ⚠️ Avisos Importantes

### Engenharia Reversa

Siga `docs/reverse_engineering_database.md`:
- **Nunca invente** endereços de memória ou RVAs
- Documente evidências antes de implementar funções internas
- Use Ghidra e inspeção de runtime quando necessário
- Distinga fatos confirmados de especulações

### Platform Targeting

Siga `docs/important_notes.md`:
- **Nunca** use branches executáveis diferentes baseada em platform compilado
- Code runtime é sempre Windows - MinGW-w64 gera Windows .dll/.exe
- Use `#ifdef` apenas para build-time config, não runtime logic

### Hooks e MinHook

Siga `docs/code_patterns.md`:
- MinHook é acessível apenas através da abstração do SDK
- Garanta inicialização e shutdown adequados

---
### 🔑 Mandatory Ghidra MCP API Reference
**ATENÇÃO: REFORÇO CRÍTICO DE REGRAS**
Todo e qualquer método ou função do Ghidra MCP deve ser consultado e utilizado **exclusivamente** conforme documentado em `docs/ghidra_mcp_methods.md` e `docs/ghidra_mcp_methods.json`.
É **estritamente proibido** inventar, supor ou usar qualquer método de Ghidra MCP que não esteja listado. Estes documentos são a fonte única de verdade para todas as chamadas Ghidra.

- Limpeza segura ao remover hooks

---


## 🔄 Desenvolvimento com Plugins Consumidores

Siga `docs/code_guidelines.md`:

1. Mude a API pública apenas considerando consumidores existentes
2. Mantenha interface independente da implementação interna do jogo
3. Evite que plugins consumam headers internos do SDK
4. Valide integração inspecionando plugins consumidores
5. **Nunca** mova comportamento de gameplay para o SDK

O SDK fornece capacidades; os plugins decidem como usá-las.

---

## 🧪 Build e Validação

### Antes de Mudar Configuração de Build

1. Inspecione `CMakeLists.txt` existente
2. Entenda como MinHook é linkado
3. Preserve compatibilidade com plugin consumidor

### Após Mudanças de Código

- Compile a SDK usando `make` ou `cmake --build .`
- Teste com um plugin consumidor simples (se disponível)
- Valide hooks e acesso à memória

---


## 📝 Contribuição

Siga `docs/support_and_contribution.md`:

- Leia `docs/code_guidelines.md` antes de criar código novo
- Use padrões de nomenclatura PascalCase, ControlPluginSDK:: prefix must never be used
- Documente features novas em SPECS/ com templates numéricos
- Teste build output em ambiente Windows (se possível)


---

## 📜 Licença

Este SDK é desenvolvido para fins educacionais e pesquisa reversa. Consulte o EULA do Control Ultimate Edition para termos de uso.

---

## 🔗 Links Úteis

- [Control Ultimate Edition na EA](https://www.ea.com/games/control/control-ultimate-edition)
- [Remedy Entertainment](https://www.remedyentertainment.com/)
- [PCGamingWiki - Control](https://pcgamingwiki.com/wiki/Control)
- [Epic Games Store](https://store.epicgames.com/en-US/p/control--ultimate-edition)
- [MinHook Documentation](https://github.com/TsudaKageyu/minhook)

---

**Desenvolvido em C++17, build com CMake. Hooks via MinHook.**

*Project maintained for educational purposes only. Control Ultimate Edition is copyrighted by Remedy Entertainment and 505 Games.*
