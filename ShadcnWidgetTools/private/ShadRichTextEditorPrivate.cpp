#include "ShadRichTextEditorPrivate.h"

#include <QAction>
#include <QColor>
#include <QFont>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QPainter>
#include <QPalette>
#include <QPointer>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFormat>
#include <QTextFragment>
#include <QTextList>
#include <QTextListFormat>
#include <QUrl>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <initializer_list>

#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadIconType.h"
#include "ShadInputDialog.h"
#include "ShadRichTextEdit.h"
#include "ShadRichTextEditor.h"
#include "ShadRichTextHighlighter.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadToolbar.h"

namespace
{
    constexpr int kHeadingSizeAdjustmentBase = 4;

    struct FragmentRange
    {
        int position{0};
        int length{0};
        QTextCharFormat format;
    };

    bool isBulletStyle(QTextListFormat::Style style)
    {
        return style == QTextListFormat::ListDisc || style == QTextListFormat::ListCircle || style == QTextListFormat::ListSquare;
    }

    QTextCharFormat headingCharFormat(int level)
    {
        QTextCharFormat format;
        format.setFontWeight(level > 0 ? QFont::Bold : QFont::Normal);
        format.setProperty(QTextFormat::FontSizeAdjustment, level > 0 ? kHeadingSizeAdjustmentBase - level : 0);
        return format;
    }

    void mergeWholeBlockCharFormat(const QTextBlock& block, const QTextCharFormat& format)
    {
        QTextCursor cursor(block);
        cursor.mergeBlockCharFormat(format);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        cursor.mergeCharFormat(format);
    }
} // namespace

ShadRichTextEditorPrivate::ShadRichTextEditorPrivate()
{
}

ShadRichTextEditorPrivate::~ShadRichTextEditorPrivate()
{
}

void ShadRichTextEditorPrivate::setupToolbar()
{
    Q_Q(ShadRichTextEditor);
    const auto addShortcut = [q](QAction* action, QKeySequence::StandardKey key)
    {
        action->setShortcuts(key);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        q->addAction(action);
    };
    const auto addToggle = [this](ShadIconType::IconName icon)
    {
        QAction* action = _toolbar->addAction(icon, QString());
        action->setCheckable(true);
        return action;
    };

    _undoAction = _toolbar->addAction(ShadIconType::Undo2, QString());
    _redoAction = _toolbar->addAction(ShadIconType::Redo2, QString());
    addShortcut(_undoAction, QKeySequence::Undo);
    addShortcut(_redoAction, QKeySequence::Redo);
    _toolbar->addSeparator();

    _headingMenu = _toolbar->addMenu(ShadIconType::None, QString());
    const ShadIconType::IconName headingIcons[kMaxHeadingLevel + 1] = {ShadIconType::Pilcrow, ShadIconType::Heading1, ShadIconType::Heading2, ShadIconType::Heading3};
    for (int level = 0; level <= kMaxHeadingLevel; ++level)
    {
        QAction* action = _headingMenu->addItem(QString(), headingIcons[level]);
        QObject::connect(action, &QAction::triggered, q, [q, level]() { q->setHeadingLevel(level); });
        _headingActions.append(action);
    }
    _toolbar->addSeparator();

    _boldAction = addToggle(ShadIconType::Bold);
    _italicAction = addToggle(ShadIconType::Italic);
    _underlineAction = addToggle(ShadIconType::Underline);
    _strikeOutAction = addToggle(ShadIconType::Strikethrough);
    addShortcut(_boldAction, QKeySequence::Bold);
    addShortcut(_italicAction, QKeySequence::Italic);
    addShortcut(_underlineAction, QKeySequence::Underline);
    _toolbar->addSeparator();

    _bulletListAction = addToggle(ShadIconType::List);
    _orderedListAction = addToggle(ShadIconType::ListOrdered);
    _blockQuoteAction = addToggle(ShadIconType::TextQuote);
    _toolbar->addSeparator();

    _alignLeftAction = addToggle(ShadIconType::AlignLeft);
    _alignCenterAction = addToggle(ShadIconType::AlignCenter);
    _alignRightAction = addToggle(ShadIconType::AlignRight);
    _toolbar->addSeparator();

    _linkAction = _toolbar->addAction(ShadIconType::Link, QString());
    _toolbar->addSeparator();

    _clearFormatAction = _toolbar->addAction(ShadIconType::RemoveFormatting, QString());

    QObject::connect(_undoAction, &QAction::triggered, q, &ShadRichTextEditor::undo);
    QObject::connect(_redoAction, &QAction::triggered, q, &ShadRichTextEditor::redo);
    QObject::connect(_boldAction, &QAction::triggered, q, &ShadRichTextEditor::setBold);
    QObject::connect(_italicAction, &QAction::triggered, q, &ShadRichTextEditor::setItalic);
    QObject::connect(_underlineAction, &QAction::triggered, q, &ShadRichTextEditor::setUnderline);
    QObject::connect(_strikeOutAction, &QAction::triggered, q, &ShadRichTextEditor::setStrikeOut);
    QObject::connect(_bulletListAction, &QAction::triggered, q, &ShadRichTextEditor::setBulletList);
    QObject::connect(_orderedListAction, &QAction::triggered, q, &ShadRichTextEditor::setOrderedList);
    QObject::connect(_blockQuoteAction, &QAction::triggered, q, &ShadRichTextEditor::setBlockQuote);
    QObject::connect(_alignLeftAction, &QAction::triggered, q, [q]() { q->setTextAlignment(Qt::AlignLeft); });
    QObject::connect(_alignCenterAction, &QAction::triggered, q, [q]() { q->setTextAlignment(Qt::AlignHCenter); });
    QObject::connect(_alignRightAction, &QAction::triggered, q, [q]() { q->setTextAlignment(Qt::AlignRight); });
    QObject::connect(_linkAction, &QAction::triggered, q, [this]() { editLink(); });
    QObject::connect(_clearFormatAction, &QAction::triggered, q, &ShadRichTextEditor::clearFormat);
}

