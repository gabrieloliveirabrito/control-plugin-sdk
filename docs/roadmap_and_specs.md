# Roadmap and SPECS

## SPECS/ Directory Structure

The `SPECS/` directory contains documentation for new features to be implemented in the ControlPluginSDK. Each spec file must follow a standardized format with numbered prefixing for ordering.

### Required File Format

**Ordering Convention:** Every spec file uses numeric prefix (001-, 002-, etc.) for deterministic ordering:
- `001-feature-name.md` comes before `002-feature-name.md`
- If no spec exists yet, the next one is `001-feature-name.md`

### Spec File Contents

Each spec must contain:

1. **Feature name** (title)
2. **Functional description** (what it does)
3. **Required external dependencies**
4. **Estimated implementation timeline**
5. **Links to external documentation** (if applicable)

#### Example Template

```markdown
## Feature Name
### Objective
Describe what the feature does and why it's needed.

### Dependencies
- MinHook (already included in external/minhook)
- [Other dependencies as applicable]

### Integration
How the feature should be initialized and registered:
- Initialize in `plugin.cpp` during plugin setup
- Register callbacks with the loader

### Implementation Notes
Any special considerations or technical details for implementation.

---

*This spec is intended to guide development of new features.*
```

## New Features Template (001-feature-name.md)

```markdown
# Feature Name

**Description**: Brief overview of what this feature does and why it's needed.

### Dependencies
- MinHook (already included in external/minhook)
- Any additional libraries (specify name and version)

### Integration
- Initialize in `plugin.cpp` during plugin setup
- Register callbacks with the loader

### Implementation Notes
[Technical details about how the feature should be implemented]

---

*This spec is intended to guide development of new features.*
```

## Feature Development Workflow

### Step 1: Create Spec File

Create a new file in `SPECS/` with the correct numeric prefix:

**Example:** Creating first spec (001)
- File location: `SPECS/001-memory_protection.md`
- Must follow template above

### Step 2: Implementation Timeline

Estimated development time varies based on complexity:

| Feature Complexity | Estimated Time | Description |
|-------------------|----------------|-------------|
| Simple (configuration-only) | 1-2 days | Read-only feature, config file changes |
| Medium (memory hook) | 3-5 days | Memory access manipulation via MinHook |
| Complex (full module hook) | 1-2 weeks | Deep integration with game subsystem |

### Step 3: Implementation Files

New features may require modifications in:

- `src/loader/PluginLoader.cpp` - Registration logic
- `src/hooking/MinHookManager.cpp` - Hook management
- New files in `src/FeatureName/` - Feature-specific code

## SPECS by Category

### Memory Manipulation Features

| Spec Number | Feature Name | Description | Complexity |
|-------------|--------------|-------------|------------|
| 001 | memory_protection.md | Monitor and manage memory access permissions | Medium |
| 002 | virtual_memory_resize.md | Dynamically resize allocated game modules | Complex |
| 003 | heap_analysis.md | Inspect and manipulate game heap allocations | Medium |

### Hooking Features

| Spec Number | Feature Name | Description | Complexity |
|-------------|--------------|-------------|------------|
| 010 | dynamic_relay_hook.md | Intercept specific API calls in runtime | Medium |
| 011 | call_hook_optimization.md | Faster function hooking for performance-critical code | Complex |
| 012 | thread_affinity_hook.md | Hook functions running on specific game threads | Complex |

### Integration Features

| Spec Number | Feature Name | Description | Complexity |
|-------------|--------------|-------------|------------|
| 020 | save_system_integration.md | Plugin-aware save/load operations | Medium |
| 021 | multi-threaded_support.md | Thread-safe hook management | Complex |
| 022 | external_api_exposure.md | Safe plugin API for third-party tools | High |

## Documentation Standards

### Naming Conventions

- **File names**: `00X-feature-description.md` (numeric prefix + kebab-case)
- **Titles**: CamelCase or Sentence case as appropriate
- **Headers**: Use consistent H2 (`##`) and H3 (`###`) structure

### Reference to External Documentation

When linking to game-related documentation, use:

```markdown
For more information about X, see:
- PCGamingWiki page: [link]
- Official developer documentation: [link]
- Technical spec document: [reference]
```

## Tracking Implementation Status

While not enforced, consider using status markers in spec files for tracking:

| Marker | Meaning | Example Use Case |
|--------|---------|------------------|
| `[TODO]` | Not started yet | Initial work pending |
| `[DONE]` | Fully implemented | Feature complete |
| `[WIP]` | In progress | Partial implementation |
| `[BETA]` | Testing phase | Ready for validation |

## Updating the Roadmap

When completing a feature:

1. Mark spec as `[DONE]` in source file
2. Verify implementation compiles and loads correctly
3. Update any related SPECS that reference this feature
4. Consider if this triggers dependencies (new specs may need to be created)

---

*This document describes the structure and conventions for the SPECS/ directory. New features should follow these templates and ordering rules.*
