# AGENTS.md - Critical Rules for Agents

## ⚠️ CRITICAL RULES (Don't Break)

### 1. Platform Target
**ALWAYS:** Project targets **Windows x64 exclusively** at runtime. All binaries
(.dll/.exe) are Windows format, even when compiled on Linux with MinGW-w64.

- MinGW-w64 on Linux generates Windows-compatible binaries
- Control Ultimate Edition runs natively on Windows (or via Wine on Linux)
- Never write code branches that execute differently based on compilation platform
- Use `#ifdef` only for build-time config, NOT runtime logic

### 2. Hooking Library
**ONLY:** Use **MinHook**, wrapped by the SDK's `Hook` class and lifecycle-managed
through `ControlSDK`. MinHook is the only allowed hooking library - no alternatives.

- Individual detours: `Hook::CreateAndEnable` / `Enable` / `Disable` / `Remove`
- Hook modules: classes with `static bool InstallHooks()` and
  `static void RemoveHooks()`, registered with `HOOK_REGISTER(ClassName)` in a
  linked `.cpp` file
- `ControlSDK::Initialize()` / `Shutdown()` own `Hook::Initialize()` /
  `Hook::Uninitialize()`; do not call those from a module

### 3. Namespace Usage
**ALWAYS:** Never prefix components with `ControlPluginSDK::` namespace.

## 📚 Documentation Links (Refer Here)

| Topic | Document Location |
|-------|-------------------|
| Current project state & build | [`README.md`](README.md) |
| Target Game Specs | [`docs/game_info.md`](docs/game_info.md) |
| Architecture & Modules | [`docs/architecture.md`](docs/architecture.md) |
| Code Patterns | [`docs/code_patterns.md`](docs/code_patterns.md) |
| Build Config (MinGW/CMake) | [`docs/build_configuration.md`](docs/build_configuration.md) |
| SPECS/ Templates | [`docs/roadmap_and_specs.md`](docs/roadmap_and_specs.md) |
| Reverse Engineering DB | [`docs/reverse_engineering_database.md`](docs/reverse_engineering_database.md) |
| Code Guidelines | [`docs/code_guidelines.md`](docs/code_guidelines.md) |
| Build & Debugging | [`docs/build_and_debugging.md`](docs/build_and_debugging.md) |
| Platform Rules | [`docs/important_notes.md`](docs/important_notes.md) |

Some `docs/` examples predate the static-library refactor and show a DLL,
`include/plugin.h`, or `SDK::Hooks`. Treat headers under `src/SDK/` and
`README.md` as the source of truth for the current API and layout.

## 🛠️ Agent Tasks

### Building Project

The SDK is a **static library** (`libControlPluginSDK.a`) targeting Windows x64.
Actual sources live under `src/SDK/...`; there is no `include/` tree.

```bash
# MinGW-w64 prerequisites
sudo apt install mingw-w64 cmake ninja-build git build-essential

# Clone submodules (MinHook)
git submodule update --init --recursive

# Direct MinGW build (default target: libControlPluginSDK.a)
make

# CMake + Ninja cross-build into build-cmake/
make cmake
```

Clean with `make clean` (removes `build/`, `build-cmake/`, and the archive).

### Writing Code

- Actual module paths are under `src/SDK/`:
  `Core/` (`ControlSDK`, `PluginRuntime`, `Logger`), `Dumper/` (`MemoryDumper`),
  `Game/Entity/` (`GlobalIDMap`, `EntityArchetype`, `EnemyArchetypeID`),
  `Game/Player/` (`PlayerAvatar`), `Graphics/` (`TextOverlay`,
  `NativeTextOverlay`), `Helper/` (`ModuleHelper`), `Hook/` (`Hook`),
  `Input/` (`Keyboard`, `Mouse`, `KeyCombo`).
- Use `MemoryDumper::Dump(name, address, size)` for dumps and
  `MemoryDumper::IsReadable(address, size)` before memory access.
- Logging: `PluginRuntime` calls `Logger::Init`; create a module-local
  `Logger logger("Name")` and call `logger.Info/Warn/Error/Critical/Debug`.
- `PLUGIN_REGISTER("Name", InitializeFn, UpdateFn, ShutdownFn)` emits `DllMain`
  and starts `PluginRuntime`; callbacks run on the runtime worker thread.
- Validate all parameters; never let unhandled exceptions escape plugin callbacks.

### Feature Development

1. Create a file in `SPECS/` with a numeric prefix (e.g., `004-feature.md`).
2. Follow the template from [`docs/roadmap_and_specs.md`](docs/roadmap_and_specs.md).
3. MinHook is already in `external/minhook/` and is compiled into the archive.
4. Update the reverse-engineering database for every validated game-layout or
   address finding.

### Reverse Engineering

Follow `docs/reverse_engineering_database.md` as the source of truth for the
database structure, investigation rules, evidence classification, and
persistence. Persist validated findings per entity under
`reverse-engineering/` (classes, structs, enums, globals, functions,
investigations) and keep `index.json` / `state.json` updated; validate JSON after
writing.

## Mandatory MCP Tool Compliance

1. NEVER invent tool names, arguments, function names, addresses, signatures or results.
2. Before using a Ghidra MCP tool, inspect its actual registered name and input schema.
3. Arguments MUST match the registered JSON schema exactly.
4. Never replace a required parameter with a guessed alternative.
5. If a tool call fails validation, inspect the error and correct the call using the reported schema.
6. Never simulate, reconstruct, or guess Ghidra results.
7. Never use conversation history or model knowledge as a substitute for querying Ghidra.
8. Every binary analysis statement must be supported by an actual MCP response.
9. If MCP data is unavailable, explicitly say so.

## 🔑 Mandatory Tool Usage and API Reference

