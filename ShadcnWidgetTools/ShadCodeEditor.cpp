#include "ShadCodeEditor.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFocusEvent>
#include <QFrame>
#include <QKeyEvent>
#include <QList>
#include <QMouseEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QString>
#include <QStringList>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QtGlobal>

#include "ShadAutoCompletePopup.h"
#include "ShadCodeEditorBlockData.h"
#include "ShadCodeEditorDocumentLayout.h"
#include "ShadCodeEditorGutter.h"
#include "ShadCodeEditorHighlighter.h"
#include "ShadCodeEditorPrivate.h"
#include "ShadCodeFindBar.h"
#include "ShadCodeHighlighter.h"
#include "ShadScrollBar.h"
#include "ShadTextContextMenu.h"
#include "ShadTheme.h"
#include "ShadTouchScroller.h"

ShadCodeEditor::ShadCodeEditor(QWidget* parent)
    : QPlainTextEdit(parent), d_ptr(new ShadCodeEditorPrivate())
{
    Q_D(ShadCodeEditor);
    d->q_ptr = this;
    // 行号栏必须最先创建，后续设置线框与字体会触发依赖它的回调
    d->_gutter = new ShadCodeEditorGutter(this);
    // 基类缓存了旧排版对象指针，不能对现有文档调用 setDocumentLayout，必须通过 setDocument 替换
    QTextDocument* codeDocument = new QTextDocument(this);
    d->_documentLayout = new ShadCodeEditorDocumentLayout(codeDocument);
    codeDocument->setDocumentLayout(d->_documentLayout);
    setDocument(codeDocument);
    d->_documentLayout->setPaintDevice(viewport());
    codeDocument->setDefaultFont(font());
    // 显式设置后不再继承父组件的布局方向
    setLayoutDirection(Qt::LeftToRight);
    // Plain Box 仅用于获得固定的 frameWidth，外框由 paintFrame 自绘
    setFrameStyle(QFrame::Box | QFrame::Plain);
    setLineWidth(ShadCodeEditorPrivate::kFrameInset);
    viewport()->setAutoFillBackground(false);
    // 轨道两端留白以避开圆角
    ShadScrollBar* verticalBar = new ShadScrollBar(Qt::Vertical, this);
    verticalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadCodeEditorPrivate::kFrameInset);
    setVerticalScrollBar(verticalBar);
    ShadScrollBar* horizontalBar = new ShadScrollBar(Qt::Horizontal, this);
    horizontalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadCodeEditorPrivate::kFrameInset);
    setHorizontalScrollBar(horizontalBar);
    setFocusPolicy(Qt::StrongFocus);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    d->_highlighter = new ShadCodeEditorHighlighter(document());
    d->applyFont();
    d->updateLineHeight();
    d->applyTabStop();
    d->applyThemeColors();
    d->updateViewportMargins();
    d->updateCurrentLine();

    connect(this, &QPlainTextEdit::blockCountChanged, this, [d]() { d->updateViewportMargins(); });
    connect(this, &QPlainTextEdit::updateRequest, this, [d](const QRect& rect, int dy)
    {
        if (dy != 0)
        {
            d->_gutter->scroll(0, dy);
            return;
        }
        d->_gutter->update(0, rect.y(), d->_gutter->width(), rect.height());
    });
    connect(this, &QPlainTextEdit::textChanged, this, [d]() { d->afterTextChange(); });
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [d]() { d->afterCursorChange(); });
    connect(this, &QPlainTextEdit::selectionChanged, this, [d]() { d->afterCursorChange(); });
    connect(shadTheme, &ShadTheme::themeChanged, this, [d]()
    {
        d->applyThemeColors();
        d->_highlighter->rehighlight();
        d->updateCurrentLine();
    });
    ShadTouchScroller::install(this, [d]() { return qreal(d->lineHeight()); });
}

ShadCodeEditor::ShadCodeEditor(const QString& code, QWidget* parent)
    : ShadCodeEditor(parent)
{
    setPlainText(code);
}

