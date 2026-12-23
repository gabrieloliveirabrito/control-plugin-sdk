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
All detailed guidelines, including the database structure, investigation rules, and procedures, must be followed according to `docs/reverse_engineering_database.md`. Always consult this file for the source of truth regarding Ghidra database interaction.


## Mandatory MCP Tool Compliance

Ghidra MCP is the single source of truth for binary analysis.

1. NEVER invent tool names, arguments, function names, addresses, signatures or results.
2. Before using a Ghidra tool, inspect its actual registered name and input schema.
3. Arguments MUST match the registered JSON schema exactly.
4. Never replace a required parameter with a guessed alternative.
5. If a tool call fails validation, inspect the error and correct the call using the reported schema.
6. Never simulate, reconstruct, or guess Ghidra results.
7. Never use conversation history or model knowledge as a substitute for querying Ghidra.
8. Every binary analysis statement must be supported by an actual MCP response.
9. If MCP data is unavailable, explicitly say so.

### 🔑 Mandatory Ghidra MCP API Reference
**ATTENTION: CRITICAL RULE REINFORCEMENT**
Every method or function in Ghidra MCP must be consulted and used **exclusively** as documented in `docs/ghidra_mcp_methods.md` and `docs/ghidra_mcp_methods.json`.
It is **strictly forbidden** to invent, assume, or use any Ghidra MCP method that is not listed. These documents are the single source of truth for all Ghidra calls.


## 📝 Quick Reference Commands

| Task | Command |
|------|---------|
| Clean build | `rm -rf build/* && make clean && make` |
| Debug symbols | `cmake .. -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-g3"` |
| Force rebuild | `make clean && make src/SDK/Core/Logger.cpp.o` |

*This file contains critical rules and documentation references for agents. For complete details, see the corresponding docs in `docs/`.*

### 🚀 Development and Workflow Protocols (Mandatory)
*   **Namespace Path Correction:** If a namespace is defined using `::` (e.g., `System::Core`), it MUST be mapped to a subdirectory structure (e.g., `System/Core/`) because Windows paths do not support the `:` character. Any existing directory path violating this must be updated.
*   **PR Workflow (Mandatory):** All PRs must adhere to strict branch naming conventions:
    *   Features: `feat/nome`
    *   Fixes: `fix/nome`
    *   Tasks/Maintenance: `chore/nome`
    *   Documentation: `docs/nome`
    *   The **Target Branch** for *all* PRs is **always** `development`, and never `main`.
*   **Deployment Cycle:** When explicitly requested to "make a PR," the agent must execute the full sequence: 1) Create detailed commits for all edits; 2) Create the Pull Request (PR); 3) Push the PR branch.
