# ControlPluginSDK

A C++17 **static library** for building plugins for **Control Ultimate Edition**
(Remedy Entertainment / Northlight engine). The SDK targets **Windows x64** at
runtime and is designed to be built on Linux with MinGW-w64 or natively on
Windows.

---

## Current state

- **Artifact:** `libControlPluginSDK.a` (static library), not a standalone DLL.
  Consumer plugins own the final DLL and its entry point.
- **Compiler/ABI:** MinGW-w64 x64 (primary Linux cross-build) or MSVC on Windows.
- **Source root:** `src/SDK/...` (there is no `include/` public tree or
  `src/loader/`).
- **Hooking:** MinHook only, wrapped by `Hook` and registered through
  `ControlSDK`.
- **Game support:** both the DX12 (`coregame_rmdwin10_f.dll`) and DX11
  (`coregame_rmdwin7_f.dll`) game module variants are handled where explicit
  RVAs are needed.

### Implemented modules

| Module | Path | Responsibility |
| :--- | :--- | :--- |
| `ControlSDK` | `src/SDK/Core/ControlSDK.*` | MinHook lifecycle, `HOOK_REGISTER` module registry, update callback |
| `PluginRuntime` | `src/SDK/Core/PluginRuntime.*` | Minimal `DllMain` via `PLUGIN_REGISTER`, worker thread, game-module wait, teardown |
| `Logger` | `src/SDK/Core/Logger.*` | Leveled file logger (`Logger::Init`, instance methods) |
| `MemoryDumper` | `src/SDK/Dumper/MemoryDumper.*` | `IsReadable`, hex dumps, vtable dumps |
| `GlobalIDMap` | `src/SDK/Game/Entity/GlobalIDMap.*` | Read-only access to `r::GlobalIDMap` (resolve IDs, snapshots) |
| `EntityArchetype` | `src/SDK/Game/Entity/EntityArchetype.*` | Archetype/prefab name resolution via `EntityState+0x80 -> GlobalIDMap -> content::EntityArchetype` |
| `EnemyArchetypeID` | `src/SDK/Game/Entity/EnemyArchetypeID.*` | Static catalog of 97 enemy archetype GlobalIDs and their `ag\enemies\*` paths |
| `PlayerAvatar` | `src/SDK/Game/Player/PlayerAvatar.*` | Resolve Jesse's avatar, read/teleport transform, hook `serverLoadingComplete` |
| `TextOverlay` | `src/SDK/Graphics/TextOverlay.*` | Direct2D/DirectWrite overlay over DX11/DX12 present |
| `NativeTextOverlay` | `src/SDK/Graphics/NativeTextOverlay.*` | Experimental native SDF text via `rend::ShapeEngine::render` |
| `ModuleHelper` | `src/SDK/Helper/ModuleHelper.*` | Loaded module base lookup and RVA resolution |
| `Hook` | `src/SDK/Hook/Hook.*` | RAII MinHook wrapper (`Create`, `CreateAndEnable`, `Enable`, `Disable`, `Remove`) |
| `Keyboard`, `Mouse`, `KeyCombo` | `src/SDK/Input/*` | Polling input helpers (`GetAsyncKeyState`-based) |

Built-in hook modules (`PlayerAvatar`, `TextOverlay`, `NativeTextOverlay`) register
themselves with `HOOK_REGISTER` and are installed/removed by
`ControlSDK::Initialize()` / `ControlSDK::Shutdown()`.

### Not yet exposed in the SDK

- **Ammo and player aim target:** reverse-engineered offsets/functions are
  documented under `reverse-engineering/` (`WeaponComponentState`, `NPCManager`),
  but there is no SDK wrapper yet.
- **Enemy spawning:** the static enemy archetype catalog and F6 spawn path exist
  in the downstream plugin (`EternalFireFix`), but runtime validation of
  `DynamicEntitySpawner::spawnAt` is still pending. See
  `SPECS/003-enemy-archetype-spawn.md`.
- **Cross-version coverage:** new game functions must be checked against both
  win10 and win7 modules; offsets are not guaranteed to share a uniform delta.

---

## Build

### Prerequisites

```bash
sudo apt install mingw-w64 cmake ninja-build git build-essential
git submodule update --init --recursive
```

### Makefile (direct MinGW build)

```bash
make            # builds libControlPluginSDK.a
make clean      # removes build/, build-cmake/ and libControlPluginSDK.a
```

Objects are written under `build/`; the MinHook C sources from
`external/minhook/` are compiled into the archive.

### CMake + Ninja

```bash
make cmake      # configures build-cmake/ with mingw-toolchain.cmake and builds
```

Manual equivalent:

```bash
cmake -B build-cmake -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/mingw-toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake
```

Both paths produce the static library. Public compile definitions propagated to
consumers are `MH_STATIC`, `WIN32_LEAN_AND_MEAN`, and `NOMINMAX`; public links are
`d3d11`, `d3d12`, `dxgi`, `d2d1`, and `dwrite`.

---

## Plugin development

A consumer plugin links `libControlPluginSDK.a` and supplies three callbacks via
`PLUGIN_REGISTER`. `PluginRuntime` emits `DllMain` and, on its worker thread:

