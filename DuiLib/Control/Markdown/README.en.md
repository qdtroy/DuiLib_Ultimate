# CMarkdownUI

[中文](README.md) · [Runnable example](../../../Demos/MarkdownDemo/README.md)

A read-only Markdown view for Unicode and ANSI Windows builds. MD4C parses UTF-16 into text and formatting ranges. One DuiLib RichEdit control provides selection, plain-text copying and scrolling across paragraphs. GDI+ paints images, quote backgrounds and code backgrounds.

## Build

The [v100 demo](../../../Demos/MarkdownDemo/README.md) needs ATL, the Windows SDK and code page 936 for legacy sources. New C++ files use UTF-8 with BOM.

Markdown is **on by default** in both Unicode and ANSI builds. Rebuild DuiLib and the host together, matching platform, runtime, character set, static/DLL mode and switch. The enabled DLL adds exports. Avoid binding by ordinal. Remove old extension sources, private registrations and duplicate MD4C builds when upgrading. The built-in factory takes precedence over custom XML callbacks. Rename an existing custom `<Markdown>` tag or disable this feature.

- Visual Studio: build DuiLib/DuiLib.vcxproj as usual. To disable the control, pass `/p:DuiLibUseMarkdown=false` to MSBuild and define `DUILIB_USE_MARKDOWN=0` in the host. Alternatively import [Markdown.props](Markdown.props) in the host after project settings and before source items, with the same property. The property sheet sets the macro. The library project selects the sources.
- CMake: use `-DDUILIB_USE_MARKDOWN=OFF` to disable it. Linking the DuiLib CMake target propagates the definition. Consumers linking a .lib path directly must set the matching macro themselves. A custom build may include [Markdown.cmake](Markdown.cmake) and call `duilib_configure_markdown(my_target "${dui}")` with the absolute DuiLib directory. Exclude UIMarkdown.cpp from any earlier glob.
- Custom source lists: add Control/UIMarkdown.cpp, Control/Markdown/{MarkdownParser,MarkdownStyle}.cpp and 3rd/md4c/md4c.c once. Add 3rd to the include directories. Define `MD4C_USE_UTF16` and `md_parse=duilib_md4c_parse_utf16` on the parser and MD4C only. Compile md4c.c as C without a C++ precompiled header. Link GDI+. If disabled, omit all four files and set the macro to 0.

## Using the control

Include `UIlib.h` and use the global factory as in [Sample.h](../../../Demos/MarkdownDemo/Sample.h). A worker can call `Markdown::Parse`. On success, pass the unmodified result to the UI thread for `view->SetParsedDocument(std::move(document))`. Keep all control calls on that thread.

Use wide `SetMarkdown` even in ANSI builds. TCHAR input via SetText and XML attributes depends on the current code page. The Markdown control prefers Msftedit in ANSI mode. Hangul and basic-plane symbols keep the body or code font when it covers the glyph. Missing glyphs use Malgun Gothic or Segoe UI Emoji. Common supplementary emoji use Segoe UI Emoji. The control limits explicit fallback to 128 ranges per layout, or 32 above 4096 UTF-16 units. RichEdit handles the rest. Actual coverage depends on RichEdit and installed fonts. Monochrome emoji are expected. Complex sequences and color are not guaranteed.

Copy the current style by value before changing its font names. The caller owns the editable copy. Document text, blocks and runs are read-only views. Use a separate output object when parsing on a worker.

With GDI+ initialized, call `view->SetFontFile(L"C:\\Fonts\\Reader.ttf", L"Reader")` with a trusted local absolute path and the actual family name. The control validates the family and registers the font in process memory. It accepts supported TTF, OTF and TTC files up to 64 MiB. A failed load leaves the previous selection intact. Each instance releases its registration on replacement, `ClearFontFile()` or destruction. The file family overrides the body family until cleared. Code and fallback fonts remain independent. XML `mdfontfamily` and JSON `fontFamily` accept names only.

```xml
<Window>
  <Style name="reader" value="mdpreset=&quot;A&quot; mdaccent=&quot;#1261B9&quot;" />
  <VerticalLayout>
    <Markdown name="doc" style="reader" mdpaddingx="30" mdsmooth="true" bkcolor="#FFFFFFFF" />
  </VerticalLayout>
</Window>
```

```cpp
DuiLib::CMarkdownUI* view = dynamic_cast<DuiLib::CMarkdownUI*>(manager.FindControl(_T("doc")));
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
- `SetImageProvider` maps an identifier to a shared `Gdiplus::Image`. Return an empty pointer to display the alt text. The control does no fetching. Keep the control alive throughout callbacks. Replacing the document or provider inside a lookup discards the old result and retries once. Further changes use the latest alt text until the next refresh. Look up cached images synchronously, then call `RefreshImages` on the UI thread after an asynchronous load. Keep any backing stream alive for the lifetime of the image.
- Each refresh queries up to 256 distinct, case-sensitive IDs once each, including misses. Images exceeding a combined 16,777,216 source pixels by ID keep their alt text. This limits retained images only. The host controls decoding, backing streams, and cross-document caches. During refresh, the old and new sets can coexist.
- At the same DPI, RichEdit reflows text on width changes. Only image paragraph heights need updating. DPI, content and style changes still reapply formatting.

## Rendering and limits

The view handles H1–H6, paragraphs, emphasis, bold, strikethrough, lists, quotes, rules, inline and fenced code, links and block images. Copying returns plain text. Raw HTML is literal text. The named entities handled are `amp`, `lt`, `gt`, `quot`, `apos` and `nbsp`. Tables, syntax highlighting and browser layout are outside the supported subset.

Layout runs on the UI thread. Split long articles where practical. Limits are 1,048,576 UTF-16 code units per source, 8,192 blocks, 32,768 formatting ranges, 32 nested lists and 2,048 UTF-16 code units per link or image target.

## Smooth rendering

The control defaults to native rendering. The demo enables `mdsmooth="true"` and provides a smoothing toggle in the menu. Use `view->SetSmoothRendering(true)` or `false` to change it at runtime and `view->IsSmoothRendering()` to read the setting. Presets and JSON stylesheets leave this local option unchanged. Toggling repaints the view while retaining layout, selection, link positions and scrolling.

Text uses 2×2 supersampling and images use high-quality bicubic interpolation. Each reader reuses one sampling bitmap sized for dirty regions, capped at 32 MiB. The bitmap stays allocated between paints until smoothing is disabled, the document is cleared or the reader is destroyed. Native text rendering remains in use for viewports above 2,097,152 pixels or 8,192 pixels per side, translucent backgrounds in layered windows, embedded controls, horizontal scrolling, scrollbar correction and unavailable text services or buffers.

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

## Module lifetime

Each DuiLib module retains one process-lifetime reference to each RichEdit DLL it uses. Concurrent loads release redundant references. Windows release their text services on destruction. The shared module reference keeps code available for external OLE interfaces and survives dynamic unloading of DuiLib itself. Failed loads can be retried.