ShadCodeEditor::~ShadCodeEditor()
{
    Q_D(ShadCodeEditor);
    d->watchOutside(false);
    delete d->_completionPopup;
    d->_completionPopup = nullptr;
    delete d->_findBar;
    d->_findBar = nullptr;
}

void ShadCodeEditor::setLanguage(const QString& language)
{
    Q_D(ShadCodeEditor);
    d->_language = language;
    d->_highlighter->setLanguage(ShadCodeHighlighter::languageFromName(language));
    if (d->_foldCount > 0)
    {
        d->applyFolding();
    }
    d->updateBracketMatch();
    d->_gutter->update();
}

QString ShadCodeEditor::getLanguage() const
{
    Q_D(const ShadCodeEditor);
    return d->_language;
}

void ShadCodeEditor::setTabSize(int size)
{
    Q_D(ShadCodeEditor);
    const int tabSize = qMax(1, size);
    if (d->_tabSize == tabSize)
    {
        return;
    }
    d->_tabSize = tabSize;
    d->applyTabStop();
}

int ShadCodeEditor::getTabSize() const
{
    Q_D(const ShadCodeEditor);
    return d->_tabSize;
}

void ShadCodeEditor::setLineNumbersVisible(bool visible)
{
    Q_D(ShadCodeEditor);
    if (d->_isLineNumbersVisible == visible)
    {
        return;
    }
    d->_isLineNumbersVisible = visible;
    d->updateViewportMargins();
}

bool ShadCodeEditor::isLineNumbersVisible() const
{
    Q_D(const ShadCodeEditor);
    return d->_isLineNumbersVisible;
}

void ShadCodeEditor::setInvalid(bool invalid)
{
    Q_D(ShadCodeEditor);
    if (d->_isInvalid == invalid)
    {
        return;
    }
    d->_isInvalid = invalid;
    update();
    Q_EMIT invalidChanged();
}

bool ShadCodeEditor::isInvalid() const
{
    Q_D(const ShadCodeEditor);
    return d->_isInvalid;
}

void ShadCodeEditor::setAutoIndent(bool enabled)
{
    Q_D(ShadCodeEditor);
    d->_isAutoIndent = enabled;
}

bool ShadCodeEditor::isAutoIndent() const
{
    Q_D(const ShadCodeEditor);
    return d->_isAutoIndent;
}

void ShadCodeEditor::setIndentWithSpaces(bool enabled)
{
    Q_D(ShadCodeEditor);
    d->_isIndentWithSpaces = enabled;
}

bool ShadCodeEditor::isIndentWithSpaces() const
{
    Q_D(const ShadCodeEditor);
    return d->_isIndentWithSpaces;
}

void ShadCodeEditor::setBracketMatching(bool enabled)
{
    Q_D(ShadCodeEditor);
    d->_isBracketMatching = enabled;
    d->updateBracketMatch();
}

bool ShadCodeEditor::isBracketMatching() const
{
    Q_D(const ShadCodeEditor);
    return d->_isBracketMatching;
}

void ShadCodeEditor::setFindBarVisible(bool visible)
{
    Q_D(ShadCodeEditor);
    if (visible)
    {
        d->ensureFindBar();
        d->_findBar->show();
        d->_findBar->raise();
        d->updateFindBarGeometry();
        d->updateFindBar();
        d->_findBar->focusFindInput();
    }
    else if (isFindBarVisible())
    {
        if (d->_findBar->isAncestorOf(QApplication::focusWidget()))
        {
            setFocus(Qt::OtherFocusReason);
        }
        d->_findBar->hide();
    }
    viewport()->update();
}

bool ShadCodeEditor::isFindBarVisible() const
{
    Q_D(const ShadCodeEditor);
    return d->_findBar != nullptr && !d->_findBar->isHidden();
}