void ShadRichTextEditorPrivate::retranslate()
{
    _undoAction->setText(ShadRichTextEditor::tr("撤销"));
    _redoAction->setText(ShadRichTextEditor::tr("重做"));
    _boldAction->setText(ShadRichTextEditor::tr("粗体"));
    _italicAction->setText(ShadRichTextEditor::tr("斜体"));
    _underlineAction->setText(ShadRichTextEditor::tr("下划线"));
    _strikeOutAction->setText(ShadRichTextEditor::tr("删除线"));
    _bulletListAction->setText(ShadRichTextEditor::tr("无序列表"));
    _orderedListAction->setText(ShadRichTextEditor::tr("有序列表"));
    _blockQuoteAction->setText(ShadRichTextEditor::tr("引用"));
    _alignLeftAction->setText(ShadRichTextEditor::tr("左对齐"));
    _alignCenterAction->setText(ShadRichTextEditor::tr("居中"));
    _alignRightAction->setText(ShadRichTextEditor::tr("右对齐"));
    _linkAction->setText(ShadRichTextEditor::tr("链接"));
    _clearFormatAction->setText(ShadRichTextEditor::tr("清除格式"));
    for (int level = 0; level < _headingActions.size(); ++level)
    {
        _headingActions.at(level)->setText(headingText(level));
    }
    syncFormatActions();
}

