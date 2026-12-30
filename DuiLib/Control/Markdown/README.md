# CMarkdownUI

[English](README.en.md) · [示例与效果截图](../../../Demos/MarkdownDemo/README.md)

可选的 Windows Unicode 只读控件。MD4C 生成 UTF-16 文档和样式区间，单个 DuiLib RichEdit 保持原生选区、复制和滚动，GDI+ 绘制宿主图片、引用和代码底色。示例在 [MarkdownDemo](../../../Demos/MarkdownDemo)，包含一份[可加载的样式表](../../../Demos/MarkdownDemo/theme.json)。

## 构建示例

可直接打开 [MarkdownDemo.vcxproj](../../../Demos/MarkdownDemo/MarkdownDemo.vcxproj) 编译运行。工程默认使用 VS2010 v100。原库需要 ATL、Windows SDK 和代码页 936，新增 C++ 文件使用带 BOM 的 UTF-8。

也可在仓库根目录用 PowerShell 运行。以下命令以 VS 2026 的 v143 工具集为例，VS 2022 可将生成器改为 Visual Studio 17 2022。

```powershell
$build = Join-Path $env:TEMP 'duilib-md-demo-x64'
cmake -S Demos/MarkdownDemo -B $build -G "Visual Studio 18 2026" -A x64 -T v143
cmake --build $build --config Release --parallel 4
ctest --test-dir $build -C Release --output-on-failure
& "$build/Release/MarkdownDemo.exe"
```

Win32 使用不同的构建目录并改为 `-A Win32`。Debug 同时替换两处配置名。对照组配置 `-DMARKDOWN_ENABLED=OFF` 只构建原始 DuiLib 静态库。示例不依赖原仓库的预编译 DLL 或 CEF。运行时需要相应架构的 MSVC 运行库及 Windows RichEdit。菜单可切换 A、B、加载 JSON 或恢复默认。链接只显示宿主收到的标识。

## 接入现有项目

本控件作为可选源码组件编译到 Unicode 宿主。仅包含 `UIlib.h` 不会注册 `<Markdown>`。原工程、全局工厂和 DuiLib DLL 导出保持不变。使用 v100 已提供的 lambda、`std::function`、`std::shared_ptr` 和 `std::array`，不要求开启新版 C++ 标准。

若从早期的 `Extensions/Markdown` 示例迁移，移除旧的编译项并更新包含路径。MD4C 位于 `3rd/md4c`，只编译一份，并确保使用 UTF-16。不要同时导入属性表和手动添加相同源文件。

已有目标应公开 DuiLib 头文件搜索路径（可直接包含 UIlib.h）和一致的 Unicode、静态或动态链接定义。CMake 工程需启用 C 与 C++。控件放在 DuiLib/Control/Markdown 子目录，原有工程只扫描 Control 目录的直属源文件，因此默认构建保持不变。

```cmake
set(MARKDOWN_DUILIB_TARGET my_duilib)
add_subdirectory(DuiLib/Control/Markdown)
target_link_libraries(my_app PRIVATE duilib_markdown)
```

使用 MSBuild 时，在宿主工程导入 Microsoft.Cpp.targets 前导入 [Markdown.props](Markdown.props)，路径按工程位置调整。此方式已包含 MD4C，无需重复添加源文件。

手动集成时将 DuiLib/Control/Markdown 和 3rd 加入头文件搜索路径，编译控件目录下三个 .cpp 文件和 3rd/md4c/md4c.c。给 MarkdownParser.cpp 与 md4c.c 同时定义 MD4C_USE_UTF16，C 文件不使用 C++ 预编译头，链接 gdiplus。发布时保留 [MD4C 许可](../../../3rd/md4c/LICENSE.md) 和 [DuiLib 许可](../../../LICENSE)。

包含 `UIMarkdown.h`，在首次创建 XML 界面前使用 `using namespace DuiLib;` 和 `REGIST_DUICONTROL(CMarkdownUI)` 注册一次，见 [Sample.h](../../../Demos/MarkdownDemo/Sample.h)。将控件放在布局内，在界面线程操作控件和 GDI+ 资源。可在后台调用 `Markdown::Parse`，成功后在界面线程调用 `view->SetParsedDocument(std::move(document))`。控件不创建线程。

```xml
<Window>
  <Style name="notice" value="mdpreset=&quot;A&quot; mdaccent=&quot;#1261B9&quot;" />
  <VerticalLayout>
    <Markdown name="doc" style="notice" mdpaddingx="30" mdsmooth="true" bkcolor="#FFFFFFFF" />
  </VerticalLayout>
</Window>
```

```cpp
DuiLib::CMarkdownUI* view = dynamic_cast<DuiLib::CMarkdownUI*>(manager.FindControl(L"doc"));
if (view) {
    view->SetMarkdown(L"# 更新说明\n\n打开[教程](guide)查看详情。");
    view->SetStyleSheet("{\"schema\":1,\"base\":\"B\",\"accent\":\"#006F72\"}");
    auto custom = view->GetMarkdownStyle();
    custom.paragraphGap = 14;
    view->SetMarkdownStyle(custom);
    view->ClearMarkdownStyle();
    view->SetStyleSheet("");
}
```

