# MarkdownDemo

在同一个 DuiLib 窗口中切换两种排版，或加载 [theme.json](theme.json) 预览自己的样式。点击菜单“平滑渲染：开 / 关”可对比同一段文字与图片的边缘。示例中的湖景由 GDI+ 在本地绘制。点击“路线库”会显示宿主收到的链接标识。

Try two layouts on the same document, then load [theme.json](theme.json) to change the typography and colors. Toggle the last menu item to compare native and smoothed rendering without reflow. GDI+ draws the landscape locally. Click the route link to see the identifier passed to the host.

| A · 舒展 / Comfortable | B · 紧凑 / Compact |
| --- | --- |
| ![默认排版，正文 16，行高 26](images/comfortable.png) | ![紧凑排版，正文 14，行高 22](images/compact.png) |

## Visual Studio

直接打开 [MarkdownDemo.vcxproj](MarkdownDemo.vcxproj)，选择 Win32 或 x64，按 F5。需要 MSVC v143、Windows SDK 和 C++ 桌面开发组件。编译后，示例样式表位于 EXE 旁。此工程独立构建，不需要更改仓库根目录的解决方案。

Open [MarkdownDemo.vcxproj](MarkdownDemo.vcxproj), select Win32 or x64 and press F5. Install the Desktop development with C++ workload, MSVC v143 and a Windows SDK. The project builds independently and places the sample stylesheet beside the executable.

## CMake / CTest

从仓库根目录运行下列命令。示例使用 Visual Studio 2022。对于 Visual Studio 2026，将生成器改为 `Visual Studio 18 2026`。Win32 使用另一个构建目录和 `-A Win32`。

Run these commands from the repository root. For Visual Studio 2026, use the generator `Visual Studio 18 2026`. For a 32-bit build, choose a separate directory and pass `-A Win32`.

```powershell
$build = Join-Path $env:TEMP 'duilib-markdown-x64'
cmake -S Demos/MarkdownDemo -B $build -G "Visual Studio 17 2022" -A x64 -T v143
cmake --build $build --config Release --parallel 4
ctest --test-dir $build -C Release --output-on-failure
& "$build/Release/MarkdownDemo.exe"
```

- [Sample.h](Sample.h) — XML 注册、文档和图片回调 / XML factory, document and image provider.
- [Demo.cpp](Demo.cpp) — 菜单、样式切换与链接事件 / Menu commands, styles and link events.
- [Check.cpp](Check.cpp) — 离线测试与截图 / Offline checks and snapshots. The two images above come from `preview-480-96.png` and `compact.png` in the CTest build directory.
- [控件文档](../../Extensions/Markdown/README.md) · [English integration guide](../../Extensions/Markdown/README.en.md)
