# MarkdownDemo

在同一个 DuiLib 窗口中切换两种排版，或加载 [theme.json](theme.json) 预览自己的样式。点击菜单“平滑渲染：开 / 关”可对比同一段文字与图片的边缘。示例中的湖景由 GDI+ 在本地绘制。点击“路线库”会显示宿主收到的链接标识。

Try two layouts on the same document, then load [theme.json](theme.json) to change the typography and colors. Toggle the smoothing menu item to compare native and smoothed rendering without reflow. GDI+ draws the landscape locally. Click the route link to see the identifier passed to the host.

| A · 舒展 / Comfortable | B · 紧凑 / Compact |
| --- | --- |
| ![默认排版，正文 16，行高 26](images/comfortable.png) | ![紧凑排版，正文 14，行高 22](images/compact.png) |

## 通知中心示例 / Notification center

从“通知中心示例”选择“浅色主题”或“深色主题”。点击左侧样文阅读，右上角可切换主题，按 Esc 返回。三篇样文及配图均来自本地，无需账号或联网，红点仅作展示。

Open the notification menu to preview a light or dark window. Select an article, switch themes or press Esc to return. All three articles and their artwork are local. The dots are illustrative.

| 浅色 / Light | 深色 / Dark |
| --- | --- |
| ![通知中心浅色](images/notice-light.png) | ![通知中心深色](images/notice-dark.png) |

## Visual Studio

直接打开 [MarkdownDemo.vcxproj](MarkdownDemo.vcxproj)，选择 Win32 或 x64，按 F5。默认使用 VS2010 的 v100 工具集。原库需要 ATL、Windows SDK 和中文源文件代码页 936。新增 C++ 文件使用带 BOM 的 UTF-8。编译后，示例样式表位于 EXE 旁。此工程独立构建，不需要更改仓库根目录的解决方案。

Open [MarkdownDemo.vcxproj](MarkdownDemo.vcxproj), select Win32 or x64 and press F5. The default toolset is VS2010 v100. The original library requires ATL, a Windows SDK and code page 936. New C++ sources use UTF-8 with BOM. The project builds independently and places the sample stylesheet beside the executable.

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
- [NoticeWindow.cpp](NoticeWindow.cpp) — 双主题窗口 / Local theme preview. `MarkdownDemo.exe --check-notices` writes `notice-light.png` and `notice-dark.png` to the working directory.
- [Check.cpp](Check.cpp) — 离线测试与截图 / Offline checks and snapshots. The two images above come from `preview-480-96.png` and `compact.png` in the CTest build directory.
- [控件文档](../../DuiLib/Control/Markdown/README.md) · [English integration guide](../../DuiLib/Control/Markdown/README.en.md)
