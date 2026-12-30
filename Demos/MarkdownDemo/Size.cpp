#include "UIMarkdown.h"

/**
 * @brief 以相同静态链接设置测量 RichEdit、Markdown 和完整样式适配路径。
 *
 * @param argc 启动参数数目。
 * @param argv 可选样式文件路径。
 * @return 是否创建探针控件成功。
 */
int wmain(int argc, wchar_t** argv) {
    DuiLib::CPaintManagerUI::SetInstance(GetModuleHandle(nullptr));
#ifdef PROBE_Baseline
    std::unique_ptr<DuiLib::CRichEditUI> view(new DuiLib::CRichEditUI);
    view->SetText(argv[0]);
#else
    std::unique_ptr<DuiLib::CMarkdownUI> view(new DuiLib::CMarkdownUI);
    view->SetMarkdown(argv[0]);
#ifdef PROBE_Full
    if (argc > 1) view->LoadStyleSheet(argv[1]);
#endif
#endif
    return view->GetClass() ? 0 : 1;
}
