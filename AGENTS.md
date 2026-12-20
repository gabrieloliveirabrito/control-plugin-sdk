# AGENTS.md

## Project Overview

`ControlPluginSDK` is a reusable C++ SDK for developing native plugins and mods for **Control Ultimate Edition**.

The SDK is responsible for all interaction with the game's internal systems, including memory management, module resolution, hooks, RTTI, entity management, and game-specific functionality.

The primary consumer is `EternalFireFix`, a separate plugin repository.

The goal is to expose a clean, reusable, high-level C++ API so plugin developers can implement gameplay behavior without needing to understand the game's internal memory layout or reverse-engineering details.

## Core Architecture

The architecture has two strict layers:

### ControlPluginSDK

Owns all interaction with the game:

- Process and module information.
- Memory reading and writing.
- Address and RVA resolution.
- Internal function resolution.
- Hooks and detours.
- MinHook integration.
- RTTI and object inspection.
- Game-specific structures and classes.
- Entity spawning and management.
- Actors, components, and other game systems.
- Internal logging and debugging utilities.

All game-specific implementation details must remain inside the SDK.

### Consumer Plugins

Plugins consume the SDK through its public API.

A plugin must not:

- Read or write game memory directly.
- Resolve module addresses or RVAs.
- Use absolute addresses or offsets.
- Resolve internal game functions.
- Include or use MinHook directly.
- Depend on internal game DLL names.
- Reimplement functionality already provided by the SDK.
- Know how internal SDK systems are implemented.

A plugin should express **what it wants to do**, not **how the game internally performs it**.

Example of the intended API:

```cpp
DynamicEntitySpawner spawner;
spawner.Spawn("NPC_Example", transform);
```

The example illustrates the desired abstraction. Do not assume that this API is already implemented.

## Architectural Principles

1. **Encapsulation is mandatory.** Internal game details must never leak into consumer plugins.
2. **Public APIs must be reusable.** Avoid APIs designed exclusively around one plugin's behavior.
3. **Prefer simple abstractions.** Do not introduce unnecessary managers, factories, registries, or layers.
4. **Do not overengineer.** Create classes and abstractions when there is a demonstrated need.
5. **Keep responsibilities separated.** Memory management, hooks, game systems, and plugin behavior must not become tightly coupled.
6. **Preserve existing functionality.** Do not rewrite working systems without a concrete reason.
7. **Keep implementation details private.** Expose only what consumers need.
8. **Avoid premature generalization.** A game-specific implementation can remain game-specific until there is a real need for broader support.

## Reverse Engineering Workflow

Reverse engineering is an important part of this project.

The agent is expected to investigate the game's executable and internal DLLs using the available tools, including:

- Ghidra.
- OGhidra MCP.
- RTTI information.
- Export tables and ordinals.
- Disassembly and decompilation.
- Runtime memory inspection.
- Debug logs and controlled in-game tests.

### Evidence Requirements

Never invent or assume:

- Memory addresses.
- RVAs.
- Function signatures.
- Calling conventions.
- Class layouts.
- Vtable structures.
- Object ownership.
- Function behavior.
- Parameter meanings.

Before implementing an internal function:

1. Locate the function in the relevant binary.
2. Inspect its callers and callees.
3. Analyze its calling convention and parameters.
4. Inspect relevant structures and types.
5. Determine whether the function can safely be called from the SDK.
6. Record the evidence supporting the implementation.

Distinguish confirmed facts from hypotheses.

When something is uncertain, investigate further instead of silently treating an assumption as fact.

### MCP Tool Usage and Anti-Loop Rules

Use the connected Ghidra MCP tools to gather reverse-engineering evidence directly. Do not replace tool execution with repeated planning or speculative descriptions of what might be possible.

Tool discovery

1. Treat the live MCP tool catalog and each tool's actual schema as the source of truth.
2. Before calling an unfamiliar tool, inspect its exact name, description, required parameters, optional parameters, and accepted value formats.
3. Do not invent tool names, namespaces, actions, parameter names, address formats, or capabilities.
4. Do not assume that a summarized tool list is the complete catalog. If the available catalog is ambiguous or incomplete, inspect the actual MCP response once and report what it contains.
5. Do not repeatedly rediscover the catalog after the available tools and schemas have already been established in the current task.
   Investigation execution
6. Start from the concrete target already identified by the task, such as a binary, function address, symbol, or type.
7. Use the most direct available operation to inspect that target. An address is sufficient to begin function analysis; finding a mangled symbol or demangling it is not a prerequisite unless the selected operation explicitly requires one.
8. Prefer evidence in this order when the tools support it: function metadata and decompilation; callers and callees; cross-references; disassembly; referenced globals and types; control-flow or call graphs.
9. Use RTTI, symbol searches, exports, or broader program searches only when they answer a specific unresolved question. Do not repeat successful discovery steps without a reason.
10. After each tool call, inspect its actual result and choose the next operation based on that result. Do not generate a new investigation plan that merely restates completed work.
11. If an operation fails, preserve the literal error, identify the specific mismatch or missing capability, and make a targeted correction. Do not restart the entire workflow.
12. If the tool does not support the requested operation, state that limitation and use the closest available evidence-producing operation. Do not pretend that an alternative is equivalent to decompilation or runtime validation.
    Progress and anti-loop discipline

