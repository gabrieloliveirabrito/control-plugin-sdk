# AGENTS.md - Critical Rules for Agents

## ⚠️ CRITICAL RULES (Don't Break)

### 1. Platform Target
**ALWAYS:** Project targets **Windows x64 exclusively** at runtime. All binaries (.dll/.exe) are Windows format, even when compiled on Linux with MinGW-w64.

- MinGW-w64 on Linux generates Windows-compatible DLLs
- Control Ultimate Edition runs natively on Windows (or via Wine on Linux)
- Never write code branches that execute differently based on compilation platform
- Use `#ifdef` only for build-time config, NOT runtime logic

### 2. Hooking Library
**ONLY:** Use **MinHook** through SDK wrappers (`SDK::Hooks::Install/Remove`). MinHook is the only allowed hooking library - no alternatives.

### 3. Namespace Usage
**ALWAYS:** Never prefix components with `ControlPluginSDK::` namespace.

## 📚 Documentation Links (Refer Here)

For detailed info, consult these files:

| Topic | Document Location |
|-------|-------------------|
| Target Game Specs | [`docs/game_info.md`](../docs/game_info.md) |
| Architecture & Modules | [`docs/architecture.md`](../docs/architecture.md) |
| Code Patterns (`Dump`, `IsReadable`) | [`docs/code_patterns.md`](../docs/code_patterns.md) |
| Build Config (MinGW/CMake) | [`docs/build_configuration.md`](../docs/build_configuration.md) |
| SPECS/ Templates | [`docs/roadmap_and_specs.md`](../docs/roadmap_and_specs.md) |
| Reverse Engineering DB | [`docs/reverse_engineering_database.md`](../docs/reverse_engineering_database.md) |
| Code Guidelines | [`docs/code_guidelines.md`](../docs/code_guidelines.md) |
| Build & Debugging | [`docs/build_and_debugging.md`](../docs/build_and_debugging.md) |
| Platform Rules | [`docs/important_notes.md`](../docs/important_notes.md) |

## 🛠️ Agent Tasks

### Building Project
```bash
# MinGW-w64 prerequisites
sudo apt install mingw-w64 cmake git build-essential

# Clone submodules (MinHook)
git submodule update --init --recursive

# Build Windows DLLs
cd build && make
# OR directly:
cmake .. -DCMAKE_CXX_COMPILER=g++
cmake --build .
```

### Writing Code
- Use `Dump(name, address, size)` for memory dumps
- Use `IsReadable(address, size)` before memory access  
- Log via `Logger::Info/Warn/Error/Critical` to stderr
- Validate all parameters, never let unhandled exceptions escape

### Feature Development
1. Create file in `SPECS/` with numeric prefix (e.g., `001-feature.md`)
2. Follow template from [`docs/roadmap_and_specs.md`](../docs/roadmap_and_specs.md)
3. MinHook is already in `external/minhook/`

### Reverse Engineering
- Consult `reverse-engineering/index.md` for known addresses
- Update database with verified findings only
- Keep hypotheses separate from confirmed facts

## 📝 Quick Reference Commands

| Task | Command |
|------|---------|
| Clean build | `rm -rf build/* && make clean && make` |
| Debug symbols | `cmake .. -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-g3"` |
| Force rebuild | `make clean && make src/SDK/Core/Logger.cpp.o` |

---

*This file contains critical rules and documentation references for agents. For complete details, see the corresponding docs in `docs/`.*
