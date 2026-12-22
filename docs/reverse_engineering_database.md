# Reverse Engineering Database

## Overview

This document describes how reverse engineering knowledge is organized, accessed, and maintained in the ControlPluginSDK project.

**Location:** `reverse-engineering/` directory (contains README, index, and game-specific data)

---

## Structure of the Database

### File Organization

```
reverse-engineering/
├── README.md           # Entry point for all RE-related operations
├── index.md            # Index of addresses by category
├── addresses.md        # Known function/module addresses
└── [game-specific]/    # Platform and module specific data
```

### Example Structure

```
reverse-engineering/
├── README.md           # Main entry point for RE operations
├── index.md            # Organized address lookup table
├── addresses.md        # Raw address database (JSON/YAML format)
└── modules/            # Module-specific data
    ├── coregame_rmdwin10_f.dll
    └── Control.exe
```

## Access Rules

### Step 1: Consult Index First

**Before investigating known addresses**, always consult the `index.md` file which organizes addresses by category.

The index contains categorized sections such as:

| Category | Description | File Reference |
|----------|-------------|----------------|
| Memory Management | Virtual memory, heap operations | `memory_mgmt.md` |
| Game Logic | Core gameplay functions | `game_logic.md` |
| UI/Renderer | Graphics and user interface | `ui_renderer.md` |
| Save/Load | Persistence mechanisms | `save_load.md` |

### Step 2: Load Relevant Records Only

When working on a specific task, **load only records relevant to the current task**.

**Example:**
```bash
# To analyze VirtualProtect for hooking
cat reverse-engineering/index.md | grep -i "memory_protection"
```

### Step 3: Never Repeat Successful MCP Queries

If you've already successfully queried an address using MCP, **never repeat that same query without a specific reason**.

- Query results are cached in memory
- Re-running identical queries wastes resources and pollutes logs
- Use search to find related addresses instead

### Step 4: Update Database with Verified Findings

All verified findings (addresses, function signatures, behavior patterns) must be added to the database.

**Verification Requirements:**
1. Test address on a clean game installation
2. Verify stability over multiple runs
3. Document any observed behavior or edge cases
4. Tag with metadata (function name, usage frequency, etc.)

### Step 5: Keep Hypotheses Separate from Facts

The database should clearly distinguish between:
- **Confirmed facts**: Verified through testing and documented
- **Hypotheses**: Speculative findings requiring further validation
- **Known issues**: Problems discovered during analysis

---

## Database Entry Format

Each address entry in `addresses.md` should follow this format:

```yaml
AddressEntries:
  - function_name: VirtualProtect
    address: "0x7FF..."
    module: "coregame_rmdwin10_f.dll"
    type: "hook_point"
    verified_at: "2026-12-21"
    source: "PCGamingWiki + direct testing"
```

## Address Types and Categories

| Category | Description | Example Functions |
|----------|-------------|-------------------|
| Memory Hooks | APIs for memory manipulation | VirtualProtect, AllocateMemory |
| Game Logic | Core gameplay systems | CheckGameState, SpawnEntity |
| Save System | Persistence operations | SaveGameData, LoadSaveFile |
| UI/Renderer | Graphics and rendering | UpdateUI, RenderFrame |

## Maintenance Guidelines

### Adding New Entries

1. **Verify the address** through testing before adding to database
2. **Use consistent formatting** with existing entries
3. **Include metadata**: verified date, source(s), any notes
4. **Check index.md** for appropriate category location

### Updating Existing Entries

1. Update `verified_at` timestamp when findings are refreshed
2. Add `updated_from:` field if modifying based on new research
3. Remove deprecated or confirmed-incorrect entries

---

*This document describes how to use and maintain the reverse engineering database. Always consult `index.md` first, keep hypotheses separate from facts, and update the database with verified findings.*
