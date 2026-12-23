# Reverse Engineering Database

An evidence-based knowledge base for reverse engineering Control (2019) using Ghidra.

## Goals

- Preserve discoveries across sessions.
- Organize knowledge by entity, never in monolithic files.
- Require verifiable evidence for technical claims.
- Persist discoveries immediately.
- Minimize unnecessary context and repeated tool calls.

## Directory Structure

```text
reverse-engineering/
├── README.md
├── AGENTS.md
├── index.json
├── state.json
├── docs/
│   ├── evidence.md
│   ├── persistence.md
│   └── investigation.md
├── classes/
│   └── <ClassName>/
│       ├── <ClassName>.json
│       ├── <ClassName>.md
│       ├── fields.json
│       ├── methods.json
│       └── references.json
├── structs/
├── enums/
├── globals/
├── functions/
│   └── standalone/
├── investigations/
└── history/
    └── calls.jsonl
```

## Organization Rules

- Each class, struct, and enum has its own directory.
- Class fields, methods, and references belong to that class.
- Standalone functions have individual files.
- Each global variable has its own file.
- Never create monolithic JSON files containing all entities.
- Use references instead of duplicating entity data.
- Namespace Path Correction: If a namespace is defined using `::` (e.g., `System::Core`), it MUST be mapped to a subdirectory structure (e.g., `System/Core/`) because Windows paths do not support the `:` character. Any existing directory path violating this must be updated.

## Index and State

**`index.json`** is a lightweight catalog containing identifiers, types, paths, addresses, and investigation statuses. Never store complete entity data here.

**`state.json`** tracks the active investigation, current entity, progress, and next action. Keep it small.

## Ghidra MCP: Mandatory Tool Validation

**Never assume that zero results mean the binary contains no functions.**

An MCP response reporting `0 resources` is not evidence that Ghidra has no functions. MCP Resources and MCP Tools are separate mechanisms.

Before investigating:

1. Inspect the available MCP Tools and their descriptions and parameter schemas.
2. Identify the actual tools for listing programs, listing functions, searching functions, and decompiling.
3. Verify that the intended Ghidra program is loaded and active.
4. Confirm the program name, executable, architecture, and address range.
5. Use the function-listing tool with valid parameters.
6. Use the function-search tool with a known function name or address whenever possible.
7. Inspect the complete tool response, including errors, filters, pagination, and result structure.

### When Function Queries Return Zero

If `list functions` or `search functions` returns zero results:

1. Do not immediately conclude that the program has no functions.
2. Check whether the correct program is selected.
3. Check whether the tool requires an address range, name pattern, limit, offset, or other parameters.
4. Verify whether the search is case-sensitive or requires an exact symbol name.
5. Check whether the query is searching defined functions, symbols, or another category.
6. Test the tool against a function already visible in Ghidra's Function Manager.
7. Try a known function address and an exact known function name separately.
8. Check whether pagination or result limits are hiding additional results.
9. Compare the tool output with Ghidra's own Function Manager and Symbol Tree.
10. If results remain empty, report the exact tool, arguments, response, and unresolved cause.

Do not fabricate function names or results to compensate for empty responses.

Do not repeatedly call the same failing operation without changing or validating its inputs.

Do not switch to MCP Resources as a workaround for a failed Tool call.

### Function Discovery

When function listing works:

- Enumerate functions in manageable batches.
- Preserve the original function addresses.
- Record the owning program and module.
- Search for relevant functions by name, address, callers, callees, strings, and cross-references.
- Decompile only functions relevant to the current investigation.
- Persist findings immediately.

Do not attempt to load or decompile every function into the agent's context at once.

## Evidence Standards

Every discovery must include its source and classification:

- `CONFIRMED`: Directly supported by evidence.
- `INFERRED`: Strongly supported interpretation.
- `HYPOTHESIS`: Unverified possibility.
- `UNKNOWN`: Not identified.

Record the program, address, tool operation, observation, and reasoning whenever available.

Never invent names, addresses, offsets, types, enum values, or behavior.

**Ghidra is the source of truth.**

## Investigation Workflow

1. Read `state.json` and locate the target in `index.json`.
2. Load only relevant entity files.
3. Validate Ghidra MCP connectivity and the active program.
4. Verify existing information in Ghidra.
5. Investigate the requested objective.
6. Persist every discovery immediately.
7. Update affected references, the index, and state.
8. Report confirmed findings and unresolved questions.

## Persistence

Never accumulate all discoveries in context to save them at the end.

Save each verified discovery immediately to its corresponding entity file. Keep `state.json` updated so interrupted investigations can resume without repeating completed work.

## MCP Resources

Resources and Resource Templates are optional.

An empty `resources/list` response is valid and does not indicate that Tools are unavailable.

Do not repeatedly retry empty Resource requests. Use the actual Ghidra Tools for analysis.

## Further Documentation

Read additional instructions only when relevant:

- `AGENTS.md`: mandatory agent instructions.
- `docs/evidence.md`: evidence format and classification.
- `docs/persistence.md`: database updates and file organization.
- `docs/investigation.md`: Ghidra investigation procedures.

---

**Core rule: Validate the tools. Investigate by entity. Persist by entity. Load only what is necessary.**