void ShadCodeEditor::setReplaceVisible(bool visible)
{
    Q_D(ShadCodeEditor);
    d->_isReplaceVisible = visible;
    if (d->_findBar != nullptr)
    {
        d->_findBar->setReplaceVisible(visible);
        d->updateFindBarGeometry();
    }
}

bool ShadCodeEditor::isReplaceVisible() const
{
    Q_D(const ShadCodeEditor);
    return d->_isReplaceVisible;
}

void ShadCodeEditor::setFindText(const QString& text)
{
    Q_D(ShadCodeEditor);
    if (d->_findText == text)
    {
        return;
    }
    d->_findText = text;
    if (d->_findBar != nullptr)
    {
        d->_findBar->setFindText(text);
    }
    d->invalidateMatches();
}

QString ShadCodeEditor::getFindText() const
{
    Q_D(const ShadCodeEditor);
    return d->_findText;
}

void ShadCodeEditor::setReplaceText(const QString& text)
{
    Q_D(ShadCodeEditor);
    d->_replaceText = text;
    if (d->_findBar != nullptr)
    {
        d->_findBar->setReplaceText(text);
    }
}

QString ShadCodeEditor::getReplaceText() const
{
    Q_D(const ShadCodeEditor);
    return d->_replaceText;
}

void ShadCodeEditor::setFindOptions(ShadCodeEditorType::FindOptions options)
{
    Q_D(ShadCodeEditor);
    if (d->_findOptions == options)
    {
        return;
    }
    d->_findOptions = options;
    if (d->_findBar != nullptr)
    {
        d->_findBar->setFindOptions(options);
    }
    d->invalidateMatches();
}

ShadCodeEditorType::FindOptions ShadCodeEditor::getFindOptions() const
{
    Q_D(const ShadCodeEditor);
    return d->_findOptions;
}

int ShadCodeEditor::getMatchCount() const
{
    Q_D(const ShadCodeEditor);
    d->ensureMatches();
    return int(d->_matches.size());
}

bool ShadCodeEditor::findNext()
{
    Q_D(ShadCodeEditor);
    return d->selectMatchFrom(textCursor().selectionEnd(), false);
}

bool ShadCodeEditor::findPrevious()
{
    Q_D(ShadCodeEditor);
    return d->selectMatchFrom(textCursor().selectionStart(), true);
}

bool ShadCodeEditor::replaceCurrent()
{
    Q_D(ShadCodeEditor);
    if (isReadOnly())
    {
        return false;
    }
    d->ensureMatches();
    const int index = d->currentMatchIndex();
    if (index < 0)
    {
        return d->selectMatchFrom(textCursor().selectionStart(), false);
    }
    const QString replacement = d->replacementText(d->findExpression(), d->_matches.at(index));
    QTextCursor cursor = textCursor();
    cursor.insertText(replacement);
    setTextCursor(cursor);
    d->selectMatchFrom(cursor.position(), false);
    return true;
}

int ShadCodeEditor::replaceAll()
{
    Q_D(ShadCodeEditor);
    if (isReadOnly())
    {
        return 0;
    }
    d->ensureMatches();
    if (d->_matches.isEmpty())
    {
        return 0;
    }
    const QList<ShadCodeEditorPrivate::Match> matches = d->_matches;
    const QRegularExpression expression = d->findExpression();
    QStringList replacements;
    replacements.reserve(matches.size());
    for (const ShadCodeEditorPrivate::Match& match : matches)
    {
        replacements.append(d->replacementText(expression, match));
    }
    QTextCursor cursor(document());
    cursor.beginEditBlock();
    for (qsizetype index = matches.size() - 1; index >= 0; --index)
    {
        cursor.setPosition(matches.at(index).start);
        cursor.setPosition(matches.at(index).start + matches.at(index).length, QTextCursor::KeepAnchor);
        cursor.insertText(replacements.at(index));
    }
    cursor.endEditBlock();
    return int(matches.size());
}

