#include "ShadCodeEditorGutter.h"

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadCodeEditor.h"
#include "ShadCodeEditorPrivate.h"
#include "ShadIcon.h"
#include "ShadIconType.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

ShadCodeEditorGutter::ShadCodeEditorGutter(ShadCodeEditor* editor)
    : QWidget(editor), _editor(editor)
{
    setLayoutDirection(Qt::LeftToRight);
    setMouseTracking(true);
}

ShadCodeEditorGutter::~ShadCodeEditorGutter()
{
}

int ShadCodeEditorGutter::gutterWidth() const
{
    const int margin = qRound(_editor->document()->documentMargin());
    if (!_editor->isLineNumbersVisible())
    {
        return trailingWidth() - margin;
    }
    const int lastNumber = qMax(1, _editor->blockCount());
    const int numberWidth = ShadStyleHelper::textWidth(_editor->font(), QString::number(lastNumber));
    return ShadCodeEditorPrivate::kPaddingX + qMax(kLineNumberMinWidth, numberWidth) + trailingWidth() - margin;
}

int ShadCodeEditorGutter::trailingWidth() const
{
    return _editor->isCodeFoldingEnabled() ? kFoldAreaWidth : kLineNumberGap;
}

QTextBlock ShadCodeEditorGutter::foldBlockAt(const QPoint& position) const
{
    const int margin = qRound(_editor->document()->documentMargin());
    if (!_editor->isCodeFoldingEnabled() || position.x() < width() - (kFoldAreaWidth - margin))
    {
        return QTextBlock();
    }
    QTextBlock block = _editor->firstVisibleBlock();
    qreal top = _editor->blockBoundingGeometry(block).translated(_editor->contentOffset()).top();
    while (block.isValid() && top <= position.y())
    {
        const qreal height = _editor->blockBoundingRect(block).height();
        if (block.isVisible() && position.y() < top + qMin(height, qreal(_editor->d_func()->lineHeight())))
        {
            int firstLine = 0;
            int lastLine = 0;
            return _editor->d_func()->foldRange(block, &firstLine, &lastLine) ? block : QTextBlock();
        }
        top += height;
        block = block.next();
    }
    return QTextBlock();
}

void ShadCodeEditorGutter::mousePressEvent(QMouseEvent* event)
{
    const QTextBlock block = event->button() == Qt::LeftButton ? foldBlockAt(event->position().toPoint()) : QTextBlock();
    if (!block.isValid())
    {
        QWidget::mousePressEvent(event);
        return;
    }
    _editor->d_func()->toggleFold(block);
    event->accept();
}

void ShadCodeEditorGutter::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons() != Qt::NoButton)
    {
        QWidget::mouseMoveEvent(event);
        return;
    }
    setCursor(foldBlockAt(event->position().toPoint()).isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor);
    event->accept();
}

void ShadCodeEditorGutter::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setOpacity(_editor->isEnabled() ? 1.0 : ShadStyleHelper::kDisabledOpacity);
    const QFont font = _editor->font();
    painter.setFont(font);
    const QFontMetricsF metrics(font);
    const QColor mutedColor = shadTheme->getColor(ShadThemeType::MutedForeground);
    const QColor currentColor = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor lineColor = ShadCodeEditorPrivate::currentLineColor();
    const bool isLineHighlighted = !_editor->isReadOnly();
    const QTextCursor cursor = _editor->textCursor();
    const int currentBlock = cursor.blockNumber();
    const int margin = qRound(_editor->document()->documentMargin());
    const qreal numberRight = width() - (trailingWidth() - margin);
    const bool isNumberVisible = _editor->isLineNumbersVisible();
    const bool isFoldingEnabled = _editor->isCodeFoldingEnabled();
    const QRect exposed = event->rect();
    const qreal rowHeight = _editor->d_func()->lineHeight();
    QTextBlock block = _editor->firstVisibleBlock();
    qreal top = _editor->blockBoundingGeometry(block).translated(_editor->contentOffset()).top();
    while (block.isValid() && top <= exposed.bottom())
    {
        const qreal height = _editor->blockBoundingRect(block).height();
        if (block.isVisible() && top + height >= exposed.top())
        {
            const bool isCurrent = block.blockNumber() == currentBlock;
            const QTextLayout* layout = block.layout();
            const bool hasLines = layout != nullptr && layout->lineCount() > 0;
            if (isCurrent && isLineHighlighted && hasLines)
            {
                const QTextLine cursorLine = layout->lineForTextPosition(cursor.positionInBlock());
                if (cursorLine.isValid())
                {
                    painter.fillRect(QRectF(0.0, top + cursorLine.lineNumber() * rowHeight, width(), rowHeight), lineColor);
                }
            }
            // 行号与文本块第一行文字的基线对齐
            const qreal baseline = hasLines ? top + layout->lineAt(0).y() + layout->lineAt(0).ascent() : top + metrics.ascent();
            if (isNumberVisible)
            {
                const QString number = QString::number(block.blockNumber() + 1);
                painter.setPen(isCurrent ? currentColor : mutedColor);
                painter.drawText(QPointF(numberRight - metrics.horizontalAdvance(number), baseline), number);
            }
            int firstLine = 0;
            int lastLine = 0;
            if (isFoldingEnabled && _editor->d_func()->foldRange(block, &firstLine, &lastLine))
            {
                const QRectF iconRect(numberRight, top, kFoldAreaWidth, rowHeight);
                ShadIcon::paint(&painter, iconRect, _editor->isFolded(block.blockNumber()) ? ShadIconType::ChevronRight : ShadIconType::ChevronDown, mutedColor, kFoldIconSize);
                painter.setFont(font);
            }
        }
        top += height;
        block = block.next();
    }
}