1. waits for a supported `coregame`/`renderer` module pair;
2. calls `ControlSDK::Initialize()` (installs registered hook modules);
3. runs the plugin initialize callback;
4. calls the update callback every `updateIntervalMs` (default 20 ms);
5. on unload, calls the plugin shutdown callback, hides overlays, removes hooks,
   and closes the logger.

Minimal example:

```cpp
#include <SDK/Core/ControlSDK.h>
#include <SDK/Core/Logger.h>
#include <SDK/Core/PluginRuntime.h>

namespace
{
    Logger g_logger("MyPlugin");

    bool InitializePlugin()
    {
        g_logger.Info("plugin initialized");
        // ControlSDK hook modules are already installed here.
        return true;
    }

    void UpdatePlugin()
    {
        // Called periodically on the PluginRuntime worker thread.
    }

    void ShutdownPlugin()
    {
        g_logger.Info("plugin shutting down");
    }
}

PLUGIN_REGISTER("MyPlugin", InitializePlugin, UpdatePlugin, ShutdownPlugin);
```

### Registering additional hook modules

Include `SDK/Core/ControlSDK.h` and place `HOOK_REGISTER(ClassName)` in a `.cpp`
translation unit that is linked into the final DLL. `ClassName` must provide:

```cpp
static bool InstallHooks();
static void RemoveHooks();
```

Use `Hook` directly for individual detours:

```cpp
#include <SDK/Hook/Hook.h>

Hook g_hook;

bool InstallHooks()
{
    return g_hook.CreateAndEnable(targetAddress, detourFunction);
}

void RemoveHooks()
{
    g_hook.Remove();
}
```

`Hook::GetOriginal<T>()` returns the trampoline to call the original function.
Do not call `Hook::Initialize()`/`Uninitialize()` from a hook module;
`ControlSDK` owns that lifecycle.

### Logging

`Logger::Init` is called by `PluginRuntime` with the registered plugin name.
Inside modules use a local `Logger` instance and its `Info`/`Warn`/`Error`/
`Critical`/`Debug` methods. `Logger::Flush()`/`Logger::Close()` are handled by
the runtime on teardown.

---

## Repository layout

```text
ControlPluginSDK/
├── AGENTS.md                  # Rules for AI agents
├── CMakeLists.txt             # Static library build definition
├── Makefile                   # MinGW make wrapper (builds libControlPluginSDK.a)
├── mingw-toolchain.cmake      # CMake cross-compilation toolchain
├── docs/                      # Supporting technical documentation
├── external/minhook/          # MinHook submodule
├── src/SDK/                   # SDK source and headers
│   ├── Core/                  # ControlSDK, PluginRuntime, Logger
│   ├── Dumper/                # MemoryDumper
│   ├── Game/Entity/           # GlobalIDMap, EntityArchetype, EnemyArchetypeID
│   ├── Game/Player/           # PlayerAvatar
│   ├── Graphics/              # TextOverlay, NativeTextOverlay
│   ├── Helper/                # ModuleHelper
│   ├── Hook/                  # Hook (MinHook RAII wrapper)
│   └── Input/                 # Keyboard, Mouse, KeyCombo
├── SPECS/                     # Feature specifications (000..003)
└── reverse-engineering/       # Evidence-based RE database
```

`reverse-engineering/index.json` is the lightweight entity catalog and
`reverse-engineering/state.json` tracks the active investigation. Validated
findings live in per-entity directories under `reverse-engineering/classes/`,
`globals/`, `structs/`, `enums/`, `functions/`, and `investigations/`.

---

## Important rules

- **Runtime is Windows x64 only.** MinGW-w64 on Linux produces Windows binaries;
  never branch runtime behavior on the compilation platform.
- **MinHook only.** All detours go through `Hook`/`ControlSDK`; no alternative
  hooking libraries.
- **No `ControlPluginSDK::` namespace.** Components live in the global namespace
  (or their existing module namespace).
- **Evidence first.** Do not invent addresses/RVAs. Static claims must be backed
  by verified Ghidra/tool output and persisted in `reverse-engineering/`;
  distinguish `CONFIRMED`, `INFERRED`, `HYPOTHESIS`, and `UNKNOWN`.
- **Contributions:** branch prefixes `feat/`, `fix/`, `chore/`, `docs/`; pull
  requests always target `development`, never `main`.

Supporting documentation: `docs/` covers architecture, build configuration, code
guidelines, reverse-engineering database usage, and the game overview. Where an
older example in `docs/` conflicts with the headers under `src/SDK/` or this
README, the headers and this README describe the current state.

---

## License / disclaimer

Developed for educational and reverse-engineering research purposes. Control
Ultimate Edition is copyright Remedy Entertainment and 505 Games. MinHook is
MIT-licensed (see `external/minhook/`).

---

## Useful links

- [Control Ultimate Edition on EA](https://www.ea.com/games/control/control-ultimate-edition)
- [Remedy Entertainment](https://www.remedyentertainment.com/)
- [PCGamingWiki - Control](https://pcgamingwiki.com/wiki/Control)
- [MinHook](https://github.com/TsudaKageyu/minhook)
