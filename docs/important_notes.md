# Important Notes

## ⚠️ Critical Guidelines for Developers

### 1. Single Windows Target Rule

**ABSOLUTE RULE:** The project targets Windows exclusively as the final execution target. All binaries (`ControlPluginSDK.dll`, `Control.exe`) are **Windows executables**.

| Aspect | Platform | Details |
|--------|----------|---------|
| Compilation Platform | Linux with MinGW-w64 | GCC 16.2+ for compatibility |
| Target Runtime | Windows x64 | Native Windows environment |
| Game Execution | Wine (on Linux) OR native Windows | Uses same Windows DLLs/EXEs |

**Key Takeaway:** Never write code branches that execute differently based on the compilation platform (`#ifdef _WIN32` for runtime logic is incorrect). All **runtime** code must be compatible with Windows execution.

```cpp
// INCORRECT: Platform-specific runtime code
#ifdef _WIN32
    // This branch will NEVER execute at runtime
    InitializeLinuxSpecific();
#endif

// CORRECT: Always Windows-compatible runtime code
InitializeWindowsPlugin();  // Always executes, always Windows
```

### 2. MinHook as the Only Hooking Library

**MinHook is the only allowed hooking library.** This restriction ensures:

- Code remains clean and verifiable
- Plugin instability is minimized through a single, tested library
- Consistent behavior across all plugin developments

**Rules:**
1. Never use alternative hooking libraries
2. All memory modifications must go through MinHook wrappers
3. Validate MinHook's compatibility with the target game module

### 3. Logger Output Convention

The `Logger` singleton outputs to **stderr by default**, making it ideal for development environments:

- **Development**: Redirect output easily via terminal
```bash
./build/ControlPluginSDK.dll 2>&1 | less
```
- **Production**: Can be redirected to custom log files if needed
- **Levels**: `info`, `warn`, `error`, `critical`

### 4. DLL Compatibility with Control Plugin Loader

DLLs must be compatible with the **Control Plugin Loader** mechanism:

- Verify checksums match expected plugin exports
- Ensure export table contains required symbols
- Test loading in a clean game environment before deployment

**Common Issues:**
- Mismatched architecture (x64 vs x86)
- Incorrect linker flags causing import/export issues
- Missing Windows-specific runtime dependencies

### 5. Avoid Linux Platform Conditionals

**DO NOT USE `#ifdef _WIN32` for code branches.** The code is **always Windows**, regardless of where it's compiled or the compiler used.

```cpp
// CORRECT: Compile-time configuration only
#ifdef _DEBUG
    // Debug symbols, test assertions
    CMAKE_CXX_FLAGS += "-g3";
#else
    // Release build optimization flags
    CMAKE_CXX_FLAGS += "-O2";
#endif

// Always Windows-compatible runtime code
void SafeMemoryAccess(void* addr, size_t size) {
    if (IsReadable("memory_region", addr, size)) {
        // Read from game memory safely
    } else {
        Logger::Error("Failed to read protected memory region");
    }
}
```

**Rationale:** MinGW-w64 on Linux generates Windows binaries - there is no "Linux runtime" for the SDK. The `#ifdef` checks above are **compile-time settings only**.

### 6. MinGW-w64 Environment Usage

MinGW-w64 on Linux is used **only to generate Windows binaries** in a Linux environment:

```
Compilation:        ┌──────────────────────────┐
    Linux (MinGW) → │ MinGW-w64 GCC 16.2+    │ → Output: Windows .dll/.exe
                    └──────────────────────────┘
                         ↓
                    Runtime:   Native Windows OR Wine on Linux
```

**Key Points:**
- Never compile with pure GCC (`gcc` command) - produces Linux binaries incompatible with Control
- Use `mingw-w64-x86_64-g++` compiler for proper cross-compilation output
- All generated DLLs are native Windows format (.dll, not .so or .a)

---

## Additional Important Notes

### 7. Never Substitute Another Game from the Remedy Catalog

**Target game is strictly Control Ultimate Edition:**
- Developer: **Remedy Entertainment**
- Publisher: 505 Games (original), Remedy Entertainment (current)
- Engine: Northlight
- Release Date: August 27, 2019
- Platforms: Windows x64, PS4/5, Xbox One/Series X|S

### 8. Do Not Invent Game Information

Use **official sources** when researching game-specific behavior:

| Source | Description |
|--------|-------------|
| PCGamingWiki | Comprehensive technical information for Control |
| Epic Games Store | Official store listings and specs |
| Steam (Store Page) | Platform documentation and requirements |
| CanMyPC | Verified system requirements |

### 9. System Requirements Reference

**Minimum Requirements:** Windows 7 x64, i5-4690, 8 GB RAM, GTX 780 (DX11), 42 GB storage  
**Recommended:** Windows 10 x64, i5-7600K/Ryzen 5 1600X, 16 GB RAM, RTX 2060 (DX12), 42 GB storage

---

*Maintained document to guide consistent ControlPluginSDK development. Always refer to these notes when making decisions about platform targeting, tool usage, or plugin behavior.*
