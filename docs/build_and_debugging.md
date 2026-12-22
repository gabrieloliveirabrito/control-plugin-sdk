# Build and Debugging

## Clean Build Procedures

### Basic Clean Build

The standard procedure for building from scratch or after modifications:

```bash
# Navigate to build directory and run compilation
cd build && make
# OR directly with CMake:
cmake .. -DCMAKE_CXX_COMPILER=g++
cmake --build .
```

### Full Clean/Rebuild Build

For a complete rebuild from source files (removing all cached builds):

```bash
# Navigate to project root and clean everything
cd .. && rm -rf build/*

# Recreate build directory and compile fresh
mkdir build && cd build && make
```

This ensures:
- All compiled artifacts are removed
- Cached object files are cleared
- CMake cache is regenerated (if using CMake)
- Fresh compilation of all source files

### Force Rebuild of Specific Components

To rebuild only specific components:

```bash
# Force rebuild of Logger component
make clean
make src/SDK/Core/Logger.cpp.o

# Or with CMake:
rm -rf build/* && mkdir build && cd build
cmake .. -DCMAKE_CXX_COMPILER=g++
cmake --build . --target Logger
```

---

## Debug Symbols

### Debug Builds for Development

Debug builds include symbol information for inspection and debugging tools like GDB or Visual Studio.

**Build with debug symbols:**
```bash
cmake .. \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-g3"
cmake --build .
```

### Debug Build Targets

| Setting | Command | Purpose |
|---------|---------|---------|
| `-DCMAKE_BUILD_TYPE=Debug` | Enable debugging features | Symbol generation, debug info |
| `-DCMAKE_CXX_FLAGS="-g3"` | Enhanced debugging flags | Full symbol information |
| `make debug` | Quick debug build | Pre-configured debug settings |

**Debug Symbols:**
- **Location**: `build/DebugSymbols.pdb` (generated file)
- **Use Cases**: 
  - Stack trace analysis
  - Variable inspection in GDB
  - Memory corruption debugging
  - Runtime profiling

---

## Testing Guidelines

### Unit Test Strategy

Testing for ControlPluginSDK should focus on:

1. **Hook installation validation** - Verify MinHook works correctly
2. **Memory access safety** - Confirm `IsReadable()` prevents violations
3. **Plugin initialization flow** - End-to-end startup sequence
4. **Error handling scenarios** - Invalid inputs, missing files, etc.

### Test Commands

```bash
# Run all tests (if test framework configured)
cd build && make test

# Run specific test component
make src/SDK/Core/Logger.test.o
```

---

## Debug Build Checklist

When debugging a plugin issue:

- [ ] Enable `-DCMAKE_BUILD_TYPE=Debug` flag during CMake configuration
- [ ] Use `-g3` or equivalent for maximum symbol information
- [ ] Ensure `DebugSymbols.pdb` exists in build directory
- [ ] Test plugin with multiple game configurations (clean installations)
- [ ] Enable verbose logging via `Logger::Debug()` messages
- [ ] Check error logs via `Logger::Error()` and `Logger::Warn()`

---

## Common Build Errors

### GCC vs MinGW Error

**Error:**
```
error: unknown target option '-mwindows'
```

**Cause**: Using pure GCC compiler instead of MinGW-w64  
**Fix**: Use the correct x86_64-mingw-w64 compiler:
```bash
# Correct compiler path
g++ -m64 ... (from mingw-w64 directory)
# OR configure in CMake
cmake .. -DCMAKE_CXX_COMPILER=g++
```

### Missing Submodules Error

**Error:**
```
CMake Error: Could not find MinHook
```

**Cause**: External dependencies not cloned  
**Fix**: Clone submodules before building:
```bash
git submodule update --init --recursive
cd external/minhook && git clone <repo>  # if using local fork
```

### Cache File Conflicts

**Error:**
```
CMake Error: Could not read CMakeCache.txt
```

**Cause**: Corrupted or stale cache file  
**Fix**: Delete cache and rebuild:
```bash
rm -rf build/CMakeCache.txt && rm -rf build/*
mkdir build && cd build && make
```

---

## Build Verification Steps

After building, verify the output:

| Check | Command | Expected Result |
|-------|---------|-----------------|
| DLL exists | `ls -l ControlPluginSDK.dll` | File ~50-100 KB size |
| Executable format | `file ControlPluginSDK.dll` | Should indicate Windows PE executable |
| Load in game | Verify checksums | DLL loads without crashing |

---

*This document describes build procedures, debug configuration, and troubleshooting for the ControlPluginSDK. Always start with a clean build when testing changes.*
