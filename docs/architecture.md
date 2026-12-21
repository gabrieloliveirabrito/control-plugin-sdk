# Architecture Overview

## Project Structure

The ControlPluginSDK follows a modular architecture that separates concerns into distinct layers:

### Core Components

```
ControlPluginSDK/
├── include/           # Public API headers
│   └── plugin.h      # Main plugin interface definition
├── src/               # Implementation source files
│   ├── Core/          # Core SDK functionality (Logger, utilities)
│   ├── Dumper/        # Memory analysis and dump tools
│   ├── hooking/       # MinHook-based hook management
│   └── loader/         # Plugin loading and initialization
├── external/          # Third-party dependencies (MinHook, etc.)
│   └── minhook/
└── build/             # Compiled artifacts
    ├── ControlPluginSDK.dll
    └── DebugSymbols.pdb
```

### Core Components Breakdown

| Component | Responsibility | Key Files |
|-----------|---------------|-----------|
| **Logger** | Singleton logging service with stderr output | `src/Core/Logger.cpp` |
| **Hook Manager** | Manages function hooks via MinHook | `src/hooking/MinHookManager.cpp` |
| **Memory Tools** | Memory dump and analysis utilities | `src/Dumper/MemoryDumper.cpp` |
| **Plugin Loader** | Handles plugin initialization and cleanup | `src/loader/PluginLoader.cpp` |

## Architectural Principles

### 1. Platform Targeting

**CRITICAL:** The project targets Windows exclusively, even when compiled on Linux.

- **Native Target**: Windows x64 (MinGW-w64 compiler)
- **Compilation Host**: Linux with MinGW-w64 GCC
- **Rationale**: Control Ultimate Edition runs natively on Windows; Linux Wine environment requires the same Windows DLLs and EXEs

All binaries must be compatible with the native Windows plugin loading mechanism. Never use Linux/GNU platform conditionals for code branches related to game execution.

### 2. External Dependencies

**MinHook is the only allowed hooking library.**

- **Purpose**: Lightweight function hooking via IAT patching
- **License**: MIT
- **Integration**: Built into `external/minhook/` directory
- **Usage**: All memory modifications must go through MinHook wrappers

```cpp
// Example: Using MinHook through the SDK
SDK::Hooks::Install("Control.exe", "kernel32.dll", "VirtualProtect")
SDK::Hooks::Remove("Control.exe", "kernel32.dll", "VirtualProtect")
```

### 3. Memory Protection

The SDK respects Windows memory protection mechanisms:

- Access violations are logged but not halted
- Read-only/execute flags are monitored during hook operations
- Invalid write attempts trigger error logging via `Logger::Error`

### 4. Plugin Interface Design

The plugin interface is designed for extensibility while maintaining stability:

```cpp
// Simplified plugin interface structure
struct ControlPlugin {
    virtual ~ControlPlugin();
    
    // Initialize called by SDK loader
    virtual bool Init(const std::string& config);
    
    // Cleanup resources on shutdown
    virtual void Shutdown();
    
    // Optional: Hook function callback registration
    virtual void RegisterHooks(const std::vector<std::string>& hookPoints);
};
```

## Data Flow Architecture

### Plugin Initialization Flow

```mermaid
graph TD
    A[Main DLL (ControlPluginSDK.dll)] -->|Load| B[PluginLoader]
    B -->|Read Config| C{Valid Config?}
    C -->|Yes| D[Initialize Logger]
    C -->|No| E[Log Configuration Error]
    D -->|Init Hooks| F[MinHook Manager]
    F -->|Install Hooks| G[Target Function Addresses]
    G -->|Start Plugin| H[User Code]
```

### Memory Access Flow

1. **Read Operation**: `IsReadable(address, size)` checks page permissions
2. **Write Operation**: `VirtualProtect` (via MinHook wrapper) modifies page protection
3. **Dump Operation**: Memory region is allocated and copied with permission verification

## Error Handling Strategy

The architecture prioritizes failure isolation:

- Individual components fail independently when possible
- Core logging ensures all errors are captured before propagation
- Plugin modules have their own cleanup on initialization failure

### Error Categories

| Category | Severity | Response |
|----------|----------|----------|
| Configuration Parse | Warning | Log warning, attempt graceful startup |
| Hook Installation | Error | Aborted startup, no plugin execution |
| Memory Access Violation | Critical | Immediate shutdown via plugin teardown |

## Module Responsibilities

### Core (src/Core/)

Handles essential SDK services:

- `Logger`: Centralized logging interface with levels (debug, info, warn, error, critical)
- `MemoryUtils`: Low-level memory operations wrapper

### Dumper (src/Dumper/)

Provides memory analysis capabilities:

- `MemoryDumper`: Hex dump and string extraction from arbitrary addresses
- `VTableInspector`: Analyzes virtual function tables at runtime

### Hook Manager (src/hooking/)

Manages all hooking operations through MinHook:

- Tracked hook lifecycle (install/unhook)
- Thread-safe hook registration
- Automatic cleanup on plugin shutdown

### Plugin Loader (src/loader/)

Coordinates SDK startup:

- Parses plugin configuration files
- Initializes dependency modules in correct order
- Handles cleanup and finalization routines

---

*This architecture document describes the high-level structure of ControlPluginSDK. For implementation details, see code guidelines.*