void ShadRichTextEditorPrivate::applyThemeColors()
{
    Q_Q(ShadRichTextEditor);
    using ShadStyleHelper::kDisabledOpacity;
    using ShadStyleHelper::withAlpha;
    const QColor transparent(0, 0, 0, 0);
    const QColor foreground = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor placeholder = shadTheme->getColor(ShadThemeType::MutedForeground);
    const QColor selection = shadTheme->getColor(ShadThemeType::Primary);
    const QColor selectionText = shadTheme->getColor(ShadThemeType::PrimaryForeground);

    QPalette palette = _edit->palette();
    for (QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
    {
        const qreal alpha = group == QPalette::Disabled ? kDisabledOpacity : 1.0;
        palette.setColor(group, QPalette::Base, transparent);
        palette.setColor(group, QPalette::Window, transparent);
        palette.setColor(group, QPalette::Text, withAlpha(foreground, alpha));
        palette.setColor(group, QPalette::PlaceholderText, withAlpha(placeholder, alpha));
        palette.setColor(group, QPalette::Highlight, selection);
        palette.setColor(group, QPalette::HighlightedText, selectionText);
    }
    _edit->setPalette(palette);

    _highlighter->setColorOpacity(q->isEnabled() ? 1.0 : kDisabledOpacity);
    _isRestyling = true;
    _highlighter->rehighlight();
    _isRestyling = false;
    _edit->viewport()->update();
    q->update();
}

void ShadRichTextEditorPrivate::paintFrame()
{
    Q_Q(ShadRichTextEditor);
    using namespace ShadStyleHelper;
    const QRectF bodyRect = insetRect(q->rect(), kFocusRingWidth);
    const qreal radius = shadTheme->getRadius(ShadThemeType::Medium);
    const bool isFocused = _edit->hasFocus();
    QPainter painter(q);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setOpacity(q->isEnabled() ? 1.0 : kDisabledOpacity);
    drawShadowXs(&painter, bodyRect, radius);
    if (shadTheme->isDark())
    {
        fillRoundedRect(&painter, bodyRect, radius, withAlpha(shadTheme->getColor(ShadThemeType::Input), 0.3));
    }
    strokeRoundedRect(&painter, bodyRect, radius, shadTheme->getColor(isFocused ? ShadThemeType::Ring : ShadThemeType::Input));
    if (_isToolbarVisible)
    {
        painter.fillRect(QRect(kFrameInset, _toolbar->geometry().bottom() + 1, q->width() - 2 * kFrameInset, kSeparatorWidth), shadTheme->getColor(ShadThemeType::Border));
    }
    if (isFocused)
    {
        drawFocusRing(&painter, bodyRect, radius, focusRingColor(false));
    }
}

void ShadRichTextEditorPrivate::syncFormatActions()
{
    const QTextCharFormat format = _edit->currentCharFormat();
    const QTextCursor cursor = _edit->textCursor();
    const QTextBlockFormat blockFormat = cursor.blockFormat();
    _boldAction->setChecked(format.fontWeight() >= QFont::DemiBold);
    _italicAction->setChecked(format.fontItalic());
    _underlineAction->setChecked(format.fontUnderline());
    _strikeOutAction->setChecked(format.fontStrikeOut());

    const QTextList* list = cursor.currentList();
    const bool isBulletList = list != nullptr && isBulletStyle(list->format().style());
    _bulletListAction->setChecked(isBulletList);
    _orderedListAction->setChecked(list != nullptr && !isBulletList);
    _blockQuoteAction->setChecked(blockFormat.intProperty(QTextFormat::BlockQuoteLevel) > 0);

    const Qt::Alignment alignment = _edit->alignment() & Qt::AlignHorizontal_Mask;
    const bool isCenter = alignment.testFlag(Qt::AlignHCenter);
    const bool isRight = alignment.testFlag(Qt::AlignRight);
    _alignLeftAction->setChecked(!isCenter && !isRight && !alignment.testFlag(Qt::AlignJustify));
    _alignCenterAction->setChecked(isCenter);
    _alignRightAction->setChecked(isRight);

    _toolbar->setMenuTitle(_headingMenu, headingText(qBound(0, blockFormat.headingLevel(), kMaxHeadingLevel)));
}

void ShadRichTextEditorPrivate::updateActionStates()
{
    const bool isEditable = !_edit->isReadOnly();
    _toolbar->setEnabled(isEditable);
    for (QAction* action : {_boldAction, _italicAction, _underlineAction, _strikeOutAction, _bulletListAction, _orderedListAction, _blockQuoteAction, _alignLeftAction, _alignCenterAction, _alignRightAction, _linkAction, _clearFormatAction})
    {
        action->setEnabled(isEditable);
    }
    _undoAction->setEnabled(isEditable && _edit->document()->isUndoAvailable());
    _redoAction->setEnabled(isEditable && _edit->document()->isRedoAvailable());
}

QList<QTextBlock> ShadRichTextEditorPrivate::selectedBlocks(const QTextCursor& cursor) const
{
    QList<QTextBlock> blocks;
    const QTextDocument* document = cursor.document();
    const QTextBlock lastBlock = document->findBlock(cursor.selectionEnd());
    for (QTextBlock block = document->findBlock(cursor.selectionStart()); block.isValid(); block = block.next())
    {
        blocks.append(block);
        if (block == lastBlock)
        {
            break;
        }
    }
    return blocks;
}

QTextCursor ShadRichTextEditorPrivate::linkCursor(const QTextCursor& cursor) const
{
    const QTextCharFormat format = cursor.charFormat();
    const QString href = format.anchorHref();
    if (!format.isAnchor() || href.isEmpty())
    {
        return QTextCursor();
    }
    const int position = cursor.position();
    const QTextBlock block = cursor.block();
    int runStart = -1;
    int runEnd = -1;
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it)
    {
        const QTextFragment fragment = it.fragment();
        if (!fragment.isValid())
        {
            continue;
        }
        const QTextCharFormat fragmentFormat = fragment.charFormat();
        if (fragmentFormat.isAnchor() && fragmentFormat.anchorHref() == href)
        {
            if (runStart < 0)
            {
                runStart = fragment.position();
            }
            runEnd = fragment.position() + fragment.length();
            continue;
        }
        if (runStart >= 0 && runStart <= position && position <= runEnd)
        {
            break;
        }
        runStart = -1;
        runEnd = -1;
    }
    if (runStart < 0 || position < runStart || position > runEnd)
    {
        return QTextCursor();
    }
    QTextCursor result(cursor.document());
    result.setPosition(runStart);
    result.setPosition(runEnd, QTextCursor::KeepAnchor);
    return result;
}

