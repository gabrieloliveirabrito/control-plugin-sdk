# SPEC 000 - Sistema de Log Melhorado

## Objetivo
Implementar um sistema de logging aprimorado para o ControlPluginSDK, com suporte a níveis de log configuráveis, formatação personalizada e redirecionamento para arquivo e stdout. 

*O Logger não é um singleton para o executável todo, e sim uma variável armazenada estaticamente, ou de forma melhorada para limpeza memória. Teremos instâncias ou ao menos salvo em uma variável, pois Logger::Init recebe o nome do Plugin, Logger("Metodo") recebe o nome do método ou do que o usuário quiser chamar o logger.*

## Funcionalidades Requeridas

### 1. Níveis de Log
- [DEBUG] - Informações detalhadas de debug (padrão: desativado)
- [INFO]  - Informações gerais do sistema
- [WARN]  - Avisos sobre condições anormais
- [ERROR] - Erros ocorridos durante a operação
- [CRITICAL] - Falhas que podem comprometer o plugin

### 2. Inicialização
Antes mesmo de criar loggers, no PluginThread chamado pelo DllMain do plugin, **porém é responsabilidade do desenvolvedor do plugin chamar o método**, deve ser chamado o método init, exemplo:
```cpp
    const int result = Logger::Init("Eternal Fire Fix");
    if (result != 0)
    {
        return 1;
    }

    static Logger logger("Plugin Thread");
    logger.Log("Plugin iniciado!");
```

### 3. Formatação de Mensagens
```cpp
logger.Info("Player %s entrou no servidor", player_name);
logger.Debug("Valor do score: %d", score);
```
É obrigatório o uso de `vargs` no sistema.

### 3. Configuração Dinâmica
- Inicializar nível de log via flag ou variável de ambiente
- Opção de redirecionar logs para arquivo específico
- Suporte a timestamps com nível de precisão ajustável

### 4. Performance
- O log está sendo escrito durante a execução de um jogo, numa injeção de Dll, por isso a performance deve ser prioridade na hora da escrita.

## Dependências
- Nenhuma dependência externa adicional
- Uso da implementação existente do Logger no Core/Logger.h/cpp

## Integração com Plugin Loader
- Inicializar o Logger durante a fase de setup do plugin
- Registrar handlers de log com o sistema de eventos do Control Ultimate

## Prazo Estimado
- Implementação básica: 2 horas
- Testes e otimização: 3 horas
- Documentação: 1 hora