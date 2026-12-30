# Native Text Rendering Investigation

Program: `renderer_rmdwin10_f.dll` (`/renderer_rmdwin10_f.dll`)
Date: 2026-12-30

## Evidence

- **CONFIRMED** `ghidra_get_class_info` for `rend::Font` reports 11 methods, including:
  - `getGlyph` @ `18021e910`
  - `getVertexData` @ `18021e920`
  - `getIndexData` @ `18021e930`
  - `getTexture` @ `18021e940`
  - `getTextureFormat` @ `18021e950`
  - `getSDFSize` @ `18021e960`
  - `getDefaultFont` @ `18021e970`
  - `getKerningOffset` @ `18021e9e0`
- **CONFIRMED** `ghidra_get_function_info` for `rend::Font::getDefaultFont` @ `18021e970` returns `Font * __cdecl (void)` and lazily constructs the default font via `DAT_180902d10`.
- **CONFIRMED** `ghidra_get_disassembly` for `rend::ShapeEngine::setDrawMode` @ `1800feec0`, `setBlendMode` @ `1800feef0`, `setFont` @ `1800ff040`, `setTextSize` @ `1800ff070` and `setAspectRatio` @ `1800ff2a0` shows per-thread slices (`r::getCurrentThread() * 0xD0`) writing `+0x18`, `+0x1c`, `+0x30`, `+0x38` and `+0x4c`.
- **CONFIRMED** `ghidra_get_function_info` reports getters `getDrawMode` @ `1800ff360`, `getBlendMode` @ `1800ff390`, `getFont` @ `1800ff4b0`, `getTextSize` @ `1800ff4e0`, `getAspectRatio` @ `1800ff540`, and `getColor` @ `1800ff310`.
- **CONFIRMED** `ghidra_get_disassembly` for `getColor` @ `1800ff310` uses a hidden out-pointer in `RDX` (`RCX=this`, `RDX=Color*`, returns `RAX=out`). `setColor(Color*)` @ `1800fee70` takes `RCX=this`, `RDX=Color*` and stores bytes in `B,G,R,A` order at slice `+0x14`.
- **CONFIRMED** `ghidra_get_function_info` / `ghidra_get_disassembly` for `rend::ShapeEngine::drawText`:
  - char overload @ `180223110`, wchar_t overload @ `180223130`
  - both wrap common implementation @ `1802279a0`
  - char overload passes encoding `1`, wchar_t passes `2`; signature is `(this, Vector2* pos, string, Pivot)` with `RCX=this`, `RDX=pos`, `R8=text`, `R9D=encoding/pivot`.
- **CONFIRMED** `ghidra_get_pseudocode` for common drawText @ `1802279a0` switches on Pivot:
  - `3` = TopLeft (`x offset 0`, `y offset 0`);
  - `0/1/2` horizontally centered variants; `4/6/8` right-aligned variants; `5` bottom-left.
  - Coordinates are viewport-normalized; glyph X offsets are divided by aspect ratio (slice `+0x4c`).
- **CONFIRMED** `ghidra_get_function_info` for `rend::ShapeEngine::render` @ `180224690` returns `void __thiscall render(ShapeEngine* this, DrawMode drawMode)`. Disassembly shows `RCX=this`, `EDX=drawMode`, a dedicated `DrawMode==2` UI pre-pass (`0x180224744`), and a main loop over 22 thread slices consuming queued commands.
- **CONFIRMED** `ghidra_get_disassembly` / pseudocode for `rend::ProgressBar::render` @ `18021f470` is a reference native text user:
  - sets color `+0x14`, font `+0x30` (default font), text size `+0x38 = 0x3ca3d70a` (`0.02`), draw mode `+0x18 = 2`, blend mode `+0x1c = 3`, aspect ratio `+0x4c = width/height`;
  - calls common drawText @ `1802279a0` with normalized position `(0.5, y)` and pivot `2` (and a second label with pivot `0`).

## Inference

- **HYPOTHESIS** hooking `rend::ShapeEngine::render` on `DrawMode == 2`, applying the same slice state as `ProgressBar::render` through the public setters, calling `drawText` with `Pivot=3` (TopLeft) before the original render, and restoring the prior slice state can display plugin text through the game's native SDF renderer without touching the renderer's GPU resources directly.
- Runtime validation in Control is still required. Because renderer internals are undocumented, the module treats installation as optional and never fails `ControlSDK::Initialize` when `renderer_rmdwin10_f.dll` is not loaded or the hook cannot be installed.

## DX11 Renderer Variant (`renderer_rmdwin7_f.dll`)

- **CONFIRMED** via Ghidra (`/renderer_rmdwin7_f.dll`) symbol/RVA resolution:
  - `ShapeEngine::render` @ `0x20ACD0`
  - `ShapeEngine::drawText` @ `0x209750`
  - `ShapeEngine::setColor(Color)` @ `0x0F1F30`
  - `ShapeEngine::getColor` @ `0x0F23D0`
  - `ShapeEngine::setDrawMode` @ `0x0F1F80`
  - `ShapeEngine::getDrawMode` @ `0x0F2420`
  - `ShapeEngine::setBlendMode` @ `0x0F1FB0`
  - `ShapeEngine::getBlendMode` @ `0x0F2450`
  - `ShapeEngine::setFont` @ `0x0F2100`
  - `ShapeEngine::getFont` @ `0x0F2570`
  - `ShapeEngine::setTextSize` @ `0x0F2130`
  - `ShapeEngine::getTextSize` @ `0x0F25A0`
  - `ShapeEngine::setAspectRatio` @ `0x0F2360`
  - `ShapeEngine::getAspectRatio` @ `0x0F2600`
  - `Font::getDefaultFont` @ `0x204FB0`
- **CONFIRMED**: RVAs are not a uniform shift from the win10 variant; each variant uses its own explicit table.

## Implementation

- `src/SDK/Graphics/NativeTextOverlay.h/.cpp`
  - `HOOK_REGISTER(NativeTextOverlay)` in its own `.cpp`
  - selects runtime variant: `renderer_rmdwin10_f.dll` (DX12) or `renderer_rmdwin7_f.dll` (DX11)
  - hooks `rend::ShapeEngine::render` at the variant RVA (`0x224690` win10 / `0x20ACD0` win7)
  - injects only on `DrawMode == 2`
  - API: `SetText`, `SetVisible`, `SetPosition(normalizedX, normalizedY)`, `SetFontSize(normalizedSize)`, `SetColor`
  - default configuration: visible, empty text, position `(0.02, 0.03)`, text size `0.02`, white
  - status: **DX12 RUNTIME VALIDATED; DX11 PENDING RUNTIME VALIDATION**
