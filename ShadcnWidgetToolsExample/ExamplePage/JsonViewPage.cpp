#include "JsonViewPage.h"

#include <QAbstractButton>
#include <QString>
#include <QWidget>

#include <memory>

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

    const char* const kEditableJson = R"({"title":"待办清单","done":false,"count":2,"tags":["work","home"],"owner":{"name":"Alice","email":null}})";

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
    ShadCard* basicCard = addSection([] { return tr("基础用法"); }, [] { return tr("setJson 载入内容；点击箭头或双击行展开折叠，方向键移动当前项，折叠时显示子项数；右上角按钮复制原文"); });
    ShadJsonView* basicView = new ShadJsonView(this);
    basicView->setFixedHeight(kViewHeight);
    basicView->setCopyButtonVisible(true);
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

    ShadCard* editCard = addSection([] { return tr("编辑"); }, [] { return tr("setReadOnly(false) 后可编辑：双击值或键名编辑，右键添加和删除，Ctrl+Z 撤销"); });
    ShadJsonView* editView = new ShadJsonView(this);
    editView->setFixedHeight(kViewHeight);
    editView->setInitialExpandDepth(-1);
    editView->setReadOnly(false);
    editView->setJson(QString::fromUtf8(kEditableJson));
    ShadButton* undoButton = createOutlineButton(this);
    ExampleI18n::bind(undoButton, [undoButton]() { undoButton->setText(tr("撤销")); });
    connect(undoButton, &QAbstractButton::clicked, editView, &ShadJsonView::undo);
    ShadButton* redoButton = createOutlineButton(this);
    ExampleI18n::bind(redoButton, [redoButton]() { redoButton->setText(tr("重做")); });
    connect(redoButton, &QAbstractButton::clicked, editView, &ShadJsonView::redo);
    ShadLabel* editedLabel = new ShadLabel(this);
    editedLabel->setColorRole(ShadThemeType::MutedForeground);
    const std::shared_ptr<QString> editedPath = std::make_shared<QString>();
    const auto updateEditedLabel = [editedLabel, editedPath]()
    {
        editedLabel->setText(editedPath->isEmpty() ? tr("尚未编辑") : tr("最近编辑：%1").arg(*editedPath));
    };
    ExampleI18n::bind(editedLabel, updateEditedLabel);
    const auto updateHistoryButtons = [editView, undoButton, redoButton]()
    {
        undoButton->setEnabled(editView->canUndo());
        redoButton->setEnabled(editView->canRedo());
    };
    updateHistoryButtons();
    connect(editView, &ShadJsonView::valueEdited, editedLabel, [editedPath, updateEditedLabel, updateHistoryButtons](const QString& path)
    {
        *editedPath = path;
        updateEditedLabel();
        updateHistoryButtons();
    });
    addRow(editCard, {undoButton, redoButton});
    addStretchItem(editCard, editView);
    addItem(editCard, editedLabel);
}

JsonViewPage::~JsonViewPage()
{
}