- Maintain a short progress ledger with three categories: confirmed, attempted/failed, and still unknown.
- Mark a step complete only when the tool returned supporting evidence. A successful connection or tool invocation alone does not prove that the target was analyzed.
- Never repeat an operation that already succeeded unless new evidence gives a concrete reason to do so.
- Never repeat a failed operation with identical arguments. A retry must change something specific and explain why.
- Do not spend multiple steps investigating how to use a tool when its schema is already available.
- Do not keep proposing the same next move under different wording. Every next move must produce new evidence or resolve a named blocker.
- If two targeted attempts fail for the same underlying reason, stop and report the blocker instead of looping.
- Keep the user informed with concise findings: what was queried, what the tool actually returned, what that establishes, and the next concrete action.
- Do not claim that analysis, decompilation, implementation, or validation occurred unless the corresponding evidence is present.
  Task focus

For the current entity-spawning investigation, prioritize the already identified function at 0x18007DDD0 in coregame_rmdwin10_f.dll. Do not repeat binary identification, section verification, or successful RTTI listing unless new evidence makes one of those steps necessary. The immediate goal is to obtain function-level evidence and trace its callers, callees, references, and related structures. Keep the broader entity-spawning objective in view, but do not jump to implementation before the function's behavior and calling requirements are supported by evidence.

### Runtime Validation

Static analysis is not sufficient to guarantee that an implementation works.

Whenever possible:

1. Identify a legitimate execution path inside the game.
2. Use hooks to observe actual runtime arguments and behavior.
3. Compare runtime observations with Ghidra analysis.
4. Validate the implementation through in-game testing.

Do not call an internal function manually just because its address and apparent signature are known.

Consider ABI compatibility, object lifetime, parameter ownership, callbacks, memory alignment, and other runtime requirements.

## Hooks

Hook management belongs entirely to the SDK.

- MinHook must only be accessed by SDK implementation files.
- Consumers must use the SDK's public hook abstractions when necessary.
- Hook initialization and shutdown must be managed consistently.
- Original function pointers must retain their correct types and calling conventions.
- Hook removal and resource cleanup must be handled safely.
- Avoid creating a global hook manager unless actual requirements justify it.

## Memory Management

All game memory access must be encapsulated by the SDK.

- Centralize module and address resolution.
- Never expose hardcoded absolute addresses through public APIs.
- Keep RVAs and offsets in internal implementation details.
- Validate pointers before dereferencing them whenever possible.
- Respect object lifetime and memory ownership.
- Do not assume that an address remains valid across game sessions.

Runtime module bases can change between executions. Always resolve addresses relative to the appropriate module at runtime.

## C++ Guidelines

- Use C++17 unless an existing project constraint requires otherwise.
- Prefer clear, strongly typed interfaces.
- Use RAII where it improves resource safety.
- Avoid unnecessary raw ownership.
- Keep headers focused on public declarations.
- Keep implementation details in `.cpp` files whenever possible.
- Avoid unnecessary templates and complex metaprogramming.
- Use `const` correctness.
- Avoid duplicated functionality.
- Follow the naming and formatting conventions already established in the repository.

Do not introduce external dependencies without a concrete justification.

MinHook is an existing SDK dependency. Do not add another hooking library.

## Project Structure

Follow the existing repository structure.

The current organization includes:

```text

ControlPluginSDK/

├── src/
│   └── SDK/
│       ├── Core/
│       ├── Debug/
│       ├── Helper/
│       ├── Hook/
│       └── Game/
└── external/
    └── minhook/
```

This is a directional organization, not a requirement to create every directory or class immediately.

Create new directories and classes only when needed.

Keep game-specific functionality under `Game/`, and generic SDK infrastructure outside it.

## Build and Validation

The SDK is built as a static library and consumed by plugins.

The project supports MinGW and CMake builds.

Before changing build configuration:

1. Inspect the existing `Makefile`.
2. Inspect `CMakeLists.txt`.
3. Understand how MinHook is linked.
4. Preserve compatibility with the consumer plugin.

After code changes:

- Build the SDK using the repository's existing build targets.
- Check compiler errors and warnings.
- Ensure public headers can be consumed by the plugin.
- Verify that the SDK does not introduce unresolved symbols.
- Do not claim that runtime functionality works without in-game validation.

Do not invent build commands. Inspect the actual build configuration when necessary.

## Working with the Consumer Plugin

The consumer plugin is maintained in a separate repository.

When changing the SDK public API:

1. Consider how a consumer will use the new functionality.
2. Keep the interface independent of internal game implementation.
3. Avoid requiring consumers to include internal SDK headers.
4. Ensure the static library and public headers remain compatible.
5. If necessary, inspect the consumer plugin to validate integration.

Do not move plugin-specific gameplay behavior into the SDK.

The SDK provides capabilities. The plugin decides how to use them.

## Development Workflow

Work incrementally.

For each task:

1. Understand the existing implementation.
2. Investigate the relevant game behavior if necessary.
3. Identify the smallest change that achieves the objective.
4. Implement the functionality in the correct architectural layer.
5. Build and validate the SDK.
6. Report what was implemented and what remains unverified.

Prefer a working, tested feature over a large unfinished abstraction.

Do not spend time creating infrastructure unrelated to the current objective.

## Current Development Priority

The immediate objective is to achieve reliable entity spawning in Control Ultimate Edition.

Prioritize investigating and implementing the complete entity spawning flow, including:

- DynamicEntitySpawner.
- Entity archetype resolution.
- GlobalIDPointer and related structures.
- Spawn function parameters and calling conventions.
- Transform handling.
- Callback requirements.
- Entity initialization and lifecycle.

The implementation must expose a clean SDK interface.

The consumer plugin should eventually be able to spawn an entity without knowing any of these internal details.

Do not consider the feature complete until it has been validated in-game.

## Completion Reports

At the end of each task, report:

- What changed.
- Which files were modified.
- What was confirmed through reverse engineering.
- What remains hypothetical or unverified.
- Build and validation results.
- Any limitations or known risks.

Never report a successful implementation based only on successful compilation.
