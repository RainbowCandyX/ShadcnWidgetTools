#include "JsonViewPage.h"

#include <QAbstractButton>
#include <QString>
#include <QWidget>

#include "ExampleI18n.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadDef.h"
#include "ShadJsonView.h"
#include "ShadLabel.h"
#include "ShadTextarea.h"

namespace
{
    constexpr int kViewHeight = 320;
    constexpr int kEditorHeight = 160;
    constexpr int kSampleExpandDepth = 2;

    const char* const kSampleJson = R"({"name":"example-app","version":"2.4.1","private":false,"license":null,"downloads":128450,"ratio":0.875,"keywords":["qt","widgets","json"],"repository":{"type":"git","url":"https://example.com/example-app.git","branches":{"default":"main","protected":["main","release"]}},"contributors":[{"name":"Alice","commits":312,"active":true},{"name":"Bob","commits":97,"active":false}],"description":"多行文字\n第二行，包含制表符\t与引号 \"quoted\""})";

    const char* const kEditorJson = "{\n  \"id\": 1,\n  \"items\": [1, 2, 3],\n  \"ok\": true\n}";

    ShadButton* createOutlineButton(QWidget* parent)
    {
        ShadButton* button = new ShadButton(parent);
        button->setVariant(ShadButtonType::Outline);
        return button;
    }
} // namespace

JsonViewPage::JsonViewPage(QWidget* parent)
    : ExampleBasePage([] { return tr("JSON 查看器"); }, [] { return tr("ShadJsonView：树形显示 JSON，可展开折叠、按类型着色，右键复制值或路径。"); }, parent)
{
    ShadCard* basicCard = addSection([] { return tr("基础用法"); }, [] { return tr("setJson 载入内容；点击箭头或双击行展开折叠，方向键移动当前项，折叠时显示子项数"); });
    ShadJsonView* basicView = new ShadJsonView(this);
    basicView->setFixedHeight(kViewHeight);
    basicView->setInitialExpandDepth(kSampleExpandDepth);
    basicView->setJson(QString::fromUtf8(kSampleJson));
    ShadButton* expandAllButton = createOutlineButton(this);
    ExampleI18n::bind(expandAllButton, [expandAllButton]() { expandAllButton->setText(tr("展开全部")); });
    connect(expandAllButton, &QAbstractButton::clicked, basicView, &ShadJsonView::expandAll);
    ShadButton* collapseAllButton = createOutlineButton(this);
    ExampleI18n::bind(collapseAllButton, [collapseAllButton]() { collapseAllButton->setText(tr("折叠全部")); });
    connect(collapseAllButton, &QAbstractButton::clicked, basicView, &ShadJsonView::collapseAll);
    ShadButton* depthButton = createOutlineButton(this);
    ExampleI18n::bind(depthButton, [depthButton]() { depthButton->setText(tr("展开到第 %1 层").arg(kSampleExpandDepth)); });
    connect(depthButton, &QAbstractButton::clicked, basicView, [basicView]() { basicView->expandToDepth(kSampleExpandDepth); });
    ShadLabel* pathLabel = new ShadLabel(this);
    pathLabel->setColorRole(ShadThemeType::MutedForeground);
    const auto updatePathLabel = [basicView, pathLabel]()
    {
        const QString path = basicView->getCurrentPath();
        pathLabel->setText(path.isEmpty() ? tr("未选中") : tr("当前路径：%1").arg(path));
    };
    ExampleI18n::bind(pathLabel, updatePathLabel);
    connect(basicView, &ShadJsonView::currentPathChanged, pathLabel, updatePathLabel);
    addRow(basicCard, {expandAllButton, collapseAllButton, depthButton});
    addStretchItem(basicCard, basicView);
    addItem(basicCard, pathLabel);

    ShadCard* parseCard = addSection([] { return tr("解析输入"); }, [] { return tr("setJson 解析失败时返回 false 并发出 parseFailed，原内容保持不变"); });
    ShadTextarea* editor = new ShadTextarea(this);
    editor->setFixedHeight(kEditorHeight);
    editor->setPlainText(QString::fromUtf8(kEditorJson));
    ShadJsonView* parseView = new ShadJsonView(this);
    parseView->setFixedHeight(kViewHeight);
    parseView->setInitialExpandDepth(-1);
    ExampleI18n::bind(parseView, [parseView]() { parseView->setPlaceholderText(tr("暂无内容")); });
    ShadLabel* statusLabel = new ShadLabel(this);
    ShadButton* parseButton = new ShadButton(this);
    ExampleI18n::bind(parseButton, [parseButton]() { parseButton->setText(tr("解析")); });
    connect(parseView, &ShadJsonView::parseFailed, statusLabel, [statusLabel](const QString& message, int offset)
    {
        statusLabel->setColorRole(ShadThemeType::Destructive);
        statusLabel->setText(tr("解析失败（位置 %1）：%2").arg(offset).arg(message));
    });
    connect(parseButton, &QAbstractButton::clicked, parseView, [editor, parseView, statusLabel]()
    {
        if (parseView->setJson(editor->toPlainText()))
        {
            statusLabel->setColorRole(ShadThemeType::MutedForeground);
            statusLabel->setText(tr("解析成功"));
        }
    });
    addStretchItem(parseCard, editor);
    addRow(parseCard, {parseButton, statusLabel});
    addStretchItem(parseCard, parseView);
}

JsonViewPage::~JsonViewPage()
{
}
