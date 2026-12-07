#include "RichTextEditorPage.h"

#include <QAbstractButton>
#include <QString>
#include <QUrl>
#include <QWidget>

#include <memory>

#include "ExampleI18n.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadCodeBlock.h"
#include "ShadDef.h"
#include "ShadLabel.h"
#include "ShadRichTextEditor.h"
#include "ShadSwitch.h"

namespace
{
    constexpr int kEditorHeight = 280;
    constexpr int kOutputHeight = 240;

    ShadRichTextEditor* createEditor(QWidget* parent)
    {
        ShadRichTextEditor* editor = new ShadRichTextEditor(parent);
        editor->setFixedHeight(kEditorHeight);
        return editor;
    }

    ShadButton* createOutlineButton(QWidget* parent)
    {
        ShadButton* button = new ShadButton(parent);
        button->setVariant(ShadButtonType::Outline);
        return button;
    }

    QString basicHtml()
    {
        return QStringLiteral("<h2>%1</h2><p>%2</p><ul><li>%3</li><li>%4</li></ul><p>%5</p>").arg(RichTextEditorPage::tr("欢迎使用富文本编辑器"), RichTextEditorPage::tr("选中文字后用工具栏设置格式，例如<b>粗体</b>、<i>斜体</i>、<u>下划线</u>与<s>删除线</s>。"), RichTextEditorPage::tr("段落样式支持正文与三级标题"), RichTextEditorPage::tr("支持无序列表、有序列表、引用与对齐"), RichTextEditorPage::tr("按住 Ctrl（macOS 为 Cmd）点击链接：<a href=\"https://ui.shadcn.com\">shadcn/ui</a>"));
    }

    QString markdownSample()
    {
        return RichTextEditorPage::tr("## Markdown 示例\n\n这段内容由 **setMarkdown** 载入，支持 *斜体*、~~删除线~~ 与 [链接](https://commonmark.org)。\n\n> 引用段落显示为弱化文字\n\n1. 第一项\n2. 第二项\n\n- 无序列表项\n- 另一项\n");
    }
} // namespace

RichTextEditorPage::RichTextEditorPage(QWidget* parent)
    : ExampleBasePage([] { return tr("富文本编辑器"); }, [] { return tr("ShadRichTextEditor：带格式工具栏的富文本编辑器，支持标题、列表、引用、对齐与链接，可导入导出 HTML 与 Markdown。"); }, parent)
{
    ShadCard* basicCard = addSection([] { return tr("基础用法"); }, [] { return tr("工具栏提供撤销重做、段落样式、文字格式、列表、引用、对齐、链接与清除格式，开关按钮随光标处的格式同步"); });
    ShadRichTextEditor* basicEditor = createEditor(this);
    basicEditor->setHtml(basicHtml());
    ExampleI18n::bind(basicEditor, [basicEditor]() { basicEditor->setPlaceholderText(tr("输入内容")); });
    ShadLabel* linkLabel = new ShadLabel(this);
    linkLabel->setColorRole(ShadThemeType::MutedForeground);
    const std::shared_ptr<QUrl> activatedUrl = std::make_shared<QUrl>();
    const auto updateLinkLabel = [linkLabel, activatedUrl]() { linkLabel->setText(activatedUrl->isEmpty() ? tr("尚未点击链接") : tr("linkActivated：%1").arg(activatedUrl->toString())); };
    ExampleI18n::bind(linkLabel, updateLinkLabel);
    connect(basicEditor, &ShadRichTextEditor::linkActivated, linkLabel, [activatedUrl, updateLinkLabel](const QUrl& url)
    {
        *activatedUrl = url;
        updateLinkLabel();
    });
    addStretchItem(basicCard, basicEditor);
    addItem(basicCard, linkLabel);

    ShadCard* exportCard = addSection([] { return tr("导入导出"); }, [] { return tr("toHtml 与 toMarkdown 导出当前内容，setMarkdown 载入 Markdown"); });
    ShadRichTextEditor* exportEditor = createEditor(this);
    ExampleI18n::bind(exportEditor, [exportEditor]() { exportEditor->setPlaceholderText(tr("输入内容后导出，或载入 Markdown 示例")); });
    ShadButton* htmlButton = createOutlineButton(this);
    ExampleI18n::bind(htmlButton, [htmlButton]() { htmlButton->setText(tr("导出 HTML")); });
    ShadButton* markdownButton = createOutlineButton(this);
    ExampleI18n::bind(markdownButton, [markdownButton]() { markdownButton->setText(tr("导出 Markdown")); });
    ShadButton* loadButton = createOutlineButton(this);
    ExampleI18n::bind(loadButton, [loadButton]() { loadButton->setText(tr("载入 Markdown 示例")); });
    ShadCodeBlock* outputBlock = new ShadCodeBlock(this);
    outputBlock->setWordWrap(true);
    outputBlock->setMaximumContentHeight(kOutputHeight);
    outputBlock->setCopyButtonVisible(true);
    outputBlock->hide();
    connect(htmlButton, &QAbstractButton::clicked, outputBlock, [exportEditor, outputBlock]()
    {
        outputBlock->setTitle(QStringLiteral("HTML"));
        outputBlock->setCode(exportEditor->toHtml());
        outputBlock->show();
    });
    connect(markdownButton, &QAbstractButton::clicked, outputBlock, [exportEditor, outputBlock]()
    {
        outputBlock->setTitle(QStringLiteral("Markdown"));
        outputBlock->setCode(exportEditor->toMarkdown());
        outputBlock->show();
    });
    connect(loadButton, &QAbstractButton::clicked, exportEditor, [exportEditor]() { exportEditor->setMarkdown(markdownSample()); });
    addStretchItem(exportCard, exportEditor);
    addRow(exportCard, {htmlButton, markdownButton, loadButton});
    addStretchItem(exportCard, outputBlock);

    ShadCard* stateCard = addSection([] { return tr("只读与隐藏工具栏"); }, [] { return tr("setReadOnly(true) 时工具栏禁用，内容只能选择与复制；setToolbarVisible(false) 隐藏工具栏"); });
    ShadRichTextEditor* stateEditor = createEditor(this);
    stateEditor->setHtml(QStringLiteral("<h3>%1</h3><p>%2</p>").arg(tr("只读与工具栏"), tr("切换下方的开关，查看只读状态与隐藏工具栏后的外观。")));
    ShadSwitch* readOnlySwitch = new ShadSwitch(this);
    ExampleI18n::bind(readOnlySwitch, [readOnlySwitch]() { readOnlySwitch->setText(tr("只读")); });
    connect(readOnlySwitch, &ShadSwitch::toggled, stateEditor, &ShadRichTextEditor::setReadOnly);
    ShadSwitch* toolbarSwitch = new ShadSwitch(this);
    toolbarSwitch->setChecked(true);
    ExampleI18n::bind(toolbarSwitch, [toolbarSwitch]() { toolbarSwitch->setText(tr("显示工具栏")); });
    connect(toolbarSwitch, &ShadSwitch::toggled, stateEditor, &ShadRichTextEditor::setToolbarVisible);
    addStretchItem(stateCard, stateEditor);
    addRow(stateCard, {readOnlySwitch, toolbarSwitch});
}

RichTextEditorPage::~RichTextEditorPage()
{
}
