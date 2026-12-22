# Code Guidelines

## General Conventions

### 1. Naming Conventions

#### SDK Components

All SDK components never uses the `ControlPluginSDK::` prefix for explicit namespace usage:

```cpp
#include <plugin.h>

void OnInitialization(InitParams params) {
}
```

#### PascalCase Names

All public functions, classes, and structures must use PascalCase according to modern C++ conventions:

```cpp
// Valid
class MemoryDumper;
std::string Dump(void* address, size_t size);
bool IsReadable(address, size);

// Invalid
class memoryDumper;        // camelCase
void dump(address, size);  // lower_snake_case or PascalCase is required
```

#### Comments in English

All comments and documentation strings must be written in **English** while keeping identifier names in English:

```cpp
/**
 * Validates that the provided address is readable.
 * @param address Memory address to validate
 * @return true if address is readable, false otherwise
 */
bool ValidateAddress(void* address);
```

---

## Error Handling Guidelines

### 2. Parameter Validation

All public functions must validate their parameters before use:

```cpp
bool Initialize(const std::string& configPath) {
    // Validate parameters in all public functions
    if (configPath.empty()) {
        throw InvalidArgumentException("Config path cannot be empty");
    }
    
    // Additional validation checks here
}
```

### 3. Error Logging via Logger

All errors must be logged through the appropriate Logger level:

| Level | When to Use | Example |
|-------|-------------|---------|
| `info` | Normal operation, successful actions | "Config loaded successfully" |
| `warn` | Potential problems, recoverable issues | "Warning: Config path not found" |
| `error` | Critical failures, startup errors | "Failed to load config" |
| `critical` | System shutdown required | "Plugin initialization failed" |

```cpp
if (hookInstallFailed) {
    Logger::Error("Hook installation failed at %s", targetAddress);
    throw HookException(targetAddress, hookPoint);
}
```

### 4. Never Let Unhandled Exceptions Escape

All exceptions must be caught and logged:

```cpp
try {
    void* result = PerformOperation(addr);
} catch (const std::exception& e) {
    Logger::Error("Exception occurred: %s", e.what());
    // Cleanup resources here
    return false;  // Return success=false, not throwing
}
```

---

## Platform Handling Guidelines

### 3. Platform Conditionals for Build Only

The code is always targeting Windows, but **build-time configuration** uses `#ifdef` for platform detection:

```cpp
// Code structure: Always target Windows
#ifdef _WIN32
    // Windows-specific initialization
    InitializeWindowsPlugin();
#else
    // Linux/GNU build-only code (never executed at runtime)
    SetupLinuxCompilerSettings();
#endif
```

**Important Notes:**

1. **Never use `#ifdef _WIN32` for code branches** - the code is always Windows, regardless of compiler platform
2. The project targets **Windows exclusively** - all runtime code is Windows-compatible
3. MinGW-w64 on Linux only generates Windows binaries - it does not create Linux execution environment

```cpp
// Correct: Platform-specific BUILD configuration
#ifdef _DEBUG
    // Debug symbols enabled during build
    Logger::Debug("Debug mode active");
#else
    // Release mode optimization flags applied
    Logger::Info("Optimized build");
#endif
```

---

## MinHook Integration Guidelines

### 4. MinHook Usage

**MinHook is the only allowed hooking library.** All memory modifications must go through MinHook wrappers provided by the SDK.

#### Required Pattern

1. **Validate target address** before hooking
2. **Install hook through wrapper function**
3. **Verify hook success** via runtime check
4. **Remove hook on cleanup**

```cpp
// Install hook with validation
bool success = HookManager::Install(
    "Control.exe", 
    "target_function_name",
    0x7FFF...address_here
);

if (!success) {
    Logger::Warn("Failed to install hook - manual intervention may be needed");
}
```

### 5. Memory Protection Rules

- Always verify page permissions before memory access
- Use `IsReadable(address, size)` before reading memory
- Respect virtual memory protection when modifying game data

---

## Additional Guidelines

### Code Quality

- **Validate parameters** in all public functions (check for null pointers, invalid addresses)
- **Log errors** via appropriate Logger levels (warn/error/critical)
- **Never let unhandled exceptions escape** - catch and handle all exceptions
- **Follow naming conventions** (PascalCase, ControlPluginSDK:: prefix must never be used)
- **Use English in comments** while keeping identifiers in English

### Build-Time Configuration Only

```cpp
// Correct: Platform-specific BUILD configuration only
#ifdef _DEBUG
    // Debug-only code (build-time settings)
    CMAKE_CXX_FLAGS += "-g3";  // Debug symbols
#else
    // Release build flags
    CMAKE_CXX_FLAGS += "-O2";  // Optimization enabled
#endif
```

### Always Target Windows

**The project always targets Windows runtime.** Never write code branches that execute differently based on the compilation platform. Use `#ifdef` only for:
- Build-time configuration (`_DEBUG`, `_GLIBCXX_USE_CXX11_ABI`)
- Compiler-specific options (MinGW-w64 GCC flags vs MSVC)

```cpp
// Always Windows-compatible runtime code
void SafeRead(void* address, size_t size) {
    if (IsReadable("memory_region", address, size)) {
        // Read from game memory safely
    } else {
        Logger::Error("Failed to read protected memory region");
    }
}
```

---

*These guidelines ensure consistent code quality and compatibility with the ControlPluginSDK's Windows-only target platform.*
