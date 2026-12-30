# CMarkdownUI

[中文](README.md) · [Runnable example](../../../Demos/MarkdownDemo/README.md)

A read-only Markdown view for Windows Unicode applications. MD4C parses UTF-16 into text and formatting ranges. One DuiLib RichEdit control provides selection, plain-text copying and scrolling across paragraphs. GDI+ paints images, quote backgrounds and code backgrounds.

## Build

This optional control builds into a Unicode host. Including `UIlib.h` alone does not register `<Markdown>`. The original projects, global factory and DuiLib DLL exports remain unchanged. The code uses lambdas, `std::function`, `std::shared_ptr` and `std::array` as supported by MSVC v100.

When migrating from `Extensions/Markdown`, remove the old source entries and update include paths. Build a single UTF-16 copy of MD4C from `3rd/md4c`. Choose either the property sheet or manual source integration.

Enable C for MD4C and C++ for the control, and provide a Unicode DuiLib target that exports the include directory containing `UIlib.h`. Use the same static or DLL configuration as the host. The existing build scans only the immediate source files in Control, so the Markdown subdirectory is opt-in. Substitute the actual target names below.

```cmake
set(MARKDOWN_DUILIB_TARGET my_duilib)
add_subdirectory(DuiLib/Control/Markdown)
target_link_libraries(my_app PRIVATE duilib_markdown)
```

The [demo](../../../Demos/MarkdownDemo/README.md) targets VS2010 v100 with ATL. Import [Markdown.props](Markdown.props) before Microsoft.Cpp.targets in the host project. This includes MD4C.

For manual integration, add DuiLib/Control/Markdown and 3rd to the include path. Compile the three extension `.cpp` files and `3rd/md4c/md4c.c`. Define `MD4C_USE_UTF16` for both `MarkdownParser.cpp` and `md4c.c`. Compile the latter as C without a C++ precompiled header. Link GDI+. The [sample project](../../../Demos/MarkdownDemo/MarkdownDemo.vcxproj) compiles the original DuiLib sources with code page 936 and the new sources as UTF-8.

## Register the control

Include `UIMarkdown.h` and register the control once before building the XML layout with `using namespace DuiLib;` and `REGIST_DUICONTROL(CMarkdownUI)`. See [Sample.h](../../../Demos/MarkdownDemo/Sample.h). Access the control on the UI thread. A worker can call `Markdown::Parse` and pass a successful result to the UI thread for `view->SetParsedDocument(std::move(document))`. The control does not create worker threads.

```xml
<Window>
  <Style name="reader" value="mdpreset=&quot;A&quot; mdaccent=&quot;#1261B9&quot;" />
  <VerticalLayout>
    <Markdown name="doc" style="reader" mdpaddingx="30" mdsmooth="true" bkcolor="#FFFFFFFF" />
  </VerticalLayout>
</Window>
```

```cpp
DuiLib::CMarkdownUI* view = dynamic_cast<DuiLib::CMarkdownUI*>(manager.FindControl(L"doc"));
if (view) {
    view->SetMarkdown(L"# Field notes\n\nOpen the [map](routes).");
    view->SetStyleSheet("{\"schema\":1,\"base\":\"B\",\"accent\":\"#006F72\"}");
    auto custom = view->GetMarkdownStyle();
    custom.paragraphGap = 14;
    view->SetMarkdownStyle(custom);
}
```

- `SetMarkdown` replaces the document on success. Pass an empty string to clear it. `SetText` also accepts Markdown. Direct RichEdit mutations such as `ReplaceSel` bypass the document model.
- `SetLinkHandler` receives the raw target after a click. The host decides which targets to accept and how to handle them. Defer window destruction until the callback has returned.
- `SetImageProvider` maps an identifier to a shared `Gdiplus::Image`. Return an empty pointer to display the alt text. The control does no fetching. Look up cached images synchronously, then call `RefreshImages` on the UI thread after an asynchronous load. Keep any backing stream alive for the lifetime of the image.

## Rendering and limits

The view handles H1–H6, paragraphs, emphasis, bold, strikethrough, lists, quotes, rules, inline and fenced code, links and block images. Copying returns plain text. Raw HTML is literal text. The named entities handled are `amp`, `lt`, `gt`, `quot`, `apos` and `nbsp`. Tables, syntax highlighting and browser layout are outside the supported subset.

Layout runs on the UI thread. Split long articles where practical. Limits are 1,048,576 UTF-16 code units per source, 8,192 blocks, 32,768 formatting ranges, 32 nested lists and 2,048 UTF-16 code units per link or image target.

## Smooth rendering

The control defaults to native rendering. The demo enables `mdsmooth="true"` and provides a smoothing toggle in the menu. Use `view->SetSmoothRendering(true)` or `false` to change it at runtime and `view->IsSmoothRendering()` to read the setting. Presets and JSON stylesheets leave this local option unchanged. Toggling repaints the view while retaining layout, selection, link positions and scrolling.

Text uses 2×2 supersampling and images use high-quality bicubic interpolation. Only the dirty text area needs a temporary bitmap, capped at 32 MiB. Native text rendering remains in use for viewports above 2,097,152 pixels or 8,192 pixels per side, translucent backgrounds in layered windows, embedded controls, horizontal scrolling, scrollbar correction and unavailable text services or buffers.

## Stylesheet v1

Pass UTF-8 to `SetStyleSheet` or a local path to `LoadStyleSheet`. The flat JSON object can be up to 16 KiB. Unsupported schema versions, unknown or duplicate keys, invalid types and out-of-range values fail without replacing the current style. Each stylesheet replaces the previous JSON layer. See [theme.json](../../../Demos/MarkdownDemo/theme.json).

Choose the base preset from JSON `base`, XML `mdpreset`, then default A, in that order of preference. Apply individual XML attributes first and JSON fields second. XML names use the `md` prefix and are case-insensitive, for example `mdfontsize`. A complete C++ style supplied with `SetMarkdownStyle` overrides the result. Call `ClearMarkdownStyle()` to remove that override and `SetStyleSheet("")` to remove the JSON layer.

Sizes are integer logical pixels at 96 DPI. Colors use `#RRGGBB`.

| Field | Accepted values | A / B defaults |
| --- | --- | --- |
| schema | Required integer 1, JSON only | 1 |
| base | A or B | A unless set in XML |
| fontSize | 10–40 | 16 / 14 |
| lineHeight | At least 1.5 times fontSize, up to 96 | 26 / 22 |
| paddingX | 0–96 | 30 / 20 |
| paragraphGap | 0–80 | 12 / 8 |
| h1 to h6 | 10–72 each | 26,19,18,17,16,16 / 22,17,16,15,14,14 |
| imageMaxHeight | 16–1024 | 480 |
| fontFamily, codeFont | 1–31 UTF-16 units per name | Microsoft YaHei UI, Consolas |
| color, headingColor | Text, heading | #324155, #152639 |
| accent | Link and quote accent | #1261B9 / #006F72 |
| quoteBackground | Quote fill | #EEF5FF / #EEF7F6 |
| codeBackground | Code fill | #F1F4F8 / #F2F5F6 |

## Dependencies

Keep the [DuiLib license](../../../LICENSE) and [MD4C license](../../../3rd/md4c/LICENSE.md) with redistributions. The vendored parser is [MD4C 0.5.3](https://github.com/mity/md4c/tree/472c417005c2c71b8617de4f7b8d6b30411d78f4). The character set literal in the `MD_ANALYZE_NOSKIP_EMPH` branch uses the existing `_T` macro for UTF-16 builds. The header has trailing whitespace removed.