QString ShadRichTextEditorPrivate::headingText(int level) const
{
    if (level <= 0)
    {
        return ShadRichTextEditor::tr("正文");
    }
    return ShadRichTextEditor::tr("标题 %1").arg(level);
}

void ShadRichTextEditorPrivate::applyHeading(int level)
{
    const int boundedLevel = qBound(0, level, kMaxHeadingLevel);
    const QTextCharFormat charFormat = headingCharFormat(boundedLevel);
    QTextCursor cursor = _edit->textCursor();
    const QList<QTextBlock> blocks = selectedBlocks(cursor);
    cursor.beginEditBlock();
    for (const QTextBlock& block : blocks)
    {
        QTextBlockFormat blockFormat = block.blockFormat();
        if (boundedLevel > 0)
        {
            blockFormat.setHeadingLevel(boundedLevel);
        }
        else
        {
            blockFormat.clearProperty(QTextFormat::HeadingLevel);
        }
        QTextCursor blockCursor(block);
        blockCursor.setBlockFormat(blockFormat);
        mergeWholeBlockCharFormat(block, charFormat);
    }
    cursor.endEditBlock();
    if (!cursor.hasSelection())
    {
        _edit->mergeCurrentCharFormat(charFormat);
    }
}

void ShadRichTextEditorPrivate::applyList(QTextListFormat::Style style, bool enabled)
{
    QTextCursor cursor = _edit->textCursor();
    QTextList* list = cursor.currentList();
    cursor.beginEditBlock();
    if (!enabled)
    {
        if (list != nullptr && isBulletStyle(list->format().style()) == isBulletStyle(style))
        {
            for (const QTextBlock& block : selectedBlocks(cursor))
            {
                if (block.textList() == nullptr)
                {
                    continue;
                }
                QTextBlockFormat blockFormat = block.blockFormat();
                blockFormat.clearProperty(QTextFormat::ObjectIndex);
                QTextCursor blockCursor(block);
                blockCursor.setBlockFormat(blockFormat);
            }
        }
    }
    else if (list != nullptr)
    {
        QTextListFormat listFormat = list->format();
        listFormat.setStyle(style);
        list->setFormat(listFormat);
    }
    else
    {
        cursor.createList(style);
    }
    cursor.endEditBlock();
}

void ShadRichTextEditorPrivate::applyBlockQuote(bool enabled)
{
    QTextCursor cursor = _edit->textCursor();
    const QList<QTextBlock> blocks = selectedBlocks(cursor);
    cursor.beginEditBlock();
    for (const QTextBlock& block : blocks)
    {
        QTextBlockFormat blockFormat = block.blockFormat();
        if (enabled)
        {
            blockFormat.setProperty(QTextFormat::BlockQuoteLevel, 1);
            blockFormat.setLeftMargin(kQuoteIndent);
        }
        else
        {
            blockFormat.clearProperty(QTextFormat::BlockQuoteLevel);
            blockFormat.clearProperty(QTextFormat::BlockLeftMargin);
        }
        QTextCursor blockCursor(block);
        blockCursor.setBlockFormat(blockFormat);
    }
    cursor.endEditBlock();
}

void ShadRichTextEditorPrivate::applyLink(const QUrl& url)
{
    QTextCursor cursor = _edit->textCursor();
    if (!cursor.hasSelection())
    {
        const QTextCursor existingLink = linkCursor(cursor);
        if (!existingLink.isNull())
        {
            cursor = existingLink;
        }
    }
    if (url.isEmpty())
    {
        if (cursor.hasSelection())
        {
            removeLink(cursor);
        }
        return;
    }
    const QString href = url.toString();
    if (cursor.hasSelection())
    {
        QTextCharFormat linkFormat;
        linkFormat.setAnchor(true);
        linkFormat.setAnchorHref(href);
        cursor.mergeCharFormat(linkFormat);
        return;
    }
    QTextCharFormat linkFormat = _edit->currentCharFormat();
    linkFormat.setAnchor(true);
    linkFormat.setAnchorHref(href);
    cursor.insertText(href, linkFormat);
    _edit->setTextCursor(cursor);
    QTextCharFormat plainFormat = linkFormat;
    plainFormat.clearProperty(QTextFormat::IsAnchor);
    plainFormat.clearProperty(QTextFormat::AnchorHref);
    _edit->setCurrentCharFormat(plainFormat);
}

