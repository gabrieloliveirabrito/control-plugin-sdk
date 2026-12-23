# Ghidra MCP Available Methods

This document details all available methods provided by the Ghidra Machine Code Processor (MCP) API wrapper. This list serves as the single source of truth for all Ghidra interactions within this project.

## 🧩 Tools & Methods Summary

### 1. Program Initialization & Management
*   **`ghidra_list_open_programs`**: Lists all open programs across CodeBrowsers.
    *   *Parameters*: None.
    *   *Usage*: To identify all currently open binaries/projects.
*   **`ghidra_import_file`**: Imports a host binary into the active project.
    *   *Parameters*: `file_path` (string), `program_name` (string), `base_address` (string), etc.
    *   *Usage*: When adding external files or binaries to the Ghidra project scope.
*   **`ghidra_list_project_files`**: Lists files/folders in the active Ghidra project.
    *   *Parameters*: `folder` (string, default: '/'), `recursive` (boolean).
    *   *Usage*: To navigate the file system within a loaded project.
*   **`ghidra_list_memory_blocks`**: Lists Ghidra memory blocks/segments and their ranges and permissions.
    *   *Parameters*: `limit` (integer), `offset` (integer), `program_name` (string).
    *   *Usage*: To understand the memory map of a loaded binary.
*   **`ghidra_list_exports`**: Lists exported functions and symbols.
    *   *Parameters*: `limit` (integer), `offset` (integer), `program_name` (string).
    *   *Usage*: To see what symbols the binary makes available to other parts of the system.
*   **`ghidra_list_imports`**: Lists imported functions and symbols.
    *   *Parameters*: `limit` (integer), `offset` (integer), `program_name` (string).
    *   *Usage*: To see external libraries or functions the binary relies on.

### 2. Program Analysis & Inspection
*   **`ghidra_get_program_info`**: Retrieves metadata about a program (name, language, compiler, memory size, function count).
    *   *Parameters*: `program_name` (string).
    *   *Usage*: For general program overview.
*   **`ghidra_list_analysis_options`**: Lists Auto Analysis options (e.g., data type analyzers).
    *   *Parameters*: `filter` (string), `limit` (integer), `offset` (integer), `program_name` (string).
    *   *Usage*: To check available analysis settings.
*   **`ghidra_list_analysis_presets`**: Lists saved Auto Analysis presets.
    *   *Parameters*: None.
    *   *Usage*: To view custom saved analysis configurations.
*   **`ghidra_analyze_program`**: Runs Auto Analysis on a program (full or pending changes).
    *   *Parameters*: `program_name` (string), `scope` (enum: 'current' or 'all_open'), `mode` (enum: 'full' or 'changes'), `start_address` (string, optional), `end_address` (string, optional), `options` (object, optional).
    *   *Usage*: To initiate or re-run the Ghidra automated analysis process on a binary.
    *   *Parameters*: `program_name` (string), `scope` (enum: 'current' or 'all_open').
    *   *Usage*: To check if analysis is complete or running.
*   **`ghidra_get_program_function_statistics`**: Provides program-wide counts and aggregate function size/parameter statistics.
    *   *Parameters*: `program_name` (string).
    *   *Usage*: For high-level metrics on code complexity.

### 3. Function & Code Analysis (The most common interactions)
*   **`ghidra_list_functions`**: Lists functions by name pattern.
    *   *Parameters*: `pattern` (string), `case_sensitive` (boolean), `limit` (integer), `offset` (integer), `program_name` (string).
    *   *Usage*: To find a function by name.
*   **`ghidra_get_function_info`**: Gets a function's entry address, body ranges, parameters, return type, and C prototype.
    *   *Parameters*: `function` (string), `program_name` (string).
    *   *Usage*: To get the formal definition and scope of a function.
*   **`ghidra_get_function_prototype`**: Gets a function's C prototype (declaration).
    *   *Parameters*: `function` (string), `program_name` (string).
    *   *Usage*: To confirm the expected signature of a function.
*   **`ghidra_get_pseudocode`**: Decompiles a function into C-like pseudocode.
    *   *Parameters*: `function` (string), `program_name` (string).
    *   *Usage*: The primary method for understanding logic flow.
*   **`ghidra_get_pseudocode_batch`**: Decompiles a list of functions into pseudocode.
    *   *Parameters*: `functions` (list of strings), `program_name` (string), `start_line` (integer), `max_lines` (integer).
    *   *Usage*: To analyze multiple functions efficiently.
*   **`ghidra_get_disassembly`**: Reads existing assembly instructions and EOL comments.
    *   *Parameters*: `function` (string), `program_name` (string).
    *   *Usage*: To see the raw assembly code.
*   **`ghidra_get_call_graph`**: Gets a recursive caller/callee graph for a function.
    *   *Parameters*: `function` (string), `depth` (integer), `direction` (enum: 'to', 'from', 'both'), `program_name` (string).
    *   *Usage*: To trace dependencies and call flow.
