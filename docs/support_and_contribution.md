# Support and Contribution

## Technical Documentation

### Available Documentation Files

| Document | Location | Description |
|----------|----------|-------------|
| Architecture Overview | `docs/architecture.md` | High-level project structure and module responsibilities |
| Code Patterns | `docs/code_patterns.md` | SDK methods and hooking patterns |
| Build Configuration | `docs/build_configuration.md` | Prerequisites, compilation commands, outputs |
| Roadmap & SPECS | `docs/roadmap_and_specs.md` | Feature development templates and organization |
| Reverse Engineering DB | `docs/reverse_engineering_database.md` | Address database usage guidelines |
| Code Guidelines | `docs/code_guidelines.md` | Naming conventions, error handling, platform rules |
| Build & Debugging | `docs/build_and_debugging.md` | Clean builds, debug symbols, testing |
| Important Notes | `docs/important_notes.md` | Critical developer constraints and guidelines |
| Game Info | `docs/game_info.md` | Target game specifications and requirements |

### Cross-Referencing Documentation

For quick navigation:
- **Getting Started**: `build_configuration.md` → `code_patterns.md`
- **Feature Development**: `roadmap_and_specs.md` → `reverse_engineering_database.md`
- **Troubleshooting**: `important_notes.md` → `build_and_debugging.md`

---

## Feature Proposals

### Where to Submit New Features

Proposed new features should be documented in the **SPECS/** directory.

#### Spec File Requirements

1. **File naming convention**: Numeric prefix (00X-feature-name.md)
2. **Required sections**:
   - Feature name and description
   - Dependencies (MinHook already included in `external/minhook`)
   - Integration instructions (initialize in `plugin.cpp`, register with loader)
   - Implementation timeline estimate

#### Example Template

```markdown
## Feature Name
### Objective
[Describe what the feature does and why it's needed]

### Dependencies
- MinHook (already included in external/minhook)
- Any additional libraries

### Integration
[How the feature should be initialized and registered]

### Implementation Notes
[Technical details for implementation]
```

#### Submission Process

1. Create file: `SPECS/00X-feature-name.md`
2. Follow template structure exactly
3. Add relevant dependencies and integration instructions
4. Submit to code review team or project maintainer

---

## Contributing Guidelines

### Pull Request Requirements

When submitting changes (bug fixes, documentation updates, etc.):

1. **Follow branch naming conventions** (see `.github/CONTRIBUTING.md` if exists)
2. **Include tests** for any new functionality or bug fixes
3. **Update documentation** if API surface or behavior changes
4. **Verify build output** passes before submission

### Commit Message Format

Follow conventional commit format:

```
feat(core): add memory dump utility to SDK
fix(hooking): handle invalid address in VTable analysis
docs(build): update prerequisites for MinGW-w64 16.2+
```

---

## Getting Help

### When to Request Support

| Issue Type | Where to Ask |
|------------|--------------|
| Build errors | `build_and_debugging.md` + GitHub issues |
| Code pattern questions | `code_patterns.md` or Discord channel |
| Feature implementation help | Create spec file in SPECS/ |
| Debugging game memory | `reverse_engineering_database.md` |

### Support Channels

- **GitHub Issues**: Bug reports, feature requests
- **Discord Channel**: Real-time questions and troubleshooting
- **Documentation**: `docs/` directory for detailed guides

---

*This document describes how to use technical documentation, propose new features, and contribute to the ControlPluginSDK. Always refer to relevant docs in `docs/` before starting new work.*