void ShadCodeEditor::setCodeFoldingEnabled(bool enabled)
{
    Q_D(ShadCodeEditor);
    if (d->_isCodeFoldingEnabled == enabled)
    {
        return;
    }
    d->_isCodeFoldingEnabled = enabled;
    d->applyFolding();
    d->updateViewportMargins();
}

bool ShadCodeEditor::isCodeFoldingEnabled() const
{
    Q_D(const ShadCodeEditor);
    return d->_isCodeFoldingEnabled;
}

void ShadCodeEditor::setFolded(int line, bool folded)
{
    Q_D(ShadCodeEditor);
    ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(document()->findBlockByNumber(line));
    if (!d->_isCodeFoldingEnabled || data == nullptr || data->isFolded == folded)
    {
        return;
    }
    data->isFolded = folded;
    d->applyFolding();
    d->moveCursorToVisible();
}

bool ShadCodeEditor::isFolded(int line) const
{
    const ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(document()->findBlockByNumber(line));
    return data != nullptr && data->isFolded;
}

void ShadCodeEditor::foldAll()
{
    Q_D(ShadCodeEditor);
    if (!d->_isCodeFoldingEnabled)
    {
        return;
    }
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next())
    {
        ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(block);
        if (data != nullptr)
        {
            data->isFolded = true;
        }
    }
    d->applyFolding();
    d->moveCursorToVisible();
}

void ShadCodeEditor::unfoldAll()
{
    Q_D(ShadCodeEditor);
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next())
    {
        ShadCodeEditorBlockData* data = ShadCodeEditorBlockData::of(block);
        if (data != nullptr)
        {
            data->isFolded = false;
        }
    }
    d->applyFolding();
}

void ShadCodeEditor::setCompletionEnabled(bool enabled)
{
    Q_D(ShadCodeEditor);
    d->_isCompletionEnabled = enabled;
    if (!enabled)
    {
        d->hideCompletion();
    }
}

bool ShadCodeEditor::isCompletionEnabled() const
{
    Q_D(const ShadCodeEditor);
    return d->_isCompletionEnabled;
}

void ShadCodeEditor::setCompletionWords(const QStringList& words)
{
    Q_D(ShadCodeEditor);
    d->_completionWords = words;
}

QStringList ShadCodeEditor::getCompletionWords() const
{
    Q_D(const ShadCodeEditor);
    return d->_completionWords;
}

void ShadCodeEditor::showCompletion()
{
    Q_D(ShadCodeEditor);
    d->updateCompletion(0);
}

bool ShadCodeEditor::eventFilter(QObject* watched, QEvent* event)
{
    Q_D(ShadCodeEditor);
    d->handleOutsideEvent(watched, event);
    return QPlainTextEdit::eventFilter(watched, event);
}

bool ShadCodeEditor::event(QEvent* event)
{
    Q_D(ShadCodeEditor);
    if (event->type() == QEvent::Paint)
    {
        d->paintFrame();
        return true;
    }
    if (event->type() == QEvent::LayoutRequest)
    {
        d->updateFindBarGeometry();
    }
    if (event->type() == QEvent::ShortcutOverride && d->isOverrideKey(static_cast<QKeyEvent*>(event)))
    {
        event->accept();
        return true;
    }
    if (event->type() == QEvent::FontChange)
    {
        // 需先让基类把新字体应用到文档，再据此重算行高等
        const bool isHandled = QPlainTextEdit::event(event);
        d->updateLineHeight();
        d->applyTabStop();
        d->updateViewportMargins();
        return isHandled;
    }
    if (event->type() == QEvent::ReadOnlyChange)
    {
        const bool isHandled = QPlainTextEdit::event(event);
        d->updateCurrentLine();
        d->hideCompletion();
        if (d->_findBar != nullptr)
        {
            d->_findBar->setReplaceAllowed(!isReadOnly());
            d->updateFindBarGeometry();
        }
        return isHandled;
    }
    return QPlainTextEdit::event(event);
}