### 1. Ghidra MCP: Strict API Compliance

There is **no static `docs/ghidra_mcp_methods.md` / `.json` snapshot** in this
repository. The authoritative reference for a Ghidra MCP call is the **live
tool schema exposed by the connected Ghidra MCP server**.

Required procedure:
- Discover the available tools through the MCP server's `tools/list`.
- Inspect the exact input schema of the tool you intend to call before calling it.
- Use only registered tool names and valid arguments; prefer the documented
  `program_name` (project path) to select a specific open program.
- If a tool is not exposed or fails validation, report the limitation instead of
  guessing another name or schema.
- Never fabricate a Ghidra result or call based on memory/other implementations.

### 2. REA and Other MCP Servers

The project is NOT restricted to Ghidra MCP.

The agent is explicitly allowed and encouraged to use:

- REA (Reverse Engineer Anything).
- Other connected MCP servers.
- Additional analysis and reverse-engineering tools.
- Tools exposed by the active agent environment.

For every MCP server:

1. Discover the tools actually available in the current environment.
2. Inspect their descriptions, input schemas and output formats.
3. Use only tools that are actually exposed and supported.
4. Follow the documentation and constraints specific to that tool.
5. Do not assume that one MCP server uses the same API as another.

The Ghidra MCP documentation restriction applies ONLY to Ghidra MCP calls. It
MUST NOT prevent the use of REA or other MCP tools.

When multiple tools can perform an operation, select the most appropriate one and
avoid unnecessary duplicate analysis.

### 3. Terminal, Bash and Filesystem Tools

The agent is explicitly allowed to use terminal and filesystem tools, including:

- Bash or the configured shell.
- File creation, reading, editing and writing tools.
- Command-line utilities.
- Scripts for data extraction, transformation and validation.
- Git and repository inspection tools.
- Python and other available scripting runtimes.

Use these tools whenever they are appropriate for the task.

Filesystem operations are the required mechanism for maintaining the
reverse-engineering database. Ghidra comments, MCP responses and console output
are NOT substitutes for persistent database files.

The agent MUST:
- Read existing files before modifying them.
- Preserve previously recorded information.
- Update individual entity files instead of creating monolithic databases.
- Validate JSON and other structured files after writing.
- Verify that changes were actually saved.
- Never claim successful persistence without checking the resulting files.

Respect the syntax of the configured shell when executing commands.

### 4. Tool Discovery and Capability Verification

Before declaring that an operation is impossible:

1. Inspect the available tools.
2. Check whether another connected MCP provides the required capability.
3. Check whether a terminal command, script or filesystem tool can perform the operation.
4. Consider using the underlying API directly when accessible and permitted.
5. Clearly distinguish unavailable functionality from functionality that has not yet been investigated.

The absence of a dedicated MCP method does NOT imply that the underlying operation is impossible.

### 5. Evidence and Source Attribution

Every tool result must be evaluated according to its actual evidence.

Classify findings as:

- `CONFIRMED`: Directly supported by tool output, binary evidence or verified source data.
- `INFERRED`: Strongly supported by multiple observations.
- `HYPOTHESIS`: Plausible interpretation that requires further investigation.
- `UNKNOWN`: Not established by available evidence.

Never promote a hypothesis to a confirmed fact simply because a tool returned a
plausible name or description.

### 6. Incremental Persistence Is Mandatory

Investigation and persistence are separate responsibilities.

Whenever a useful discovery is validated:

1. Record the evidence.
2. Update the corresponding entity file.
3. Update relevant references and indexes.
4. Validate the saved content.
5. Continue the investigation.

Do NOT accumulate discoveries in the conversation context with the intention of
saving everything later.

Do NOT finish an investigation while leaving validated findings only in console
output or conversation history.

### 7. Tool Selection Priority

Choose tools according to their capabilities, not according to an arbitrary
restriction to a single provider.

Examples:

- Ghidra MCP: program analysis, functions, data types, references and decompilation.
- REA: complementary reverse-engineering workflows and analysis.
- Other MCPs: specialized capabilities exposed by their respective servers.
- Terminal/Bash: filesystem operations, scripting, binary inspection and validation.
- Python: structured data processing and custom analysis.

Tools may be combined when doing so provides stronger evidence.

Never assume that one tool replaces another. Cross-validate important findings
whenever possible.

## 📝 Quick Reference Commands

| Task | Command |
|------|---------|
| Build static library (MinGW) | `make` |
| CMake + Ninja cross-build | `make cmake` |
| Clean build | `make clean && make` |
| Debug CMake build | `cmake -B build-cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE="$PWD/mingw-toolchain.cmake" -DCMAKE_BUILD_TYPE=Debug && cmake --build build-cmake` |
| Force rebuild one object | `rm -f build/SDK/Core/Logger.cpp.o && make` |

*This file contains critical rules and documentation references for agents. For
complete details, see the corresponding docs in `docs/` and the current project
state in `README.md`.*

### 🚀 Development and Workflow Protocols (Mandatory)

- **Namespace Path Correction:** If a namespace is defined using `::` (e.g.,
  `System::Core`), it MUST be mapped to a subdirectory structure (e.g.,
  `System/Core/`) because Windows paths do not support the `:` character. Any
  existing directory path violating this must be updated.
- **PR Workflow (Mandatory):** All PRs must adhere to strict branch naming
  conventions:
  - Features: `feat/nome`
  - Fixes: `fix/nome`
  - Tasks/Maintenance: `chore/nome`
  - Documentation: `docs/nome`
  - The **Target Branch** for *all* PRs is **always** `development`, and never `main`.
- **Deployment Cycle:** When explicitly requested to "make a PR," the agent must
  execute the full sequence: 1) Create detailed commits for all edits; 2) Create
  the Pull Request (PR); 3) Push the PR branch.
