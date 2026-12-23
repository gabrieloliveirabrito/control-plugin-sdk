# NetworkRole Usage Analysis and Tracing (CONFIRMED & INFERRED)

## 💡 General Semantics
The `NetworkRole` is established as a core enumerative type (and suspected bitmask) that governs the operational context for object and system initialization within the game.

## 🧩 Usage Pattern: Bitmask vs. Enum
**CONFIDENCE: HIGHLY SUSPECTED BITMASK**
The observed conditional logic in `DynamicEntitySpawner` (checking for 1, 2, and 3, where 3 = 1 | 2) strongly implies that the roles are **combinable flags** (a bitmask) rather than mutually exclusive states.

*   **Action Required:** Future investigation must confirm this with bitwise operations (`&`, `|`) visible in the assembly/pseudocode.

## 🗺️ Usage Instances (Call Sites & Dependencies)

### 1. Core Construction Contexts (System Initialization)
*   **Function/Module:** `DynamicEntitySpawner` (Source: `reverse-engineering/functions/standalone/DynamicEntitySpawner.md`)
*   **Role:** Critical constructor parameter. Defines the network context for all spawned entities.
*   **Evidence:** The parameter `NetworkRole param_1` is mandatory and dictates the entire object creation flow.
*   **Impact:** Any change to the role's interpretation invalidates spawning logic.
*   **Function/Module:** `GameObjectManager` & `PersistentStateManager` (Source: `reverse-engineering/functions/standalone/*.md`)
*   **Role:** Mandatory parameter for state management and object persistence.
*   **Evidence:** Explicitly stated as requiring `NetworkRole` during instantiation/management.
*   **Impact:** Confirms global dependency on the role for object lifecycle management.

### 2. Getter/State Retrieval
*   **Function/Module:** `coregame::InstantiationBatch::getNetworkRole` (Source: `reverse-engineering/functions/standalone/coregame/InstantiationBatch/getNetworkRole.md`)
*   **Role:** Provides a clean, read-only interface to the network role associated with a batch of instantiated objects.
*   **Evidence:** Direct read of the internal state variable.
*   **Usage:** Used by other systems (e.g., `PersistentStateManager`) to query the intended network context *after* batch construction.

### 3. Dependency Map (Cross-Referenced DLLs)
*   **Source:** Multiple XREFs and analysis reports.
*   **Modules/DLLs:** `PersistentStateManager`, `GameObjectManager`, and various core game modules.
*   **Summary:** The `NetworkRole` is not localized; it is a foundational type used throughout the entire lifecycle of game object management, making it a high-priority dependency for refactoring or feature implementation.

## 📌 Action Items for Next Phase
1.  **Prove Bitmask:** Locate the assembly/pseudocode for `DynamicEntitySpawner` and specifically search for `param_1 & 0x01` or `param_1 | 0x02` to confirm bitwise operations.
2.  **Full Trace:** Perform a global call graph analysis (`ghidra_get_call_graph`) centered around the usage of `NetworkRole` to find all calling modules that are *not* yet documented.
3.  **Refine Definitions:** Use the discovered calling modules to find any undocumented/missing `NetworkRole` definitions.
