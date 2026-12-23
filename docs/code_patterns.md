# Code Patterns

## Core SDK Methods

The ControlPluginSDK implements specific methods that should be used consistently across all plugin code. These patterns ensure compatibility with the game's memory layout and plugin loading mechanism.

### Memory Operations

#### `Dump(address, size)` - Memory Block Dump

Dumps a block of memory in hexadecimal format for analysis purposes.

**Signature:**
```cpp
std::string Dump(const std::string& name, void* address, size_t size);
```

**Parameters:**
- `name` (string): Label identifying the memory region (for logging/debugging)
- `address` (void*): Starting address of memory block
- `size` (size_t): Number of bytes to dump

**Usage Example:**
```cpp
// Dump 1024 bytes starting at target function address
std::string hexDump = SDK::Memory::Dump("target_function", targetAddr, 1024);
SDK::Logger::Info(hexDump.c_str());
```

**Output Format:**
```
[Hex]  45 4C 46 01 01 01 03 00 04 00 ...
[Dec]   79  89  30  2d  12  57  9a  00  00  f6  ...
[String] ELF... (ASCII readable regions)
```

#### `DumpVTable(address, entries)` - Virtual Table Analysis

Analyzes and dumps virtual function tables with entry count.

**Signature:**
```cpp
std::string DumpVTable(const std::string& name, void* vtableAddr, size_t entryCount);
```

**Parameters:**
- `name` (string): Label for identification
- `vtableAddr` (void*): Address of the virtual table
- `entryCount` (size_t): Expected number of function pointers in vtable

**Usage Example:**
```cpp
// Analyze CR class vTable from game memory
std::string vtableDump = SDK::Memory::DumpVTable("CR_Class", addrToGet, 5);
SDK::Logger::Warn(vtableDump.c_str());
```

**Output Format:**
```
[Hex]  0x7FF... : 41 80 98 01 41 00 20 60 ...
[Offset]:    VTable Entry Point: Function Pointer Address
[Func Ptr]   [Func Name] (decompiled)  [Size]
```

### Memory Permission Checks

#### `IsReadable(address, size)` - Page Permission Check

Verifies if memory region is readable and returns permission state.

**Signature:**
```cpp
bool IsReadable(const std::string& name, void* address, size_t size);
```

**Parameters:**
- `name` (string): Identifier for logging
- `address` (void*): Memory address to check
- `size` (size_t): Size of memory region

**Returns:**
- `true`: Memory is readable (REX flag set in response)
- `false`: Memory access denied or not readable

**Usage Example:**
```cpp
// Check if game data region is readable before reading
if (SDK::Memory::IsReadable("game_data", dataAddr, bufferSize)) {
    std::string content = dump(buffer);
    SDK::Logger::Info(content.c_str());
} else {
    SDK::Logger::Error("Failed to read memory region");
}
```

## Hooking Patterns

### MinHook Integration

All hooking operations must go through the MinHook wrapper provided by the SDK:

**Install Hook:**
```cpp
bool InstallHook(
    const std::string& targetModule,      // e.g., "Control.exe"
    const std::string& originalFuncName,  // Original function name
    void* hookTargetAddr                  // Address to patch
);
```

**Remove Hook:**
```cpp
void RemoveHook(
    const std::string& targetModule,
    const std::string& hookPoint
);
```

### Safe Hook Pattern

The SDK enforces a safe hooking pattern that handles error cases:

1. **Pre-hook Check**: Verify target address validity and permissions
2. **Install**: Execute the actual MinHook installation
3. **Post-install Validation**: Confirm hook is active (via runtime check)
4. **Error Handling**: Log failures, optionally cleanup on hook failure

**Example:**
```cpp
// Safe pattern: Install hook with validation
bool success = SDK::Hooks::Install(
    "Control.exe",
    "VirtualProtect",
    kernel32_VirtualProtectAddr
);

if (!success) {
    SDK::Logger::Warn("Hook installation failed");
    // Optional: Remove any partially installed hooks
    SDK::Hooks::Remove("Control.exe", "VirtualProtect");
} else {
    SDK::Logger::Info("Hook installed successfully");
}
```

## Logging Patterns

### Logger Usage

All SDK operations should use the centralized Logger instance. Logs go to stderr and can be redirected for development testing:

**Logging Levels:**
| Level | Severity | Use Case |
|-------|----------|----------|
| `debug` | DEBUG | Internal state, initialization progress |
| `info` | INFO | Normal operation, successful actions |
| `warn` | WARNING | Recoverable issues, potential problems |
| `error` | ERROR | Critical failures, startup errors |
| `critical` | CRITICAL | System shutdown required |

**Logging Examples:**
```cpp
// During initialization
SDK::Logger::Info("Plugin loading: Started");
SDK::Logger::Debug("Hook target: 0x7FFF12345678");
SDK::Logger::Warn("Memory region locked - retry in 1s");

// Hook installed successfully
SDK::Logger::Info("VirtualProtect hook active on target module");

// Initialization failure requires cleanup
SDK::Logger::Critical("Plugin failed to initialize. Exiting...");
```

## Code Structure Conventions

### Namespace Usage

All SDK components always never uses the ControlPluginSDK neither declare namespace on the code.
The namespaces on the code only been used if needed

```cpp
#include <>

void OnInitialization(InitParams params) {
    #include <SDK/Core/Logger.h>

    static Logger logger("Plugin Thread");
    logger.Info("Plugin iniciado!");
}
```

### Exception Handling

- **Validate all parameters** in public functions before use
- **Never let unhandled exceptions escape** - catch and log at minimum level `error` or higher
- Use specific exception types where applicable (e.g., `HookInstallException`)

**Example:**
```cpp
bool InitializeConfig(const std::string& configPath) {
    // Validate path exists
    if (!FileExists(configPath)) {
        Logger::Error("Config file not found: %s", configPath.c_str());
        throw ConfigLoadException(configPath);
    }

    try {
        // Process configuration
        std::ifstream file;
        file.open(configPath);
        return file >> configVars;
    } catch (const std::exception& e) {
        Logger::Error("Failed to load config: %s", e.what());
        return false;
    }
}
```

## Performance Patterns

### Memory Operations

- **Prefer small incremental reads** rather than large bulk dumps
- Use `IsReadable()` before any memory access
- Cache frequently accessed data structures in place

### Hook Performance Considerations

- MinHook overhead: ~50μs per install/uninstall cycle
- Runtime hook cost: negligible when target function is called
- Batch similar hooks together where possible (same address, different parameters)

---

*These code patterns should be followed consistently for all SDK usage. For detailed implementation examples, see the source files in `src/Core/`, `src/Dumper/`, and `src/hooking/`.*
