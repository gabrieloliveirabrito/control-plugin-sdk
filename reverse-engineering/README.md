# Reverse Engineering Database

Persistent knowledge extracted from `coregame_rmdwin10_f.dll` using Ghidra.

## Structure

- `index.json`: entry point with known entities and addresses.
- `addresses/functions.json`: discovered functions.
- `addresses/globals.json`: global variables.
- `addresses/references.json`: relationships between addresses.
- `investigations/`: detailed Markdown reports.
- `history/calls.jsonl`: MCP call history.

## Rules

1. Read this README and `index.json` before investigating.
2. Load only records relevant to the current task.
3. Ghidra is the source of truth. Never invent addresses, signatures, types, or relationships.
4. Record every relevant discovery in the appropriate JSON file.
5. Preserve previous findings and update existing records instead of duplicating them.
6. Never repeat a successful MCP call with identical arguments unless there is a clear reason.
7. Every new MCP call must have a specific investigative purpose.
8. Keep confirmed findings separate from hypotheses.
9. Record evidence and investigation status for every important discovery.
10. Never load the entire database or call history into the model context.

## Status

- `unknown`: Not investigated.
- `discovered`: Identified, not analyzed.
- `partially_analyzed`: Investigation incomplete.
- `analyzed`: Investigation completed.
- `needs_validation`: Requires verification.