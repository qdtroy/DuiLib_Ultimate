# CMarkdownUI

[English](README.en.md) · [示例与效果截图](../../../Demos/MarkdownDemo/README.md)

适用于 Windows Unicode 和 ANSI 工程的只读 Markdown 控件。MD4C 生成 UTF-16 文档和样式区间，单个 DuiLib RichEdit 保持原生选区、复制和滚动，GDI+ 绘制宿主图片、引用和代码底色。示例在 [MarkdownDemo](../../../Demos/MarkdownDemo)，包含一份[可加载的样式表](../../../Demos/MarkdownDemo/theme.json)。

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

Win32 使用不同的构建目录并改为 `-A Win32`。Debug 同时替换两处配置名。对照组配置 `-DDUILIB_USE_MARKDOWN=OFF` 构建关闭控件的静态库与工厂测试。示例不依赖原仓库的预编译 DLL 或 CEF。运行时需要相应架构的 MSVC 运行库及 Windows RichEdit。菜单可切换 A、B、加载 JSON 或恢复默认。链接只显示宿主收到的标识。

## 接入现有项目

Unicode 与 ANSI 工程均**默认开启**。请同步重建库和宿主，保持平台、运行库、字符集、静态或动态链接配置以及开关一致。开启时 DLL 增加导出，避免按序号绑定。升级时移除旧版扩展源码、手工注册和重复的 MD4C 编译项。全局工厂优先于 XML 回调，原来使用同名 `<Markdown>` 的自定义控件应改名或关闭内置控件。

- Visual Studio 直接编译 DuiLib/DuiLib.vcxproj。关闭时给 MSBuild 传入 `/p:DuiLibUseMarkdown=false`，宿主同时定义 `DUILIB_USE_MARKDOWN=0`。也可在宿主的工程设置之后、源文件列表之前导入 [Markdown.props](Markdown.props)，并传入相同的属性。属性表负责设置宏，库工程负责选择源文件。
- CMake 通过 `-DDUILIB_USE_MARKDOWN=OFF` 关闭。通过 `target_link_libraries` 链接 DuiLib 目标时自动传递宏。直接链接 .lib 路径时，宿主也需显式设置相同的宏。自建目标可包含 [Markdown.cmake](Markdown.cmake)，调用 `duilib_configure_markdown(my_target "${dui}")`，其中 dui 为 DuiLib 目录的绝对路径。若已扫描 Control 目录，先排除 UIMarkdown.cpp。
- 手工编译时加入 Control/UIMarkdown.cpp、Control/Markdown 下的 MarkdownParser.cpp 和 MarkdownStyle.cpp、3rd/md4c/md4c.c。把 3rd 加入包含路径，给解析器和 md4c.c 单独定义 `MD4C_USE_UTF16` 和 `md_parse=duilib_md4c_parse_utf16`。MD4C 使用 C 编译，不使用 C++ 预编译头。链接 GDI+。关闭时排除这四个源文件并将宏设为 0。发布时保留 [MD4C 许可](../../../3rd/md4c/LICENSE.md) 和 [DuiLib 许可](../../../LICENSE)。

包含 `UIlib.h` 后即可用全局工厂创建控件，见 [Sample.h](../../../Demos/MarkdownDemo/Sample.h)。在界面线程操作控件。后台可调用 `Markdown::Parse`，成功后将原始解析结果交给界面线程调用 `view->SetParsedDocument(std::move(document))`。

`MarkdownStyle` 是调用方持有的值。可以复制 `GetMarkdownStyle()` 的结果、更改 `fontFamily` 或 `codeFont`，再交给 `SetMarkdownStyle`。不要保存指向已销毁控件的样式引用。`Markdown::Document` 的 text、blocks、runs 为只读视图，后台重新解析时请使用独立的输出对象。

### 多语言与本地字体

ANSI 工程显示多语言正文也用宽字符串 `SetMarkdown`。通过 SetText 和 XML 属性传递的 TCHAR 文本受当前代码页限制。ANSI 下仅 Markdown 优先加载 Msftedit。韩文音节和基本平面符号优先使用指定的正文或代码字体。字形缺失时分别尝试 Malgun Gothic 和 Segoe UI Emoji，常见补充平面表情直接使用 Segoe UI Emoji。为避免长篇混排反复触发重排，每次最多手动设置 128 个回退区间，超过 4096 个 UTF-16 单元的文章最多设置 32 个，后续交由 RichEdit 处理。实际显示取决于系统字体和 RichEdit 版本，可能为单色，复杂组合与彩色表情无法保证。

