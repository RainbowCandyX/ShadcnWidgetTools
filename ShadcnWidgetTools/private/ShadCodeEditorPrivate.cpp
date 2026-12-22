#include "ShadCodeEditorPrivate.h"

#include <QApplication>
#include <QChar>
#include <QEvent>
#include <QFont>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMargins>
#include <QMouseEvent>
#include <QObject>
#include <QPainter>
#include <QPalette>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QRegularExpressionMatch>
#include <QRegularExpressionMatchIterator>
#include <QRgb>
#include <QSet>
#include <QSize>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QWheelEvent>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>
#include <QtMath>

#include <algorithm>
#include <initializer_list>
#include <utility>

#include "ShadAutoCompletePopup.h"
#include "ShadCodeEditor.h"
#include "ShadCodeEditorBlockData.h"
#include "ShadCodeEditorDocumentLayout.h"
#include "ShadCodeEditorGutter.h"
#include "ShadCodeEditorHighlighter.h"
#include "ShadCodeFindBar.h"
#include "ShadCodeHighlighter.h"
#include "ShadComboBoxPopup.h"
#include "ShadIcon.h"
#include "ShadIconType.h"
#include "ShadTheme.h"

namespace
{
    constexpr int kFindBarGap = 4;
    constexpr int kMaxBracketScanBlocks = 2000;
    constexpr int kFoldMarkerWidth = 20;
    constexpr int kFoldMarkerHeight = 14;
    constexpr int kFoldMarkerGap = 6;
    constexpr int kCompletionWidth = 240;
    constexpr int kCompletionMinLength = 2;
    constexpr int kMaxCompletions = 50;
    constexpr QRgb kMatchColor = 0xfffacc15;
    constexpr qreal kMatchOpacity = 0.4;
    constexpr qreal kBracketOpacity = 0.18;

    bool isOpeningBracket(QChar character)
    {
        return character == QLatin1Char('(') || character == QLatin1Char('[') || character == QLatin1Char('{');
    }

    QChar counterpartBracket(QChar character)
    {
        const QString brackets = QStringLiteral("()[]{}");
        const qsizetype index = brackets.indexOf(character);
        return index < 0 ? QChar() : brackets.at(index % 2 == 0 ? index + 1 : index - 1);
    }

    QString leadingWhitespace(const QString& text)
    {
        qsizetype length = 0;
        while (length < text.size() && text.at(length).isSpace())
        {
            ++length;
        }
        return text.left(length);
    }

    // 制表符展开后的列数
    int visualColumn(const QString& text, int tabSize)
    {
        int column = 0;
        for (const QChar character : text)
        {
            column += character == QLatin1Char('\t') ? tabSize - column % tabSize : 1;
        }
        return column;
    }

    bool isWordCharacter(QChar character)
    {
        return character.isLetterOrNumber() || character == QLatin1Char('_');
    }

    // 行末仍未闭合的最外层左括号，没有时为 -1
    int unclosedBracket(const ShadCodeEditorBlockData* data)
    {
        QList<int> positions;
        for (const ShadCodeEditorBlockData::Bracket& bracket : data->brackets)
        {
            if (isOpeningBracket(bracket.character))
            {
                positions.append(bracket.position);
            }
            else if (!positions.isEmpty())
            {
                positions.removeLast();
            }
        }
        return positions.isEmpty() ? -1 : positions.first();
    }

    QString expandReplacement(const QRegularExpressionMatch& match, const QString& text)
    {
        QString result;
        for (qsizetype index = 0; index < text.size(); ++index)
        {
            const QChar character = text.at(index);
            if (character != QLatin1Char('$') || index + 1 >= text.size())
            {
                result += character;
                continue;
            }
            const QChar next = text.at(index + 1);
            if (next == QLatin1Char('$'))
            {
                result += next;
                ++index;
            }
            else if (next >= QLatin1Char('0') && next <= QLatin1Char('9'))
            {
                result += match.captured(next.digitValue());
                ++index;
            }
            else
            {
                result += character;
            }
        }
        return result;
    }
} // namespace

ShadCodeEditorPrivate::ShadCodeEditorPrivate()
{
}

ShadCodeEditorPrivate::~ShadCodeEditorPrivate()
{
}

QColor ShadCodeEditorPrivate::currentLineColor()
{
    return shadTheme->getColor(ShadThemeType::Muted);
}

void ShadCodeEditorPrivate::applyFont()
{
    Q_Q(ShadCodeEditor);
    QFont font = q->font();
    font.setFamilies(ShadStyleHelper::monospaceFontFamilies());
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    font.setPixelSize(kFontPixelSize);
    font.setWeight(QFont::Normal);
    q->setFont(font);
}