void ShadRichTextEditorPrivate::removeLink(const QTextCursor& cursor)
{
    QTextDocument* document = _edit->document();
    const int start = cursor.selectionStart();
    const int end = cursor.selectionEnd();
    QList<FragmentRange> ranges;
    for (QTextBlock block = document->findBlock(start); block.isValid() && block.position() < end; block = block.next())
    {
        for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it)
        {
            const QTextFragment fragment = it.fragment();
            if (!fragment.isValid() || !fragment.charFormat().isAnchor())
            {
                continue;
            }
            const int from = qMax(start, fragment.position());
            const int to = qMin(end, fragment.position() + fragment.length());
            if (from < to)
            {
                ranges.append({from, to - from, fragment.charFormat()});
            }
        }
    }
    QTextCursor editCursor(document);
    editCursor.beginEditBlock();
    for (const FragmentRange& range : ranges)
    {
        QTextCursor rangeCursor(document);
        rangeCursor.setPosition(range.position);
        rangeCursor.setPosition(range.position + range.length, QTextCursor::KeepAnchor);
        QTextCharFormat format = range.format;
        format.clearProperty(QTextFormat::IsAnchor);
        format.clearProperty(QTextFormat::AnchorHref);
        format.clearProperty(QTextFormat::ForegroundBrush);
        format.clearProperty(QTextFormat::TextUnderlineStyle);
        rangeCursor.setCharFormat(format);
    }
    editCursor.endEditBlock();
}

void ShadRichTextEditorPrivate::applyClearFormat()
{
    const QTextCharFormat bodyFormat = headingCharFormat(0);
    QTextCursor cursor = _edit->textCursor();
    const QList<QTextBlock> blocks = selectedBlocks(cursor);
    cursor.beginEditBlock();
    for (const QTextBlock& block : blocks)
    {
        QTextBlockFormat blockFormat = block.blockFormat();
        const bool isHeading = blockFormat.headingLevel() > 0;
        blockFormat.clearProperty(QTextFormat::HeadingLevel);
        blockFormat.clearProperty(QTextFormat::ObjectIndex);
        blockFormat.clearProperty(QTextFormat::BlockQuoteLevel);
        blockFormat.clearProperty(QTextFormat::BlockLeftMargin);
        QTextCursor blockCursor(block);
        blockCursor.setBlockFormat(blockFormat);
        if (isHeading)
        {
            mergeWholeBlockCharFormat(block, bodyFormat);
        }
    }
    if (cursor.hasSelection())
    {
        cursor.setCharFormat(QTextCharFormat());
    }
    cursor.endEditBlock();
    if (!cursor.hasSelection())
    {
        _edit->setCurrentCharFormat(QTextCharFormat());
    }
}

void ShadRichTextEditorPrivate::editLink()
{
    Q_Q(ShadRichTextEditor);
    QTextCursor cursor = _edit->textCursor();
    if (!cursor.hasSelection())
    {
        const QTextCursor existingLink = linkCursor(cursor);
        if (!existingLink.isNull())
        {
            cursor = existingLink;
            _edit->setTextCursor(cursor);
        }
    }
    const QTextCharFormat format = cursor.charFormat();
    const QString currentHref = format.isAnchor() ? format.anchorHref() : QString();
    const QPointer<ShadRichTextEditor> guard(q);
    bool isAccepted = false;
    const QString text = ShadInputDialog::getText(q, ShadRichTextEditor::tr("编辑链接"), ShadRichTextEditor::tr("输入链接地址，留空则移除链接。"), ShadRichTextEditor::tr("链接地址"), currentHref, &isAccepted);
    if (guard.isNull() || !isAccepted)
    {
        return;
    }
    _edit->setTextCursor(cursor);
    const QString trimmed = text.trimmed();
    q->setLink(trimmed.isEmpty() ? QUrl() : QUrl::fromUserInput(trimmed));
    _edit->setFocus();
}
