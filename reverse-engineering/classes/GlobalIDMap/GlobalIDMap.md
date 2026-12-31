# GlobalIDMap (`r::GlobalIDMap`)

## Resumo

Singleton que mapeia `r::GlobalID` (valor 64 bits empacotado) para um ponteiro de objeto registrado. Vive em `rl_rmdwin10_f.dll` e `rl_rmdwin7_f.dll` (módulos `rl`), não em `coregame`.

- **Programa:** `rl_rmdwin10_f.dll` (`/rl_rmdwin10_f.dll`) e `rl_rmdwin7_f.dll`
- **Endereço do construtor:** `0x1801ba8a0`
- **Evidência:** CONFIRMED via `ghidra_search_functions`, `ghidra_get_pseudocode`, `ghidra_disassemble_bytes`

## Codificação de `r::GlobalID` (64 bits)

| Bits | Campo | Acesso |
|------|-------|--------|
| `0..13` | class/type id | `GlobalIDMap::GetClassId` (`gid & 0x3fff`) |
| `14..61` | object id | `GlobalIDMap::GetId` (`(gid >> 14) & 0x0000FFFFFFFFFFFF`) |
| `62..63` | network owner | `GlobalID::getNetworkRole` |

Evidência: `getGlobalIDList(0x1801bb0e0)` compara `(gid & 0x3fff) == classId`; `getPointer(0x1801baff0)` retorna `entry.pointer` do array de entradas.

## Layout confirmado

| Offset | Tipo | Descrição |
|--------|------|-----------|
| `+0x28` | `GlobalID` | Invalid GlobalID sentinel |
| `+0x30` | `uint64` | removed count |
| `+0x38` | `uint64` | allocated count (`getNumEntries = [0x38] - [0x30]`) |
| `+0x40` | `uint64` | capacity, também usado como índice fim |
| `+0x48` | `GlobalID` | Empty GlobalID sentinel |
| `+0x58` | `Entry*` | array plano de entradas `{uint64 globalId, uint64 pointer}` (16 bytes cada) |
| `+0x4060` | `int` | lock/contador recursivo |
| `+0x4064` | `int` | lock flag |
| `+0x4068` | `DWORD` | thread id dona do lock recursivo |

## Métodos confirmados

| Símbolo | Endereço |
|---------|----------|
| `??0GlobalIDMap@r@@QEAA@H@Z` | `0x1801ba8a0` |
| `??1GlobalIDMap@r@@QEAA@XZ` | `0x1801babf0` |
| `?registerID@GlobalIDMap@r@@QEAAXAEBVGlobalID@2@PEAX@Z` | `0x1801bac60` |
| `?unregisterID@GlobalIDMap@r@@QEAAXAEBVGlobalID@2@@Z` | `0x1801baeb0` |
| `?getPointer@GlobalIDMap@r@@QEBAPEAXAEBVGlobalID@2@@Z` | `0x1801baff0` |
| `?getGlobalIDList@GlobalIDMap@r@@QEBAXGAEAV?$Vector@VGlobalID@r@@V?$ScratchPadAllocator@VGlobalID@r@@@2@@2@@Z` | `0x1801bb0e0` |

Exportados e resolvidos dinamicamente pelo SDK (presentes em `rl_rmdwin10_f.dll` e `rl_rmdwin7_f.dll`):

- `?getInstance@GlobalIDMap@r@@SAPEAV12@XZ`
- `?getNumEntries@GlobalIDMap@r@@QEBAHXZ`
- `?getMaxEntries@GlobalIDMap@r@@QEBAHXZ`
- `?getValidityNumber@GlobalIDMap@r@@SAIXZ`

O vetor retornado por `getGlobalIDList` usa `r::ScratchPadAllocator` (layout 16 bytes: data, count, capacityFlags). O SDK libera o buffer com `?free@ScratchPad@r@@YAXPEAX@Z` quando o bit 30 de `capacityFlags` está limpo.

## SDK

Wrapper somente leitura: `src/SDK/Game/Entity/GlobalIDMap.h` / `.cpp`.

- `Snapshot(outEntries)`: lê o array diretamente via `ReadProcessMemory`, com retry se `getValidityNumber()` mudar, e ignora sentinelas/entradas nulas/classId 0.
- `GetGlobalIDList(classId, outIds)`: usa a função exportada do jogo para filtrar por class id.
- `DumpGlobalIDMap()` em `EternalFireFix/src/Debug/SpawnerDebug.cpp` (F9) registra resumo, class ids e entradas com RTTI `Entity`/`Archetype`/`GameObject` para descobrir IDs de entidades como HissAgent/HissGuard/Ahti.

## Evidência em runtime (2026-12-30)

- Módulo resolvido: `rl_rmdwin10_f.dll`
- Instância: `0x010e5ee0`
- Entradas ativas: `769862`
- Capacidade (`[+0x40]`): `4194304` slots (`4.194.304 * 16 bytes = 64 MB`)
- Validity number: `769871`
- O limite do `Snapshot()` foi ajustado de `1<<20` para `1<<24` slots por causa da capacidade real observada.

## Pendências

- Executar o dump em runtime no jogo para mapear class ids/objetos concretos.
- Investigar onde `content::EntityArchetype` armazena o nome do arquétipo para correlacionar IDs numéricos a nomes.