void ShadCodeEditorPrivate::applyThemeColors()
{
    Q_Q(ShadCodeEditor);
    using ShadStyleHelper::kDisabledOpacity;
    using ShadStyleHelper::withAlpha;
    const QColor transparent(0, 0, 0, 0);
    const QColor foreground = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor placeholder = shadTheme->getColor(ShadThemeType::MutedForeground);
    const QColor selectionText = shadTheme->getColor(ShadThemeType::PrimaryForeground);

    QPalette palette = q->palette();
    for (QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
    {
        const qreal alpha = group == QPalette::Disabled ? kDisabledOpacity : 1.0;
        palette.setColor(group, QPalette::Base, transparent);
        palette.setColor(group, QPalette::Window, transparent);
        palette.setColor(group, QPalette::Text, withAlpha(foreground, alpha));
        palette.setColor(group, QPalette::PlaceholderText, withAlpha(placeholder, alpha));
        // 基类选区只按文字高度绘制，背景改由 paintLineBackgrounds 自绘，这里只保留选中文字颜色
        palette.setColor(group, QPalette::Highlight, transparent);
        palette.setColor(group, QPalette::HighlightedText, selectionText);
    }
    q->setPalette(palette);
    q->update();
    q->viewport()->update();
}

void ShadCodeEditorPrivate::applyTabStop()
{
    Q_Q(ShadCodeEditor);
    const QFontMetricsF metrics(q->font());
    q->setTabStopDistance(_tabSize * metrics.horizontalAdvance(QChar(u' ')));
}

void ShadCodeEditorPrivate::updateLineHeight()
{
    Q_Q(ShadCodeEditor);
    const QFont font = q->font();
    const int pixelSize = QFontInfo(font).pixelSize();
    const int naturalHeight = qCeil(QFontMetricsF(font).lineSpacing());
    _documentLayout->setLineHeight(qMax(naturalHeight, qRound(pixelSize * kLineHeightRatio)));
}

int ShadCodeEditorPrivate::lineHeight() const
{
    return _documentLayout->lineHeight();
}

int ShadCodeEditorPrivate::documentMargin() const
{
    Q_Q(const ShadCodeEditor);
    return qRound(q->document()->documentMargin());
}

void ShadCodeEditorPrivate::updateViewportMargins()
{
    Q_Q(ShadCodeEditor);
    const int margin = documentMargin();
    const bool isGutterVisible = _isLineNumbersVisible || _isCodeFoldingEnabled;
    const int start = isGutterVisible ? _gutter->gutterWidth() : kPaddingX - margin;
    const QMargins margins(start, kPaddingY - margin, kPaddingX - margin, kPaddingY - margin);
    // 边距不变时跳过，避免重新排布视口
    if (q->viewportMargins() != margins)
    {
        q->setViewportMargins(margins);
    }
    _gutter->setVisible(isGutterVisible);
    updateGutterGeometry();
}

void ShadCodeEditorPrivate::updateGutterGeometry()
{
    Q_Q(ShadCodeEditor);
    const QRect contents = q->contentsRect();
    const QRect viewportRect = q->viewport()->geometry();
    _gutter->setGeometry(contents.left(), viewportRect.top(), qMax(0, viewportRect.left() - contents.left()), viewportRect.height());
    _gutter->update();
    updateFindBarGeometry();
}

void ShadCodeEditorPrivate::updateCurrentLine()
{
    Q_Q(ShadCodeEditor);
    q->viewport()->update();
    _gutter->update();
}

void ShadCodeEditorPrivate::paintLineBackgrounds(const QRect& exposed)
{
    Q_Q(ShadCodeEditor);
    const QTextCursor cursor = q->textCursor();
    const bool hasSelection = cursor.hasSelection();
    const bool isLineHighlighted = !q->isReadOnly();
    const bool hasMatches = q->isFindBarVisible() && !_matches.isEmpty();
    const bool hasBrackets = _bracketPosition >= 0;
    if (!hasSelection && !isLineHighlighted && !hasMatches && !hasBrackets)
    {
        return;
    }
    QPainter painter(q->viewport());
    painter.setOpacity(q->isEnabled() ? 1.0 : ShadStyleHelper::kDisabledOpacity);
    const QColor lineColor = currentLineColor();
    const QColor selectionColor = shadTheme->getColor(ShadThemeType::Primary);
    const QColor matchColor = ShadStyleHelper::withAlpha(QColor::fromRgba(kMatchColor), kMatchOpacity);
    const QColor bracketColor = ShadStyleHelper::withAlpha(shadTheme->getColor(ShadThemeType::Foreground), kBracketOpacity);
    const qreal rowHeight = lineHeight();
    const qreal viewportWidth = q->viewport()->width();
    const qreal spaceWidth = QFontMetricsF(q->font()).horizontalAdvance(QChar(u' '));
    const QPointF offset = q->contentOffset();
    const int selectionStart = cursor.selectionStart();
    const int selectionEnd = cursor.selectionEnd();
    const QTextBlock cursorBlock = cursor.block();
    int cursorLine = -1;
    if (cursorBlock.layout() != nullptr)
    {
        const QTextLine line = cursorBlock.layout()->lineForTextPosition(cursor.positionInBlock());
        cursorLine = line.isValid() ? line.lineNumber() : -1;
    }

    QTextBlock block = q->firstVisibleBlock();
    qreal top = q->blockBoundingGeometry(block).translated(offset).top();
    while (block.isValid() && top <= exposed.bottom())
    {
        const qreal height = q->blockBoundingRect(block).height();
        const QTextLayout* layout = block.layout();
        if (block.isVisible() && top + height >= exposed.top() && layout != nullptr)
        {
            const int blockStart = block.position();
            // 不含末尾的段落分隔符
            const int textLength = block.length() - 1;
            const int from = selectionStart - blockStart;
            const int to = selectionEnd - blockStart;
            // spanFrom 与 spanTo 为行内位置，不含 spanTo
            const auto fillSpan = [&painter, &offset, rowHeight](const QTextLine& line, qreal rowTop, int spanFrom, int spanTo, const QColor& color)
            {
                const int fillFrom = qMax(spanFrom, line.textStart());
                const int fillTo = qMin(spanTo, line.textStart() + line.textLength());
                if (fillTo > fillFrom)
                {
                    const qreal x1 = offset.x() + line.cursorToX(fillFrom);
                    const qreal x2 = offset.x() + line.cursorToX(fillTo);
                    painter.fillRect(QRectF(qMin(x1, x2), rowTop, qAbs(x2 - x1), rowHeight), color);
                }
            };
            const auto firstMatch = hasMatches ? std::lower_bound(_matches.cbegin(), _matches.cend(), blockStart, [](const Match& match, int position) { return match.start < position; }) : _matches.cend();
            for (int index = 0; index < layout->lineCount(); ++index)
            {
                const QTextLine line = layout->lineAt(index);
                const qreal rowTop = top + index * rowHeight;
                if (isLineHighlighted && block == cursorBlock && index == cursorLine)
                {
                    painter.fillRect(QRectF(0.0, rowTop, viewportWidth, rowHeight), lineColor);
                }
                for (auto match = firstMatch; match != _matches.cend() && match->start <= blockStart + textLength; ++match)
                {
                    fillSpan(line, rowTop, match->start - blockStart, match->start - blockStart + match->length, matchColor);
                }
                if (hasBrackets)
                {
                    fillSpan(line, rowTop, _bracketPosition - blockStart, _bracketPosition - blockStart + 1, bracketColor);
                    fillSpan(line, rowTop, _matchedBracketPosition - blockStart, _matchedBracketPosition - blockStart + 1, bracketColor);
                }
                if (!hasSelection)
                {
                    continue;
                }
                const int lineEnd = line.textStart() + line.textLength();
                fillSpan(line, rowTop, from, to, selectionColor);
                // 选区延续到下一块时，行尾补画换行符位置
                const bool isLastLine = index == layout->lineCount() - 1;
                if (isLastLine && from <= textLength && to > textLength)
                {
                    painter.fillRect(QRectF(offset.x() + line.cursorToX(lineEnd), rowTop, spaceWidth, rowHeight), selectionColor);
                }
            }
        }
        top += height;
        block = block.next();
    }
}

QPointF ShadCodeEditorPrivate::mapToTextLine(const QPointF& position) const
{
    Q_Q(const ShadCodeEditor);
    // 基类只按文字本身的范围找行，这里修正落在行内空白中的纵坐标
    const QTextBlock block = q->cursorForPosition(position.toPoint()).block();
    const QTextLayout* layout = block.isValid() ? block.layout() : nullptr;
    if (layout == nullptr || !block.isVisible() || layout->lineCount() == 0)
    {
        return position;
    }
    const qreal top = q->blockBoundingGeometry(block).translated(q->contentOffset()).top();
    const int row = qFloor((position.y() - top) / lineHeight());
    if (row < 0 || row >= layout->lineCount())
    {
        return position;
    }
    const QTextLine line = layout->lineAt(row);
    const qreal lineTop = top + line.y();
    const qreal lineBottom = lineTop + line.height();
    return QPointF(position.x(), qBound(lineTop, position.y(), qMax(lineTop, lineBottom - 1.0)));
}

void ShadCodeEditorPrivate::paintFrame()
{
    Q_Q(ShadCodeEditor);
    using namespace ShadStyleHelper;
    const QRectF bodyRect = insetRect(q->rect(), kFocusRingWidth);
    const qreal radius = shadTheme->getRadius(ShadThemeType::Medium);
    const bool isFocused = q->hasFocus();
    QPainter painter(q);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setOpacity(q->isEnabled() ? 1.0 : kDisabledOpacity);
    drawShadowXs(&painter, bodyRect, radius);
    if (shadTheme->isDark())
    {
        fillRoundedRect(&painter, bodyRect, radius, withAlpha(shadTheme->getColor(ShadThemeType::Input), 0.3));
    }
    QColor borderColor = shadTheme->getColor(isFocused ? ShadThemeType::Ring : ShadThemeType::Input);
    if (_isInvalid)
    {
        borderColor = shadTheme->getColor(ShadThemeType::Destructive);
    }
    strokeRoundedRect(&painter, bodyRect, radius, borderColor);
    if (isFocused || _isInvalid)
    {
        drawFocusRing(&painter, bodyRect, radius, focusRingColor(_isInvalid));
    }
}

bool ShadCodeEditorPrivate::isReplaceKey(const QKeyEvent* event)
{
#ifdef Q_OS_MACOS
    return event->key() == Qt::Key_F && event->modifiers() == (Qt::ControlModifier | Qt::AltModifier);
#else
    return event->key() == Qt::Key_H && event->modifiers() == Qt::ControlModifier;
#endif
}

bool ShadCodeEditorPrivate::isOverrideKey(const QKeyEvent* event) const
{
    Q_Q(const ShadCodeEditor);
    if (event->key() == Qt::Key_Escape)
    {
        return q->isFindBarVisible() || isCompletionVisible();
    }
    if (_isCompletionEnabled && !q->isReadOnly() && isCompletionKey(event))
    {
        return true;
    }
    return event->matches(QKeySequence::Find) || event->matches(QKeySequence::FindNext) || event->matches(QKeySequence::FindPrevious) || (!q->isReadOnly() && isReplaceKey(event));
}

bool ShadCodeEditorPrivate::handleFindKey(const QKeyEvent* event)
{
    Q_Q(ShadCodeEditor);
    if (event->matches(QKeySequence::Find))
    {
        openFindBar(false);
        return true;
    }
    if (!q->isReadOnly() && isReplaceKey(event))
    {
        openFindBar(true);
        return true;
    }
    if (event->matches(QKeySequence::FindNext) || event->matches(QKeySequence::FindPrevious))
    {
        if (_findText.isEmpty())
        {
            openFindBar(false);
        }
        else if (event->matches(QKeySequence::FindPrevious))
        {
            q->findPrevious();
        }
        else
        {
            q->findNext();
        }
        return true;
    }
    if (event->key() == Qt::Key_Escape && q->isFindBarVisible())
    {
        q->setFindBarVisible(false);
        return true;
    }
    return false;
}

bool ShadCodeEditorPrivate::handleIndentKey(const QKeyEvent* event)
{
    Q_Q(ShadCodeEditor);
    const Qt::KeyboardModifiers modifiers = event->modifiers() & ~Qt::KeypadModifier;
    const bool isEnter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (_isAutoIndent && isEnter && modifiers == Qt::NoModifier)
    {
        insertNewLine();
        return true;
    }
    if (q->tabChangesFocus())
    {
        return false;
    }
    const bool isBacktab = event->key() == Qt::Key_Backtab || (event->key() == Qt::Key_Tab && modifiers == Qt::ShiftModifier);
    if (_isAutoIndent && isBacktab)
    {
        indentLines(false);
        return true;
    }
    if (event->key() != Qt::Key_Tab || modifiers != Qt::NoModifier)
    {
        return false;
    }
    const QTextCursor cursor = q->textCursor();
    if (_isAutoIndent && q->document()->findBlock(cursor.selectionStart()) != q->document()->findBlock(cursor.selectionEnd()))
    {
        indentLines(true);
        return true;
    }
    if (_isIndentWithSpaces)
    {
        insertIndentSpaces();
        return true;
    }
    return false;
}

bool ShadCodeEditorPrivate::isCompletionKey(const QKeyEvent* event)
{
    // macOS 上 Control 键对应 MetaModifier
    return event->key() == Qt::Key_Space && (event->modifiers() == Qt::ControlModifier || event->modifiers() == Qt::MetaModifier);
}

void ShadCodeEditorPrivate::afterKeyPress(const QKeyEvent* event)
{
    const QString text = event->text();
    const bool isShortcut = (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::NoModifier;
    const bool isTyped = text.size() == 1 && text.at(0).isPrint() && !isShortcut;
    if (_isAutoIndent && isTyped && !isOpeningBracket(text.at(0)) && !counterpartBracket(text.at(0)).isNull())
    {
        alignClosingBracket();
    }
    if (_isCompletionEnabled && isTyped && isWordCharacter(text.at(0)))
    {
        updateCompletion(isCompletionVisible() ? 1 : kCompletionMinLength);
        return;
    }
    if (isCompletionVisible() && event->key() == Qt::Key_Backspace && !isShortcut)
    {
        updateCompletion(1);
        return;
    }
    const bool isModifierKey = event->key() == Qt::Key_Shift || event->key() == Qt::Key_Control || event->key() == Qt::Key_Alt || event->key() == Qt::Key_Meta;
    if (!isModifierKey)
    {
        hideCompletion();
    }
}

void ShadCodeEditorPrivate::afterTextChange()
{
    Q_Q(ShadCodeEditor);
    if (_foldCount > 0)
    {
        applyFolding();
        revealBlock(q->textCursor().block());
    }
    updateBracketMatch();
    invalidateMatches();
}

void ShadCodeEditorPrivate::afterCursorChange()
{
    Q_Q(ShadCodeEditor);
    revealBlock(q->textCursor().block());
    updateCurrentLine();
    updateBracketMatch();
    updateFindBar();
}

void ShadCodeEditorPrivate::ensureFindBar()
{
    Q_Q(ShadCodeEditor);
    if (_findBar != nullptr)
    {
        return;
    }
    _findBar = new ShadCodeFindBar(q);
    _findBar->hide();
    _findBar->setFindText(_findText);
    _findBar->setReplaceText(_replaceText);
    _findBar->setFindOptions(_findOptions);
    _findBar->setReplaceVisible(_isReplaceVisible);
    _findBar->setReplaceAllowed(!q->isReadOnly());
    QObject::connect(_findBar, &ShadCodeFindBar::findTextChanged, q, [this, q](const QString& text)
    {
        q->setFindText(text);
        if (!text.isEmpty())
        {
            selectMatchFrom(q->textCursor().selectionStart(), false);
        }
    });
    QObject::connect(_findBar, &ShadCodeFindBar::replaceTextChanged, q, [this](const QString& text) { _replaceText = text; });
    QObject::connect(_findBar, &ShadCodeFindBar::findOptionsChanged, q, [q](ShadCodeEditorType::FindOptions options) { q->setFindOptions(options); });
    QObject::connect(_findBar, &ShadCodeFindBar::replaceVisibleChanged, q, [this](bool visible)
    {
        _isReplaceVisible = visible;
        updateFindBarGeometry();
    });
    QObject::connect(_findBar, &ShadCodeFindBar::findRequested, q, [q](bool backward)
    {
        if (backward)
        {
            q->findPrevious();
        }
        else
        {
            q->findNext();
        }
    });
    QObject::connect(_findBar, &ShadCodeFindBar::replaceRequested, q, [q]() { q->replaceCurrent(); });
    QObject::connect(_findBar, &ShadCodeFindBar::replaceAllRequested, q, [q]() { q->replaceAll(); });
    QObject::connect(_findBar, &ShadCodeFindBar::closeRequested, q, [q]()
    {
        q->setFindBarVisible(false);
    });
}

void ShadCodeEditorPrivate::updateFindBarGeometry()
{
    Q_Q(ShadCodeEditor);
    if (_findBar == nullptr)
    {
        return;
    }
    const QRect area = q->viewport()->geometry();
    const QRect contents = q->contentsRect();
    const QSize hint = _findBar->sizeHint();
    const int cardRight = area.x() + area.width() + kPaddingX - documentMargin() - kFindBarGap;
    const int cardTop = contents.y() + kFindBarGap;
    const int maxWidth = cardRight - contents.x() - kFindBarGap + 2 * ShadCodeFindBar::kShadowMarginX;
    const int width = qMin(hint.width(), maxWidth);
    _findBar->setGeometry(cardRight + ShadCodeFindBar::kShadowMarginX - width, cardTop - ShadCodeFindBar::kShadowMarginTop, width, hint.height());
}

void ShadCodeEditorPrivate::updateFindBar()
{
    Q_Q(ShadCodeEditor);
    if (!q->isFindBarVisible())
    {
        return;
    }
    ensureMatches();
    _findBar->setResult(currentMatchIndex(), int(_matches.size()), _isFindValid);
}

void ShadCodeEditorPrivate::openFindBar(bool withReplace)
{
    Q_Q(ShadCodeEditor);
    const QString selectedText = q->textCursor().selectedText();
    if (!selectedText.isEmpty() && !selectedText.contains(QChar::ParagraphSeparator))
    {
        q->setFindText(selectedText);
    }
    if (withReplace)
    {
        q->setReplaceVisible(true);
    }
    q->setFindBarVisible(true);
}

QRegularExpression ShadCodeEditorPrivate::findExpression() const
{
    QString pattern = _findOptions.testFlag(ShadCodeEditorType::FindRegularExpression) ? _findText : QRegularExpression::escape(_findText);
    if (_findOptions.testFlag(ShadCodeEditorType::FindWholeWord))
    {
        pattern = QStringLiteral("(?<!\\w)(?:") + pattern + QStringLiteral(")(?!\\w)");
    }
    QRegularExpression::PatternOptions options = QRegularExpression::UseUnicodePropertiesOption;
    options.setFlag(QRegularExpression::CaseInsensitiveOption, !_findOptions.testFlag(ShadCodeEditorType::FindCaseSensitive));
    return QRegularExpression(pattern, options);
}

void ShadCodeEditorPrivate::invalidateMatches()
{
    Q_Q(ShadCodeEditor);
    _isMatchesDirty = true;
    updateFindBar();
    q->viewport()->update();
}

void ShadCodeEditorPrivate::ensureMatches() const
{
    Q_Q(const ShadCodeEditor);
    if (!_isMatchesDirty)
    {
        return;
    }
    _isMatchesDirty = false;
    _matches.clear();
    _isFindValid = true;
    if (_findText.isEmpty())
    {
        return;
    }
    const QRegularExpression expression = findExpression();
    _isFindValid = expression.isValid();
    if (!_isFindValid)
    {
        return;
    }
    for (QTextBlock block = q->document()->begin(); block.isValid(); block = block.next())
    {
        QRegularExpressionMatchIterator iterator = expression.globalMatch(block.text());
        while (iterator.hasNext())
        {
            const QRegularExpressionMatch result = iterator.next();
            if (result.capturedLength() > 0)
            {
                Match match;
                match.start = block.position() + int(result.capturedStart());
                match.length = int(result.capturedLength());
                _matches.append(match);
            }
        }
    }
}

int ShadCodeEditorPrivate::currentMatchIndex() const
{
    Q_Q(const ShadCodeEditor);
    const QTextCursor cursor = q->textCursor();
    const int start = cursor.selectionStart();
    const auto match = std::lower_bound(_matches.cbegin(), _matches.cend(), start, [](const Match& item, int position) { return item.start < position; });
    if (match == _matches.cend() || match->start != start || match->length != cursor.selectionEnd() - start)
    {
        return -1;
    }
    return int(match - _matches.cbegin());
}

bool ShadCodeEditorPrivate::selectMatchFrom(int position, bool backward)
{
    Q_Q(ShadCodeEditor);
    ensureMatches();
    if (_matches.isEmpty())
    {
        updateFindBar();
        return false;
    }
    int index = int(std::lower_bound(_matches.cbegin(), _matches.cend(), position, [](const Match& item, int value) { return item.start < value; }) - _matches.cbegin());
    if (backward)
    {
        --index;
        while (index >= 0 && _matches.at(index).start + _matches.at(index).length > position)
        {
            --index;
        }
        if (index < 0)
        {
            index = int(_matches.size()) - 1;
        }
    }
    else if (index >= _matches.size())
    {
        index = 0;
    }
    const Match match = _matches.at(index);
    revealBlock(q->document()->findBlock(match.start));
    QTextCursor cursor(q->document());
    cursor.setPosition(match.start);
    cursor.setPosition(match.start + match.length, QTextCursor::KeepAnchor);
    q->setTextCursor(cursor);
    updateFindBar();
    return true;
}

QString ShadCodeEditorPrivate::replacementText(const QRegularExpression& expression, const Match& match) const
{
    Q_Q(const ShadCodeEditor);
    if (!_findOptions.testFlag(ShadCodeEditorType::FindRegularExpression))
    {
        return _replaceText;
    }
    const QTextBlock block = q->document()->findBlock(match.start);
    return expandReplacement(expression.match(block.text(), match.start - block.position()), _replaceText);
}

QString ShadCodeEditorPrivate::indentUnit(const QString& lineIndent) const
{
    const bool isSpaceIndent = !lineIndent.isEmpty() && !lineIndent.contains(QLatin1Char('\t'));
    return _isIndentWithSpaces || isSpaceIndent ? QString(_tabSize, QLatin1Char(' ')) : QStringLiteral("\t");
}

void ShadCodeEditorPrivate::insertNewLine()
{
    Q_Q(ShadCodeEditor);
    QTextCursor cursor = q->textCursor();
    const bool hadSelection = cursor.hasSelection();
    cursor.beginEditBlock();
    cursor.removeSelectedText();
    const QTextBlock block = cursor.block();
    const QString text = block.text();
    const int position = cursor.positionInBlock();
    const QString lineIndent = leadingWhitespace(text).left(position);
    int previousIndex = position - 1;
    while (previousIndex >= 0 && text.at(previousIndex).isSpace())
    {
        --previousIndex;
    }
    int nextIndex = position;
    while (nextIndex < text.size() && text.at(nextIndex).isSpace())
    {
        ++nextIndex;
    }
    const QChar previous = previousIndex >= 0 ? text.at(previousIndex) : QChar();
    const QChar next = nextIndex < text.size() ? text.at(nextIndex) : QChar();
    bool isOpening = isOpeningBracket(previous);
    const ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(block);
    if (isOpening && !hadSelection && data != nullptr)
    {
        isOpening = std::any_of(data->brackets.cbegin(), data->brackets.cend(), [previousIndex](const ShadCodeEditorBlockData::Bracket& bracket) { return bracket.position == previousIndex; });
    }
    const bool isPythonBlock = _highlighter->getLanguage() == ShadCodeHighlighter::Language::Python && previous == QLatin1Char(':');
    cursor.setPosition(block.position() + nextIndex, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    cursor.insertBlock();
    cursor.insertText(isOpening || isPythonBlock ? lineIndent + indentUnit(lineIndent) : lineIndent);
    if (isOpening && next == counterpartBracket(previous))
    {
        const int target = cursor.position();
        cursor.insertBlock();
        cursor.insertText(lineIndent);
        cursor.setPosition(target);
    }
    cursor.endEditBlock();
    q->setTextCursor(cursor);
    q->ensureCursorVisible();
}

void ShadCodeEditorPrivate::indentLines(bool increase)
{
    Q_Q(ShadCodeEditor);
    QTextDocument* document = q->document();
    const QTextCursor cursor = q->textCursor();
    const int firstLine = document->findBlock(cursor.selectionStart()).blockNumber();
    const QTextBlock endBlock = document->findBlock(cursor.selectionEnd());
    // 选区止于行首时不含该行
    const bool isEndExcluded = endBlock.blockNumber() > firstLine && cursor.selectionEnd() == endBlock.position();
    const int lastLine = isEndExcluded ? endBlock.blockNumber() - 1 : endBlock.blockNumber();
    QTextCursor editCursor(document);
    editCursor.beginEditBlock();
    for (int line = firstLine; line <= lastLine; ++line)
    {
        const QTextBlock block = document->findBlockByNumber(line);
        const QString text = block.text();
        const QString lineIndent = leadingWhitespace(text);
        editCursor.setPosition(block.position());
        if (increase)
        {
            if (lineIndent.size() < text.size())
            {
                editCursor.insertText(indentUnit(lineIndent));
            }
            continue;
        }
        int removeCount = 0;
        if (lineIndent.startsWith(QLatin1Char('\t')))
        {
            removeCount = 1;
        }
        else
        {
            while (removeCount < _tabSize && removeCount < lineIndent.size() && lineIndent.at(removeCount) == QLatin1Char(' '))
            {
                ++removeCount;
            }
        }
        editCursor.setPosition(block.position() + removeCount, QTextCursor::KeepAnchor);
        editCursor.removeSelectedText();
    }
    editCursor.endEditBlock();
    if (lastLine > firstLine)
    {
        const QTextBlock lastBlock = document->findBlockByNumber(lastLine);
        QTextCursor selection(document);
        selection.setPosition(document->findBlockByNumber(firstLine).position());
        selection.setPosition(lastBlock.position() + lastBlock.length() - 1, QTextCursor::KeepAnchor);
        q->setTextCursor(selection);
    }
}

void ShadCodeEditorPrivate::insertIndentSpaces()
{
    Q_Q(ShadCodeEditor);
    QTextCursor cursor = q->textCursor();
    const QTextBlock block = q->document()->findBlock(cursor.selectionStart());
    const int column = visualColumn(block.text().left(cursor.selectionStart() - block.position()), _tabSize);
    cursor.insertText(QString(_tabSize - column % _tabSize, QLatin1Char(' ')));
    q->setTextCursor(cursor);
    q->ensureCursorVisible();
}

void ShadCodeEditorPrivate::alignClosingBracket()
{
    Q_Q(ShadCodeEditor);
    const QTextCursor cursor = q->textCursor();
    const QTextBlock block = cursor.block();
    const int bracketIndex = cursor.positionInBlock() - 1;
    if (bracketIndex < 0 || leadingWhitespace(block.text()).size() != bracketIndex)
    {
        return;
    }
    const int openingPosition = matchingBracket(block, bracketIndex);
    if (openingPosition < 0 || openingPosition >= block.position())
    {
        return;
    }
    const QString lineIndent = leadingWhitespace(q->document()->findBlock(openingPosition).text());
    if (block.text().left(bracketIndex) == lineIndent)
    {
        return;
    }
    QTextCursor editCursor(block);
    editCursor.joinPreviousEditBlock();
    editCursor.setPosition(block.position() + bracketIndex, QTextCursor::KeepAnchor);
    editCursor.insertText(lineIndent);
    editCursor.endEditBlock();
}

int ShadCodeEditorPrivate::matchingBracket(const QTextBlock& block, int position) const
{
    const ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(block);
    if (data == nullptr)
    {
        return -1;
    }
    qsizetype index = 0;
    while (index < data->brackets.size() && data->brackets.at(index).position != position)
    {
        ++index;
    }
    if (index >= data->brackets.size())
    {
        return -1;
    }
    const QChar character = data->brackets.at(index).character;
    const QChar counterpart = counterpartBracket(character);
    const bool isForward = isOpeningBracket(character);
    QTextBlock current = block;
    int depth = 0;
    for (int scanned = 0; current.isValid() && scanned < kMaxBracketScanBlocks; ++scanned)
    {
        if (data != nullptr)
        {
            for (; index >= 0 && index < data->brackets.size(); index += isForward ? 1 : -1)
            {
                const ShadCodeEditorBlockData::Bracket bracket = data->brackets.at(index);
                if (bracket.character == character)
                {
                    ++depth;
                }
                else if (bracket.character == counterpart && --depth == 0)
                {
                    return current.position() + bracket.position;
                }
            }
        }
        current = isForward ? current.next() : current.previous();
        data = current.isValid() ? ShadCodeEditorBlockData::of(current) : nullptr;
        index = isForward || data == nullptr ? 0 : data->brackets.size() - 1;
    }
    return -1;
}

void ShadCodeEditorPrivate::updateBracketMatch()
{
    Q_Q(ShadCodeEditor);
    const int previousPosition = _bracketPosition;
    const int previousMatchedPosition = _matchedBracketPosition;
    _bracketPosition = -1;
    _matchedBracketPosition = -1;
    const QTextCursor cursor = q->textCursor();
    if (_isBracketMatching && !cursor.hasSelection())
    {
        const QTextBlock block = cursor.block();
        for (const int position : {cursor.positionInBlock() - 1, cursor.positionInBlock()})
        {
            const int matchedPosition = matchingBracket(block, position);
            if (matchedPosition >= 0)
            {
                _bracketPosition = block.position() + position;
                _matchedBracketPosition = matchedPosition;
                break;
            }
        }
    }
    if (_bracketPosition != previousPosition || _matchedBracketPosition != previousMatchedPosition)
    {
        q->viewport()->update();
    }
}

bool ShadCodeEditorPrivate::foldRange(const QTextBlock& block, int* firstLine, int* lastLine) const
{
    Q_Q(const ShadCodeEditor);
    const int line = block.blockNumber();
    int endLine = -1;
    if (_highlighter->getLanguage() == ShadCodeHighlighter::Language::Python)
    {
        const QString text = block.text();
        const QString lineIndent = leadingWhitespace(text);
        if (lineIndent.size() == text.size())
        {
            return false;
        }
        const int indent = visualColumn(lineIndent, _tabSize);
        for (QTextBlock next = block.next(); next.isValid(); next = next.next())
        {
            const QString nextText = next.text();
            const QString nextIndent = leadingWhitespace(nextText);
            if (nextIndent.size() == nextText.size())
            {
                continue;
            }
            if (visualColumn(nextIndent, _tabSize) <= indent)
            {
                break;
            }
            endLine = next.blockNumber();
        }
    }
    else
    {
        const ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(block);
        const int position = data != nullptr ? unclosedBracket(data) : -1;
        const int matchedPosition = position >= 0 ? matchingBracket(block, position) : -1;
        endLine = matchedPosition >= 0 ? q->document()->findBlock(matchedPosition).blockNumber() - 1 : -1;
    }
    if (endLine <= line)
    {
        return false;
    }
    *firstLine = line + 1;
    *lastLine = endLine;
    return true;
}

void ShadCodeEditorPrivate::applyFolding()
{
    Q_Q(ShadCodeEditor);
    if (_isApplyingFolding)
    {
        return;
    }
    _isApplyingFolding = true;
    _foldCount = 0;
    bool isChanged = false;
    int hiddenUntil = -1;
    for (QTextBlock block = q->document()->begin(); block.isValid(); block = block.next())
    {
        const bool isVisible = block.blockNumber() > hiddenUntil;
        if (block.isVisible() != isVisible)
        {
            block.setVisible(isVisible);
            block.setLineCount(isVisible ? qMax(1, block.layout()->lineCount()) : 0);
            isChanged = true;
        }
        ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(block);
        if (data == nullptr || !data->isFolded)
        {
            continue;
        }
        int firstLine = 0;
        int lastLine = 0;
        data->isFolded = _isCodeFoldingEnabled && foldRange(block, &firstLine, &lastLine);
        if (data->isFolded)
        {
            ++_foldCount;
            hiddenUntil = qMax(hiddenUntil, lastLine);
        }
    }
    if (isChanged)
    {
        _documentLayout->notifyVisibilityChanged();
    }
    _isApplyingFolding = false;
    q->viewport()->update();
    _gutter->update();
}

void ShadCodeEditorPrivate::toggleFold(const QTextBlock& block)
{
    Q_Q(ShadCodeEditor);
    q->setFolded(block.blockNumber(), !q->isFolded(block.blockNumber()));
}

void ShadCodeEditorPrivate::moveCursorToVisible()
{
    Q_Q(ShadCodeEditor);
    QTextBlock block = q->textCursor().block();
    if (block.isVisible())
    {
        return;
    }
    while (block.isValid() && !block.isVisible())
    {
        block = block.previous();
    }
    if (!block.isValid())
    {
        return;
    }
    QTextCursor cursor(block);
    cursor.movePosition(QTextCursor::EndOfBlock);
    q->setTextCursor(cursor);
}

void ShadCodeEditorPrivate::revealBlock(const QTextBlock& block)
{
    if (!block.isValid() || block.isVisible())
    {
        return;
    }
    const int line = block.blockNumber();
    for (QTextBlock current = block.previous(); current.isValid(); current = current.previous())
    {
        ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(current);
        int firstLine = 0;
        int lastLine = 0;
        if (data != nullptr && data->isFolded && foldRange(current, &firstLine, &lastLine) && lastLine >= line)
        {
            data->isFolded = false;
        }
    }
    applyFolding();
}

void ShadCodeEditorPrivate::paintFoldMarkers(QPainter* painter, const QRect& exposed) const
{
    Q_Q(const ShadCodeEditor);
    if (_foldCount == 0)
    {
        return;
    }
    painter->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const QPointF offset = q->contentOffset();
    QTextBlock block = q->firstVisibleBlock();
    qreal top = q->blockBoundingGeometry(block).translated(offset).top();
    while (block.isValid() && top <= exposed.bottom())
    {
        const ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(block);
        const QTextLayout* layout = block.layout();
        if (block.isVisible() && data != nullptr && data->isFolded && layout != nullptr && layout->lineCount() > 0)
        {
            const int lastIndex = layout->lineCount() - 1;
            const QTextLine line = layout->lineAt(lastIndex);
            const qreal left = offset.x() + line.cursorToX(line.textStart() + line.textLength()) + kFoldMarkerGap;
            const QRectF markerRect(left, top + lastIndex * lineHeight() + (lineHeight() - kFoldMarkerHeight) / 2.0, kFoldMarkerWidth, kFoldMarkerHeight);
            ShadStyleHelper::fillRoundedRect(painter, markerRect, shadTheme->getRadius(ShadThemeType::Small), shadTheme->getColor(ShadThemeType::Accent));
            ShadIcon::paint(painter, markerRect, ShadIconType::Ellipsis, shadTheme->getColor(ShadThemeType::MutedForeground), kFoldMarkerHeight);
        }
        top += q->blockBoundingRect(block).height();
        block = block.next();
    }
}

QString ShadCodeEditorPrivate::completionPrefix() const
{
    Q_Q(const ShadCodeEditor);
    const QTextCursor cursor = q->textCursor();
    const QString text = cursor.block().text().left(cursor.positionInBlock());
    qsizetype start = text.size();
    while (start > 0 && isWordCharacter(text.at(start - 1)))
    {
        --start;
    }
    return text.mid(start);
}

void ShadCodeEditorPrivate::rebuildCompletionCandidates()
{
    Q_Q(ShadCodeEditor);
    static const QRegularExpression wordExpression(QStringLiteral("[\\p{L}_]\\w+"), QRegularExpression::UseUnicodePropertiesOption);
    const QStringList keywords = ShadCodeHighlighter::keywords(_highlighter->getLanguage());
    QSet<QString> words(keywords.cbegin(), keywords.cend());
    words.unite(QSet<QString>(_completionWords.cbegin(), _completionWords.cend()));
    const QString prefix = completionPrefix();
    const int prefixStart = q->textCursor().position() - int(prefix.size());
    for (QTextBlock block = q->document()->begin(); block.isValid(); block = block.next())
    {
        QRegularExpressionMatchIterator iterator = wordExpression.globalMatch(block.text());
        while (iterator.hasNext())
        {
            const QRegularExpressionMatch match = iterator.next();
            if (block.position() + int(match.capturedStart()) != prefixStart)
            {
                words.insert(match.captured());
            }
        }
    }
    _completionCandidates = words.values();
    std::sort(_completionCandidates.begin(), _completionCandidates.end(), [](const QString& first, const QString& second)
    {
        const int order = first.compare(second, Qt::CaseInsensitive);
        return order != 0 ? order < 0 : first < second;
    });
}

void ShadCodeEditorPrivate::updateCompletion(int minimumLength)
{
    Q_Q(ShadCodeEditor);
    const QString prefix = completionPrefix();
    if (q->isReadOnly() || prefix.size() < minimumLength)
    {
        hideCompletion();
        return;
    }
    if (!isCompletionVisible())
    {
        rebuildCompletionCandidates();
    }
    _shownCompletions.clear();
    QList<ShadComboBoxPopupItem> items;
    for (const QString& word : std::as_const(_completionCandidates))
    {
        if (items.size() >= kMaxCompletions)
        {
            break;
        }
        if (word != prefix && word.startsWith(prefix, Qt::CaseInsensitive))
        {
            ShadComboBoxPopupItem item;
            item.row = int(items.size());
            item.text = word;
            items.append(item);
            _shownCompletions.append(word);
        }
    }
    if (items.isEmpty())
    {
        hideCompletion();
        return;
    }
    if (_completionPopup == nullptr)
    {
        _completionAnchor = new QWidget(q->viewport());
        _completionAnchor->hide();
        _completionPopup = new ShadAutoCompletePopup(_completionAnchor);
        QObject::connect(_completionPopup, &ShadAutoCompletePopup::rowClicked, q, [this](int row) { insertCompletion(_shownCompletions.value(row)); });
        QObject::connect(_completionPopup, &ShadAutoCompletePopup::popupHidden, q, [this]() { watchOutside(false); });
    }
    QTextCursor startCursor = q->textCursor();
    startCursor.setPosition(startCursor.position() - int(prefix.size()));
    const int margin = ShadStyleHelper::kFocusRingWidth;
    const QRect startRect = q->cursorRect(startCursor);
    _completionAnchor->setGeometry(startRect.x() - margin, startRect.y() - margin, kCompletionWidth + 2 * margin, startRect.height() + 2 * margin);
    _completionPopup->setItems(items);
    _completionPopup->open();
    watchOutside(true);
}

void ShadCodeEditorPrivate::hideCompletion()
{
    if (isCompletionVisible())
    {
        _completionPopup->hide();
    }
}

bool ShadCodeEditorPrivate::isCompletionVisible() const
{
    return _completionPopup != nullptr && _completionPopup->isVisible();
}

bool ShadCodeEditorPrivate::handleCompletionKey(const QKeyEvent* event)
{
    if (!isCompletionVisible() || (event->modifiers() & ~Qt::KeypadModifier) != Qt::NoModifier)
    {
        return false;
    }
    constexpr int kPageStep = 7;
    switch (event->key())
    {
        case Qt::Key_Up:
            _completionPopup->moveHighlight(-1);
            return true;
        case Qt::Key_Down:
            _completionPopup->moveHighlight(1);
            return true;
        case Qt::Key_PageUp:
            _completionPopup->moveHighlight(-kPageStep);
            return true;
        case Qt::Key_PageDown:
            _completionPopup->moveHighlight(kPageStep);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Tab:
        {
            const QString word = _completionPopup->highlightedText();
            if (word.isEmpty())
            {
                return false;
            }
            insertCompletion(word);
            return true;
        }
        case Qt::Key_Escape:
            hideCompletion();
            return true;
        default:
            return false;
    }
}

void ShadCodeEditorPrivate::insertCompletion(const QString& word)
{
    Q_Q(ShadCodeEditor);
    if (word.isEmpty())
    {
        return;
    }
    const int prefixLength = int(completionPrefix().size());
    QTextCursor cursor = q->textCursor();
    cursor.setPosition(cursor.position() - prefixLength);
    cursor.setPosition(cursor.position() + prefixLength, QTextCursor::KeepAnchor);
    cursor.insertText(word);
    q->setTextCursor(cursor);
    hideCompletion();
    Q_EMIT q->completionActivated(word);
}

void ShadCodeEditorPrivate::watchOutside(bool watch)
{
    Q_Q(ShadCodeEditor);
    if (_isWatchingOutside == watch)
    {
        return;
    }
    _isWatchingOutside = watch;
    if (watch)
    {
        qApp->installEventFilter(q);
        _watchedWindow = q->window();
        return;
    }
    qApp->removeEventFilter(q);
    _watchedWindow.clear();
}

void ShadCodeEditorPrivate::handleOutsideEvent(QObject* watched, QEvent* event)
{
    if (!_isWatchingOutside)
    {
        return;
    }
    const QEvent::Type type = event->type();
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick || type == QEvent::Wheel)
    {
        const QPoint globalPos = type == QEvent::Wheel ? static_cast<QWheelEvent*>(event)->globalPosition().toPoint() : static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
        if (!_completionPopup->geometry().contains(globalPos))
        {
            hideCompletion();
        }
        return;
    }
    if (watched == _watchedWindow && (type == QEvent::Move || type == QEvent::Resize || (type == QEvent::WindowDeactivate && !_completionPopup->underMouse())))
    {
        hideCompletion();
    }
}
