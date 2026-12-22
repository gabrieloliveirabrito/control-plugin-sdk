# Target Game: Control Ultimate Edition

## Overview

**Control Ultimate Edition** is a third-person action-adventure game developed by **Remedy Entertainment**, published by 505 Games (original publisher) and Remedy Entertainment. The game uses the proprietary **Northlight engine** and features the supernatural abilities of Director Jesse Faden, an ex-Bureau operative who must stop the control entity known as "The Founder" from consuming reality itself through the Ouroboros ritual system.

*Sources: PCGamingWiki, Epic Games Store, Steam official listings, Remedy Entertainment*

## Technical Specifications

### Executables and Modules

| Component | Details |
|-----------|---------|
| **Main Executable** | `Control.exe` (Windows x64) |
| **Core Game Module** | `coregame_rmdwin10_f.dll` (Windows x64, DirectX 11/12 compatible) |
| **Platform Architecture** | Windows x64 (64-bit only) |
| **API Compatibility** | DirectX 11 (minimum), DirectX 12 (recommended) |

### Engine and Platform Details

- **Game Engine**: Northlight (Remedy Entertainment proprietary)
- **Release Date**: August 27, 2019 (PC original release)
- **Platforms Supported**: Windows (x64), PlayStation 4/5, Xbox One/Xbox Series X|S, macOS (macOS release March 2025)

### Key Game Features

Control Ultimate Edition includes:

1. **Telekinetic Abilities System** - Players wield telekinetic powers and paranormal abilities
2. **Environmental Manipulation** - Objects can be thrown, levitated, and interacted with
3. **Supernatural Combat** - Mix of stealth investigation and direct combat sequences
4. **Non-linear Narrative** - Multiple pathways and endings based on player choices
5. **Expansion Packs Included**:
   - The Foundation (2020)
   - AWE - All the Wrong Eyes (2023)

## Plugin Development Context

### Memory Architecture

The game uses a memory layout typical of Unreal Engine 4 games from this era:

- Core functionality resides in `coregame_rmdwin10_f.dll`
- Critical functions are often found in the core game module
- Memory protection mechanisms exist and must be respected when hooking

### Plugin Development Guidelines

When developing plugins for Control, keep these guidelines in mind:

1. **Memory Architecture**: The game uses a complex memory layout typical of Unreal Engine 4 games from this era
2. **Hook Points**: Critical functions are often found in the core game module (`coregame_rmdwin10_f.dll`)
3. **DLL Compatibility**: Plugins must follow the expected loading order and entry point conventions for the Control Plugin Loader
4. **Save/Load Mechanics**: The game has its own save system that may need integration considerations
5. **Never modify executable or DLL directly** - always use the plugin framework
6. **Test in clean environment** before deployment

## System Requirements (Reference Only)

*These specifications are for reference only. Plugin development runs in a Windows environment regardless of compilation platform.*

| Requirement | Minimum | Recommended | Ultra (Ray Tracing) |
|-------------|---------|-------------|---------------------|
| **OS** | Windows 7 x64 | Windows 10 x64 | Windows 10 x64 |
| **CPU** | Intel Core i5-4690 / AMD FX 4350 | Intel Core i5-7600K / Ryzen 5 1600X | Intel Core i5-7600K / Ryzen 5 1600X |
| **RAM** | 8 GB | 16 GB | 16 GB |
| **GPU** | NVIDIA GTX 780 / AMD R9 280X (DX11) | NVIDIA GTX 1660/RTX 2060 (DX12) | NVIDIA RTX 2060+ |
| **Storage** | 42 GB HDD/SSD | 42 GB HDD/SSD | 42 GB HDD/SSD |

*Note: For Ray Tracing features, GPU feature level 12.1 is required (NVIDIA GeForce RTX 2060 or better)*

## Important Notes for Plugin Developers

### Critical Guidelines

- **Never substitute another game from the Remedy catalog** - Control is the target application. Do not attempt reverse engineering on Max Payne or other Remedy titles.
- **Do not invent game information** - Use official sources when researching game-specific behavior
- **Official Documentation Sources**: PCGamingWiki, Epic Games Store, Steam official listings, CanMyPC
- **Respect memory protection mechanisms** to avoid plugin instability
- **Never modify the executable or DLL directly** outside of the plugin framework

### Platform-Specific Considerations

- The project targets Windows exclusively (x64 only) regardless of compilation platform
- MinGW-w64 on Linux generates Windows binaries (.dll/.exe) for Wine compatibility
- Control Ultimate Edition runs natively on Windows; when running on Linux via Wine, the same Windows DLLs are expected
- **No macOS/Linux native execution** - all plugins must be compiled as Windows format

### Game Mechanics Relevant for Hooking

| Feature | Plugin Consideration |
|---------|---------------------|
| Telekinetic Abilities (Telekinesis) | May require state tracking and ability management hooks |
| Service Weapon forms | Potential mod/integration points for player equipment |
| Bureau alerts & collectibles | Possible system-wide hook opportunities for gameplay systems |
| Non-linear narrative | Consider player choice and dialogue state preservation |

---

*This document is intended to help agents understand the target application's context when developing plugins. Always refer to official sources for up-to-date game information.*
