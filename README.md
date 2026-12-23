# ControlPluginSDK

**SDK for developing plugins and mods for [Control Ultimate Edition](https://www.ea.com/games/control/control-ultimate-edition)**

---

## 🎮 About the Game

**Control Ultimate Edition** is a first-person action RPG developed by Remedy Entertainment, starring **Jesse Faden**. The game takes place in The Department of Control, a surreal floating office.

### Key Features

- **Setting**: Surreal architectural office in a vertical scale
- **Psychokinetic Powers**: Reality manipulation through the Ouroboros
- **Non-linear Narrative**: Multiple endings based on player actions
- **Complex Puzzles**: Unique physical-magical integration
- **Interconnected World**: Vertical environments that connect dynamically

### Available Editions

- **Standard Edition**: Base game
- **Ultimate Edition**: Includes additional DLC and expanded content

---

## 📚 Documentation

### Main Files

| File | Description |
| :--- | :--- |
| `docs/architecture.md` | SDK Architecture - modular structure and responsibilities |
| `docs/code_patterns.md` | Code patterns - SDK methods and hooks via MinHook |
| `docs/build_configuration.md` | Build - prerequisites, CMake/Makefile, outputs |
| `docs/roadmap_and_specs.md` | Roadmap - SPECS templates for new features |
| `docs/reverse_engineering_database.md` | Database - usage of index and known addresses |
| `docs/code_guidelines.md` | Guidelines - naming, errors, platform handling |
| `docs/build_and_debugging.md` | Debugging - clean builds, debug symbols |
| `docs/important_notes.md` | Critical notices - Windows target, MinHook only |
| `docs/support_and_contribution.md` | Contribution - docs, features, process |
| `docs/game_info.md` | Game Info - Control Ultimate Edition specs |

### SPECS Structure
New features will be documented in `SPECS/`:
- Numeric specifications (00X-feature-name.md)
- Public interface design
- Required dependencies and integrations

---

## 🏗️ Architecture

### Project Structure

```
ControlPluginSDK/
├── include/           # Public Headers (API)
│   └── plugin.h      # Main interface
├── src/               # Implementation
│   ├── Core/          # Logger, essential utilities
│   ├── Dumper/        # Memory analysis tools
│   ├── hooking/       # MinHook management
│   └── loader/        # Plugin initialization
├── external/          # Dependencies (MinHook)
└── build/             # Artifacts (.dll, .pdb)
```

### Main Components

| Component | Responsibility | Files |
| :--- | :--- | :--- |
| **Core** | Logger singleton, utilities | `src/Core/Logger.cpp` |
| **Dumper** | Memory dump/VTable analysis | `src/Dumper/MemoryDumper.cpp` |
| **Hook Manager** | MinHook wrapper | `src/hooking/` |
| **Plugin Loader** | Init/cleanup flow | `src/loader/` |

### Dependencies

- **MinHook**: Hooking (included via submodules)
- **CMake**: Build system (primary) / Makefile wrapper
- **Compiler**: MinGW-w64 GCC 16.2+ (Linux build host)
- **Target Platform**: Windows x64 (runtime)

---

## 🔧 Installation and Build

### Prerequisites

- CMake 3.20+
- GCC or Clang with C++17 support
- Windows (for native game builds)

### Build Commands

```bash
# Create build directory
mkdir build && cd build

# Compile (CMake)
cmake .. -DCMAKE_CXX_COMPILER=g++
cmake --build .

# Or using Makefile wrapper
make

# Full rebuild (clears cache)
rm -rf build/* && mkdir build && cd build && make
```

### DLL Export

After building, the files will be generated in `build/`:
- `ControlPluginSDK.dll` - Main plugin (Windows x64)
- `DebugSymbols.pdb` - Debug symbols (if enable build-type Debug)

**Important:** The SDK generates Windows binaries (.dll/.exe). When run on Linux via Wine, it uses the same Windows files.

---

## 📁 Project Structure

```
ControlPluginSDK/
├── AGENTS.md                    # Guidelines for AI agents
├── CMakeLists.txt               # Build configuration
├── Makefile                     # Linux build wrapper
├── README.md                     # Main documentation
├── docs/                        # Technical documentation
│   ├── architecture.md          # SDK modular structure
│   ├── code_patterns.md         # Methods and hooks patterns
│   ├── build_configuration.md   # Prerequisites, CMake
│   ├── roadmap_and_specs.md     # SPECS templates
│   ├── reverse_engineering_db.md # Database usage
│   ├── code_guidelines.md       # Naming, errors, platform
│   ├── build_and_debugging.md   # Clean builds, debug
│   ├── important_notes.md       # Critical notices
│   ├── support_and_contribution.md # Docs and contribution
│   └── game_info.md             # Control Ultimate Edition specs
├── external/                    # External dependencies
│   └── minhook/                # Hooking library
├── include/                     # Public Headers (API)
├── src/                         # SDK Implementation
│   ├── Core/                   # Logger, essential utilities
│   ├── Dumper/                 # Memory analysis tools
│   ├── hooking/                # MinHook management
│   └── loader/                 # Plugin init/cleanup
└── SPECS/                       # Feature specifications
    └── 00X-feature-name.md
```

**Key files:**
- `include/plugin.h` - Main public interface
- `src/plugin.cpp` - Interface implementation
- `build/ControlPluginSDK.dll` - Final plugin (Windows x64)

## ⚠️ Important Notices

### Reverse Engineering
Follow `docs/reverse_engineering_database.md`:
- **Never invent** memory addresses or RVAs
- Document evidence before implementing internal functions
- Use Ghidra and runtime inspection when necessary
- Distinguish between confirmed facts and speculations

### Platform Targeting
Follow `docs/important_notes.md`:
- **Never** use different executable branches based on compiled platform
- Code runtime is always Windows - MinGW-w64 generates Windows .dll/.exe
- Use `#ifdef` only for build-time config, not runtime logic

### Hooks and MinHook
Follow `docs/code_patterns.md`:
- MinHook is accessible only through the SDK abstraction
- Ensure proper initialization and shutdown

---

### 🔑 Mandatory Ghidra MCP API Reference
**ATTENTION: CRITICAL RULES ENFORCEMENT**
Every method or function in the Ghidra MCP must be consulted and used **exclusively** as documented in `docs/ghidra_mcp_methods.md` and `docs/ghidra_mcp_methods.json`.
It is **strictly forbidden** to invent, assume, or use any Ghidra MCP method that is not listed. These documents are the single source of truth for all Ghidra calls.

- Safe cleanup when removing hooks

---

## 🔄 Developing with Consumer Plugins

Follow `docs/code_guidelines.md`:

1. Modify the public API only considering existing consumers
2. Keep the interface independent of the internal game implementation
3. Avoid plugins consuming internal SDK headers
4. Validate integration by inspecting consumer plugins
5. **Never** move gameplay behavior into the SDK

The SDK provides capabilities; plugins decide how to use them.

---

## 🧪 Build and Validation

### Before Changing Build Configuration

1. Inspect existing `CMakeLists.txt`
2. Understand how MinHook is linked
3. Preserve compatibility with consumer plugin

### After Code Changes

- Compile the SDK using `make` or `cmake --build .`
- Test with a simple consumer plugin (if available)
- Validate hooks and memory access

---

## 📝 Contribution

Follow `docs/support_and_contribution.md`:

- Read `docs/code_guidelines.md` before creating new code
- Use PascalCase naming patterns, `ControlPluginSDK::` prefix must never be used
- Document new features in SPECS/ with numeric templates
- Test build output in a Windows environment (if possible)

---

## 📜 License

This SDK is developed for educational purposes and reverse engineering research. See the Control Ultimate Edition EULA for terms of use.

---

## 🔗 Useful Links

- [Control Ultimate Edition on EA](https://www.ea.com/games/control/control-ultimate-edition)
- [Remedy Entertainment](https://www.remedyentertainment.com/)
- [PCGamingWiki - Control](https://pcgamingwiki.com/wiki/Control)
- [Epic Games Store](https://store.epicgames.com/en-US/p/control--ultimate-edition)
- [MinHook Documentation](https://github.com/TsudaKageyu/minhook)

---

**Developed in C++17, built with CMake. Hooks via MinHook.**

*Project maintained for educational purposes only. Control Ultimate Edition is copyrighted by Remedy Entertainment and 505 Games.*