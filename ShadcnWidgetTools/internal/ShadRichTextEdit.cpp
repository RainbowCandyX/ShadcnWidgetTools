#include "ShadRichTextEdit.h"

#include <QAbstractTextDocumentLayout>
#include <QColor>
#include <QContextMenuEvent>
#include <QFrame>
#include <QList>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFormat>
#include <QTextFragment>
#include <QTextFrame>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadStyleHelper.h"
#include "ShadTextContextMenu.h"
#include "ShadTheme.h"
#include "ShadTouchScroller.h"

namespace
{
    constexpr qreal kQuoteBarWidth = 2.0;

    struct FragmentRange
    {
        int position{0};
        int length{0};
        QTextCharFormat format;
    };

    void sanitizePastedDocument(QTextDocument* document)
    {
        QList<FragmentRange> ranges;
        for (QTextBlock block = document->begin(); block.isValid(); block = block.next())
        {
            QTextBlockFormat blockFormat = block.blockFormat();
            blockFormat.clearProperty(QTextFormat::BackgroundBrush);
            QTextCharFormat blockCharFormat = block.charFormat();
            blockCharFormat.clearProperty(QTextFormat::ForegroundBrush);
            blockCharFormat.clearProperty(QTextFormat::BackgroundBrush);
            QTextCursor blockCursor(block);
            blockCursor.setBlockFormat(blockFormat);
            blockCursor.setBlockCharFormat(blockCharFormat);
            for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it)
            {
                const QTextFragment fragment = it.fragment();
                if (fragment.isValid())
                {
                    ranges.append({fragment.position(), fragment.length(), fragment.charFormat()});
                }
            }
        }
        for (qsizetype index = ranges.size() - 1; index >= 0; --index)
        {
            const FragmentRange& range = ranges.at(index);
            QTextCursor cursor(document);
            cursor.setPosition(range.position);
            cursor.setPosition(range.position + range.length, QTextCursor::KeepAnchor);
            if (range.format.isImageFormat())
            {
                cursor.removeSelectedText();
                continue;
            }
            QTextCharFormat format = range.format;
            format.clearProperty(QTextFormat::ForegroundBrush);
            format.clearProperty(QTextFormat::BackgroundBrush);
            cursor.setCharFormat(format);
        }
    }
} // namespace

ShadRichTextEdit::ShadRichTextEdit(QWidget* parent)
    : QTextEdit(parent)
{
    setFrameShape(QFrame::NoFrame);
    viewport()->setAutoFillBackground(false);
    ShadTouchScroller::install(this);
}

ShadRichTextEdit::~ShadRichTextEdit()
{
}

void ShadRichTextEdit::paintEvent(QPaintEvent* event)
{
    {
        QPainter painter(viewport());
        painter.setOpacity(isEnabled() ? 1.0 : ShadStyleHelper::kDisabledOpacity);
        const QPointF offset(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
        const qreal barLeft = offset.x() + document()->documentMargin();
        const QColor barColor = shadTheme->getColor(ShadThemeType::Border);
        const QAbstractTextDocumentLayout* layout = document()->documentLayout();
        for (QTextBlock block = document()->begin(); block.isValid(); block = block.next())
        {
            if (block.blockFormat().intProperty(QTextFormat::BlockQuoteLevel) <= 0)
            {
                continue;
            }
            const QRectF blockRect = layout->blockBoundingRect(block).translated(offset);
            if (blockRect.bottom() < event->rect().top() || blockRect.top() > event->rect().bottom())
            {
                continue;
            }
            painter.fillRect(QRectF(barLeft, blockRect.top(), kQuoteBarWidth, blockRect.height()), barColor);
        }
    }
    QTextEdit::paintEvent(event);
}

void ShadRichTextEdit::mousePressEvent(QMouseEvent* event)
{
    const bool isLinkClick = event->button() == Qt::LeftButton && event->modifiers().testFlag(Qt::ControlModifier);
    _pressedAnchor = isLinkClick ? anchorAt(event->position().toPoint()) : QString();
    QTextEdit::mousePressEvent(event);
}

void ShadRichTextEdit::mouseReleaseEvent(QMouseEvent* event)
{
    QTextEdit::mouseReleaseEvent(event);
    const QString anchor = _pressedAnchor;
    _pressedAnchor.clear();
    if (anchor.isEmpty() || event->button() != Qt::LeftButton || !event->modifiers().testFlag(Qt::ControlModifier))
    {
        return;
    }
    if (anchorAt(event->position().toPoint()) != anchor)
    {
        return;
    }
    Q_EMIT linkActivated(QUrl(anchor));
}

void ShadRichTextEdit::contextMenuEvent(QContextMenuEvent* event)
{
    const bool isMouse = event->reason() == QContextMenuEvent::Mouse;
    ShadTextContextMenu::show(this, isMouse ? event->globalPos() : mapToGlobal(rect().center()), isMouse ? anchorAt(event->pos()) : QString());
    event->accept();
}

bool ShadRichTextEdit::canInsertFromMimeData(const QMimeData* source) const
{
    if (source == nullptr)
    {
        return false;
    }
    return source->hasHtml() || (source->hasText() && !source->text().isEmpty());
}

void ShadRichTextEdit::insertFromMimeData(const QMimeData* source)
{
    if (source == nullptr || isReadOnly())
    {
        return;
    }
    QTextCursor cursor = textCursor();
    if (source->hasHtml())
    {
        QTextDocument pasted;
        QTextCursor pastedCursor(&pasted);
        pastedCursor.insertFragment(QTextDocumentFragment::fromHtml(source->html(), document()));
        if (pasted.rootFrame()->childFrames().isEmpty())
        {
            sanitizePastedDocument(&pasted);
            cursor.insertFragment(QTextDocumentFragment(&pasted));
            ensureCursorVisible();
            return;
        }
    }
    if (source->hasText())
    {
        cursor.insertText(source->text());
        ensureCursorVisible();
    }
}