初始化 GDI+ 后，C++ 可调用 `view->SetFontFile(L"C:\\Fonts\\Reader.ttf", L"Reader")`，参数为可信本地文件的绝对路径和文件内的真实字体家族名。支持系统能识别的 TTF、OTF、TTC，最大 64 MiB。校验成功后仅在进程内注册，各控件独立持有注册句柄。失败保留当前设置，替换、调用 `ClearFontFile()` 或析构时释放。文件字体临时覆盖正文字体，代码和回退字体独立。XML 的 `mdfontfamily` 与 JSON 的 `fontFamily` 仅引用名称。

```xml
<Window>
  <Style name="notice" value="mdpreset=&quot;A&quot; mdaccent=&quot;#1261B9&quot;" />
  <VerticalLayout>
    <Markdown name="doc" style="notice" mdpaddingx="30" mdsmooth="true" bkcolor="#FFFFFFFF" />
  </VerticalLayout>
</Window>
```

```cpp
DuiLib::CMarkdownUI* view = dynamic_cast<DuiLib::CMarkdownUI*>(manager.FindControl(_T("doc")));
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
- SetImageProvider 接受图片标识，返回共享 Gdiplus::Image。只做本地缓存查询。查询中不要同步销毁控件。回调若切换文章或替换提供器，控件会丢弃旧结果并重试一次。持续切换时保留最新文章的替代文字，等待下次刷新。未命中时显示替代文字，宿主可异步加载完成后在 UI 线程调用 RefreshImages。控件不自动访问 URL 或读取文档里指定的路径。若图片从流创建，宿主须确保底层流与图片同寿命。
- 每次刷新按图片标识精确匹配，同一标识只查询一次，包括未命中。每轮最多查询 256 个不同标识，已接收图片按标识累计最多 16,777,216 个源像素。超出预算的图片保留替代文字。预算只限制控件留存的图片，不限制宿主解码、底层流或刷新期间新旧集合的瞬时内存。跨文章缓存和解码前的大小检查由宿主负责。
- 同一 DPI 下改变宽度时，由 RichEdit 自动换行，仅更新图片段落行高。修改 DPI、正文或样式时仍会重新应用格式。
- 支持 H1–H6、段落、加粗、斜体、删除线、列表、引用、分隔线、代码、链接和按比例缩放的独占行图片。图片命中后用等长占位符保留选区索引。复制采用原生纯文本选区，不复制图片。HTML 按普通文字处理。只解码 amp、lt、gt、quot、apos、nbsp 这六个常用实体。不提供表格、语法高亮或通用网页布局。
- 输入上限为 1,048,576 个 UTF-16 单元，最多 8,192 段、32,768 个样式区间、32 层列表、链接及图片目标各 2,048 个单元。实际使用建议将过长的文章分篇，排版在 UI 线程进行。

## 平滑渲染

控件默认沿用原生绘制。示例通过 `mdsmooth="true"` 开启平滑渲染，点击“平滑渲染”菜单项可即时切换。也可在 C++ 中调用 `view->SetSmoothRendering(true)`，传入 `false` 关闭，用 `view->IsSmoothRendering()` 读取配置。开关独立于预设和 JSON 样式表，切换只触发重绘，保留换行、选区、链接坐标和滚动位置。

开启后，文字在水平、垂直两个方向各采样两次，四个像素平均后写回原尺寸。图片使用 GDI+ 高质量双三次插值。每个阅读器按刷新区域分配一张可复用的采样位图，单张最高 32 MiB。连续滚动时可省去重复分配，代价是空闲期间仍会持有位图。关闭平滑渲染、清空文档或销毁控件会释放位图。可视正文超过 2,097,152 像素或单边超过 8,192 像素、分层窗口使用透明或半透明底色、文本服务不可用或缓冲创建失败时，文字回退到原生绘制。嵌套子控件、横向滚动和滚动条修正也沿用原生路径。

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

[VS2010 完整矩阵的复现方法](../../../Demos/MarkdownDemo/README.md#vs2010-v100) 覆盖静态库、DLL、Unicode 和 ANSI。CTest 的 demo-smoke 隐藏启动真实示例，markdown 使用本地合成文档验证解析、窗口内格式、选区、鼠标消息、滚动、配置、平滑开关、局部重绘与 DPI。图片在测试工作目录下生成。SizeBaseline、SizeCore 和 SizeFull 采用同一探针，分别使用原始 RichEdit、Markdown 控件、额外引用样式文件入口。全局工厂会引用控件，比较实际体积时应在相同配置下分别开启和关闭后测量同一个库文件。

## 模块生命周期

每个 DuiLib 模块为用到的 Msftedit.dll 和 Riched20.dll 各保留一份进程期引用。并发加载的多余引用立即释放。关闭窗口时释放文本服务接口，保留模块以避免外部 OLE 接口访问已卸载代码。首次加载失败可重试。宿主如需动态卸载并反复加载整个 DuiLib 模块，请注意该引用不会随其卸载释放。