void ShadCodeEditor::keyPressEvent(QKeyEvent* event)
{
    Q_D(ShadCodeEditor);
    if (d->handleCompletionKey(event) || d->handleFindKey(event))
    {
        event->accept();
        return;
    }
    if (isReadOnly())
    {
        QPlainTextEdit::keyPressEvent(event);
        return;
    }
    if (d->_isCompletionEnabled && ShadCodeEditorPrivate::isCompletionKey(event))
    {
        showCompletion();
        event->accept();
        return;
    }
    if (d->handleIndentKey(event))
    {
        d->hideCompletion();
        event->accept();
        return;
    }
    QPlainTextEdit::keyPressEvent(event);
    d->afterKeyPress(event);
}

void ShadCodeEditor::focusInEvent(QFocusEvent* event)
{
    QPlainTextEdit::focusInEvent(event);
    update();
}

void ShadCodeEditor::focusOutEvent(QFocusEvent* event)
{
    Q_D(ShadCodeEditor);
    QPlainTextEdit::focusOutEvent(event);
    d->hideCompletion();
    update();
}

void ShadCodeEditor::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadCodeEditor);
    QPlainTextEdit::resizeEvent(event);
    d->updateGutterGeometry();
}

void ShadCodeEditor::paintEvent(QPaintEvent* event)
{
    Q_D(ShadCodeEditor);
    d->paintLineBackgrounds(event->rect());
    QPlainTextEdit::paintEvent(event);
    if (d->_foldCount > 0)
    {
        QPainter painter(viewport());
        d->paintFoldMarkers(&painter, event->rect());
    }
}

void ShadCodeEditor::mousePressEvent(QMouseEvent* event)
{
    Q_D(ShadCodeEditor);
    QMouseEvent mapped(event->type(), d->mapToTextLine(event->position()), event->scenePosition(), event->globalPosition(), event->button(), event->buttons(), event->modifiers(), event->pointingDevice());
    mapped.setTimestamp(event->timestamp());
    QPlainTextEdit::mousePressEvent(&mapped);
    event->setAccepted(mapped.isAccepted());
}

void ShadCodeEditor::mouseMoveEvent(QMouseEvent* event)
{
    Q_D(ShadCodeEditor);
    QMouseEvent mapped(event->type(), d->mapToTextLine(event->position()), event->scenePosition(), event->globalPosition(), event->button(), event->buttons(), event->modifiers(), event->pointingDevice());
    mapped.setTimestamp(event->timestamp());
    QPlainTextEdit::mouseMoveEvent(&mapped);
    event->setAccepted(mapped.isAccepted());
}

void ShadCodeEditor::mouseReleaseEvent(QMouseEvent* event)
{
    Q_D(ShadCodeEditor);
    QMouseEvent mapped(event->type(), d->mapToTextLine(event->position()), event->scenePosition(), event->globalPosition(), event->button(), event->buttons(), event->modifiers(), event->pointingDevice());
    mapped.setTimestamp(event->timestamp());
    QPlainTextEdit::mouseReleaseEvent(&mapped);
    event->setAccepted(mapped.isAccepted());
}

void ShadCodeEditor::mouseDoubleClickEvent(QMouseEvent* event)
{
    Q_D(ShadCodeEditor);
    QMouseEvent mapped(event->type(), d->mapToTextLine(event->position()), event->scenePosition(), event->globalPosition(), event->button(), event->buttons(), event->modifiers(), event->pointingDevice());
    mapped.setTimestamp(event->timestamp());
    QPlainTextEdit::mouseDoubleClickEvent(&mapped);
    event->setAccepted(mapped.isAccepted());
}

void ShadCodeEditor::contextMenuEvent(QContextMenuEvent* event)
{
    const QPoint globalPos = event->reason() == QContextMenuEvent::Mouse ? event->globalPos() : mapToGlobal(rect().center());
    ShadTextContextMenu::show(this, globalPos);
    event->accept();
}