- SetMarkdown 在解析成功后替换正文，传空串清空。SetText 也按 Markdown 解释。请勿绕过模型直接调用 ReplaceSel、StreamIn 等继承的编辑接口。
- SetLinkHandler 接收原始目标字符串，不执行跳转。宿主自行区分业务标识与允许的外链，并负责校验。回调期间不要同步销毁窗口。
- SetImageProvider 接受图片标识，返回共享 Gdiplus::Image。只做本地缓存查询。未命中时显示替代文字，宿主可异步加载完成后在 UI 线程调用 RefreshImages。控件不自动访问 URL 或读取文档里指定的路径。若图片从流创建，宿主须确保底层流与图片同寿命。
- 支持 H1–H6、段落、加粗、斜体、删除线、列表、引用、分隔线、代码、链接和按比例缩放的独占行图片。图片命中后用等长占位符保留选区索引。复制采用原生纯文本选区，不复制图片。HTML 按普通文字处理。只解码 amp、lt、gt、quot、apos、nbsp 这六个常用实体。不提供表格、语法高亮或通用网页布局。
- 输入上限为 1,048,576 个 UTF-16 单元，最多 8,192 段、32,768 个样式区间、32 层列表、链接及图片目标各 2,048 个单元。实际使用建议将过长的文章分篇，排版在 UI 线程进行。

## 平滑渲染

控件默认沿用原生绘制。示例通过 `mdsmooth="true"` 开启平滑渲染，点击“平滑渲染”菜单项可即时切换。也可在 C++ 中调用 `view->SetSmoothRendering(true)`，传入 `false` 关闭，用 `view->IsSmoothRendering()` 读取配置。开关独立于预设和 JSON 样式表，切换只触发重绘，保留换行、选区、链接坐标和滚动位置。

开启后，文字在水平、垂直两个方向各采样两次，四个像素平均后写回原尺寸。图片使用 GDI+ 高质量双三次插值。额外缓冲区只按正文的刷新区域分配，最高 32 MiB。可视正文超过 2,097,152 像素或单边超过 8,192 像素、分层窗口使用透明或半透明底色、文本服务不可用或缓冲创建失败时，文字回退到原生绘制。嵌套子控件、横向滚动和滚动条修正也沿用原生路径。

## 样式表协议 v1

样式表可由宿主传入 UTF-8 字节串（SetStyleSheet），或从宿主指定的本地文件读入（LoadStyleSheet）。上限 16 KiB。独立样式表只接收以下一层 JSON 对象，拒绝未知字段、重复字段、未知版本、非法类型和越界值。失败时返回 false，旧样式保持不变。样式不含任意 CSS、文件名、图片来源或回调指令。

| JSON 键 | 类型与范围 | A / B |
|---|---|---|
| schema | 必填整数 1 | 协议版本 |
| base | A 或 B | 无指定时沿用 XML 预设，否则默认 A |
| fontSize | 10–40 | 16 / 14 |
| lineHeight | 字号的 1.5 倍以上，最大 96 | 26 / 22 |
| paddingX | 0–96 | 30 / 20 |
| paragraphGap | 0–80 | 12 / 8 |
| h1 至 h6 | 各 10–72 | 26,19,18,17,16,16 / 22,17,16,15,14,14 |
| imageMaxHeight | 16–1024 | 480 |
| fontFamily、codeFont | 1–31 个 UTF-16 单元的字体名称 | Microsoft YaHei UI、Consolas |
| color、headingColor | #RRGGBB | #324155、#152639 |
| accent | #RRGGBB | #1261B9 / #006F72 |
| quoteBackground | #RRGGBB | #EEF5FF / #EEF7F6 |
| codeBackground | #RRGGBB | #F1F4F8 / #F2F5F6 |

尺寸使用 96 DPI 逻辑像素整数。XML 中 base 映射为 mdpreset，其他字段加 md 前缀，属性名忽略大小写，schema 只用于 JSON。先由样式表 base、XML mdpreset、默认 A 依次选定基础预设，再依次覆盖 XML 单项和 JSON 单项。C++ 的 SetMarkdownStyle 对整个结果显式覆盖，ClearMarkdownStyle 撤销该层，SetStyleSheet 传空串撤销 JSON 层。各层都以替换方式更新，未给出的属性不会继承上一份 JSON。设计器更改字号时应确保最终行高符合下限。

## 来源与验证

核心来自 [MD4C release-0.5.3](https://github.com/mity/md4c/tree/472c417005c2c71b8617de4f7b8d6b30411d78f4)，MIT 许可。保留源文件和许可。md4c.c 的 MD_ANALYZE_NOSKIP_EMPH 分支将字符集合字面量改用已有的 _T 宏，匹配 UTF-16 的 md_strchr，消除 MSVC C4133。md4c.h 仅移除注释行尾空格。

CTest 的 demo-smoke 隐藏启动真实示例，markdown 使用本地合成文档验证解析、窗口内格式、选区、鼠标消息、滚动、配置、平滑开关、局部重绘与 DPI。图片在测试工作目录下生成。SizeBaseline、SizeCore 和 SizeFull 采用同一探针，分别使用原始 RichEdit、Markdown 控件、额外引用样式文件入口。用 Release 可执行文件字节数之差比较增量，不把例图、示例窗口或单独的检查程序计入。