*   **`ghidra_get_callees`**: Lists functions directly called by a named function.
    *   *Parameters*: `function` (string), `program_name` (string), `limit` (integer).
    *   *Usage*: To see what a function calls.
*   **`ghidra_get_callers`**: Lists functions that directly call a named function.
    *   *Parameters*: `function` (string), `program_name` (string), `limit` (integer).
    *   *Usage*: To see what calls a function.
*   **`ghidra_get_control_flow_graph`**: Gets a function's basic blocks with predecessor/successor control-flow edges.
    *   *Parameters*: `function` (string), `program_name` (string).
    *   *Usage*: To visualize branching logic.
*   **`ghidra_get_function_comment`**: Gets the function-level comment.
    *   *Parameters*: `function` (string), `program_name` (string).
    *   *Usage*: To retrieve descriptive comments added to a function.

### 4. Data Structure & Memory Manipulation
*   **`ghidra_get_data_type`**: Gets details about a specific data type.
    *   *Parameters*: `name` (string), `category` (string, optional), `program_name` (string, optional).
    *   *Usage*: To understand type definitions.
*   **`ghidra_list_data_types`**: Lists available data types.
    *   *Parameters*: `program_name` (string, optional), `filter` (string), `category` (string, optional), `limit` (integer), `offset` (integer).
    *   *Usage*: To browse all defined types.
*   **`ghidra_get_structure_field_xrefs`**: Finds references to a structure field.
    *   *Parameters*: `structure_name` (string), `program_name` (string, optional), `field_name` (string) or `field_offset` (integer), `instance_address` (string, optional), `limit` (integer), `offset` (integer).
    *   *Usage*: To track where a specific field is accessed.
*   **`ghidra_set_structure_field`**: Inserts or replaces a structure field at a byte offset.
    *   *Parameters*: `structure_name` (string), `program_name` (string, optional), `field_offset` (integer), `data_type` (string), `op` (enum: 'replace' or 'insert'), `array_count` (integer, optional), `pointer_level` (integer, optional).
    *   *Usage*: To model or modify data structures in memory.
*   **`ghidra_name_structure_gap`**: Names an undefined structure gap as a byte array.
    *   *Parameters*: `structure_name` (string), `program_name` (string, optional), `field_offset` (integer), `field_name` (string), `field_length` (integer).
    *   *Usage*: To label unallocated space within a structure.
*   **`ghidra_create_structure`**: Creates/Replaces/Merges structure definitions.
    *   *Parameters*: `structure_name` (string), `c_definition` (string), `program_name` (string, optional), `size` (integer, optional), `category` (string, optional), `packed` (boolean, optional).
    *   *Usage*: To manage type definitions.
*   **`ghidra_get_hexdump`**: Reads memory as a hex and ASCII dump.
    *   *Parameters*: `address` (string), `length` (integer), `program_name` (string, optional).
    *   *Usage*: To inspect raw memory content.

### 5. Code/Code Modification
*   **`ghidra_get_function_byte_pattern`**: Gets GhidrAssist's masked prefix byte pattern.
    *   *Parameters*: `function` (string), `program_name` (string, optional).
    *   *Usage*: For creating signatures or matching functions by byte pattern.
*   **`ghidra_get_function_hash`**: Computes SHA-256 hash over a function's body.
    *   *Parameters*: `function` (string), `program_name` (string, optional).
    *   *Usage*: For unique function identification.
*   **`ghidra_patch_instructions`**: Assembles instruction text and patches it into memory.
    *   *Parameters*: `address` (string), `code` (string), `program_name` (string, optional).
    *   *Usage*: To modify executable code at a specific address.
*   **`ghidra_patch_bytes`**: Replaces raw program-memory bytes.
    *   *Parameters*: `address` (string), `bytes` (string), `program_name` (string, optional).
    *   *Usage*: For non-instruction level memory patching (e.g., replacing a value).

### 6. Symbol & Name Management
*   **`ghidra_list_symbols_batch`**: Renames multiple symbols (functions, data, local variables) in one batch.
    *   *Parameters*: `renames` (list of objects), `program_name` (string, optional).
    *   *Usage*: Efficiently renaming multiple program elements.
*   **`ghidra_rename_function`**: Renames a function.
    *   *Parameters*: `function` (string), `new_name` (string), `program_name` (string, optional).
    *   *Usage*: To give a function a clearer, more meaningful name.
*   **`ghidra_rename_global_variable`**: Renames a global/data symbol.
    *   *Parameters*: `symbol` (string), `new_name` (string), `program_name` (string, optional).
    *   *Usage*: To improve clarity of global variables.
*   **`ghidra_rename_label`**: Renames a data/label symbol at an address.
    *   *Parameters*: `address` (string), `new_name` (string), `program_name` (string, optional).
    *   *Usage*: To provide context to addresses that are just labels.
*   **`ghidra_rename_structure_field`**: Renames a field within a structure.
    *   *Parameters*: `structure_name` (string), `new_field_name` (string), `program_name` (string, optional).
    *   *Usage*: To improve structure clarity.