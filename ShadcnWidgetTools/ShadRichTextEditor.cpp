#include "ShadRichTextEditor.h"

#include <QEvent>
#include <QFont>
#include <QObject>
#include <QPaintEvent>
#include <QSizePolicy>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextListFormat>
#include <QTextOption>
#include <QVBoxLayout>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadRichTextEdit.h"
#include "ShadRichTextEditorPrivate.h"
#include "ShadRichTextHighlighter.h"
#include "ShadScrollBar.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadToolbar.h"

ShadRichTextEditor::ShadRichTextEditor(QWidget* parent)
    : QWidget(parent), d_ptr(new ShadRichTextEditorPrivate())
{
    Q_D(ShadRichTextEditor);
    d->q_ptr = this;
    d->_toolbar = new ShadToolbar(this);
    d->_edit = new ShadRichTextEdit(this);
    d->_edit->setViewportMargins(ShadRichTextEditorPrivate::kPaddingX, ShadRichTextEditorPrivate::kPaddingY, ShadRichTextEditorPrivate::kPaddingX, ShadRichTextEditorPrivate::kPaddingY);
    ShadScrollBar* verticalBar = new ShadScrollBar(Qt::Vertical, d->_edit);
    verticalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadRichTextEditorPrivate::kFrameInset);
    d->_edit->setVerticalScrollBar(verticalBar);
    d->_edit->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    d->_edit->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    d->_edit->setFocusPolicy(Qt::StrongFocus);
    ShadStyleHelper::applyFont(d->_edit, ShadRichTextEditorPrivate::kFontPixelSize, QFont::Normal);
    d->_edit->installEventFilter(this);
    d->_highlighter = new ShadRichTextHighlighter(d->_edit->document());

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(ShadRichTextEditorPrivate::kFrameInset, ShadRichTextEditorPrivate::kFrameInset, ShadRichTextEditorPrivate::kFrameInset, ShadRichTextEditorPrivate::kFrameInset);
    layout->setSpacing(ShadRichTextEditorPrivate::kSeparatorWidth);
    layout->addWidget(d->_toolbar);
    layout->addWidget(d->_edit, 1);

    d->setupToolbar();
    d->retranslate();
    d->applyThemeColors();
    d->updateActionStates();
    setFocusProxy(d->_edit);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    connect(d->_edit, &QTextEdit::currentCharFormatChanged, this, [d]() { d->syncFormatActions(); });
    connect(d->_edit, &QTextEdit::cursorPositionChanged, this, [d]() { d->syncFormatActions(); });
    connect(d->_edit, &QTextEdit::undoAvailable, this, [d]() { d->updateActionStates(); });
    connect(d->_edit, &QTextEdit::redoAvailable, this, [d]() { d->updateActionStates(); });
    connect(d->_edit, &QTextEdit::textChanged, this, [this, d]()
    {
        if (!d->_isRestyling)
        {
            Q_EMIT textChanged();
        }
    });
    connect(d->_edit, &ShadRichTextEdit::linkActivated, this, &ShadRichTextEditor::linkActivated);
    connect(shadTheme, &ShadTheme::themeChanged, this, [d]() { d->applyThemeColors(); });
}

ShadRichTextEditor::~ShadRichTextEditor()
{
    Q_D(ShadRichTextEditor);
    d->_edit->removeEventFilter(this);
    disconnect(d->_edit, nullptr, this, nullptr);
}

void ShadRichTextEditor::setPlaceholderText(const QString& text)
{
    Q_D(ShadRichTextEditor);
    d->_edit->setPlaceholderText(text);
}

QString ShadRichTextEditor::getPlaceholderText() const
{
    Q_D(const ShadRichTextEditor);
    return d->_edit->placeholderText();
}

void ShadRichTextEditor::setReadOnly(bool readOnly)
{
    Q_D(ShadRichTextEditor);
    if (d->_edit->isReadOnly() == readOnly)
    {
        return;
    }
    d->_edit->setReadOnly(readOnly);
    d->updateActionStates();
}

bool ShadRichTextEditor::isReadOnly() const
{
    Q_D(const ShadRichTextEditor);
    return d->_edit->isReadOnly();
}

void ShadRichTextEditor::setToolbarVisible(bool visible)
{
    Q_D(ShadRichTextEditor);
    if (d->_isToolbarVisible == visible)
    {
        return;
    }
    d->_isToolbarVisible = visible;
    d->_toolbar->setVisible(visible);
    updateGeometry();
    update();
}

bool ShadRichTextEditor::isToolbarVisible() const
{
    Q_D(const ShadRichTextEditor);
    return d->_isToolbarVisible;
}

void ShadRichTextEditor::setHtml(const QString& html)
{
    Q_D(ShadRichTextEditor);
    d->_edit->setHtml(html);
    d->syncFormatActions();
}

QString ShadRichTextEditor::toHtml() const
{
    Q_D(const ShadRichTextEditor);
    return d->_edit->toHtml();
}

void ShadRichTextEditor::setMarkdown(const QString& markdown)
{
    Q_D(ShadRichTextEditor);
#if QT_CONFIG(textmarkdownreader)
    d->_edit->setMarkdown(markdown);
#else
    d->_edit->setPlainText(markdown);
#endif
    d->syncFormatActions();
}

QString ShadRichTextEditor::toMarkdown() const
{
    Q_D(const ShadRichTextEditor);
#if QT_CONFIG(textmarkdownwriter)
    return d->_edit->toMarkdown();
#else
    return d->_edit->toPlainText();
#endif
}

void ShadRichTextEditor::setPlainText(const QString& text)
{
    Q_D(ShadRichTextEditor);
    d->_edit->setPlainText(text);
    d->syncFormatActions();
}

QString ShadRichTextEditor::toPlainText() const
{
    Q_D(const ShadRichTextEditor);
    return d->_edit->toPlainText();
}

bool ShadRichTextEditor::isEmpty() const
{
    Q_D(const ShadRichTextEditor);
    return d->_edit->document()->isEmpty();
}

QTextDocument* ShadRichTextEditor::document() const
{
    Q_D(const ShadRichTextEditor);
    return d->_edit->document();
}

QSize ShadRichTextEditor::sizeHint() const
{
    return QSize(ShadRichTextEditorPrivate::kDefaultWidth, ShadRichTextEditorPrivate::kDefaultHeight + 2 * ShadStyleHelper::kFocusRingWidth);
}

QSize ShadRichTextEditor::minimumSizeHint() const
{
    Q_D(const ShadRichTextEditor);
    const QSize layoutHint = QWidget::minimumSizeHint();
    const int toolbarHeight = d->_isToolbarVisible ? d->_toolbar->sizeHint().height() + ShadRichTextEditorPrivate::kSeparatorWidth : 0;
    const int height = toolbarHeight + ShadRichTextEditorPrivate::kMinEditHeight + 2 * ShadRichTextEditorPrivate::kFrameInset;
    return QSize(layoutHint.width(), qMax(layoutHint.height(), height));
}

void ShadRichTextEditor::clear()
{
    Q_D(ShadRichTextEditor);
    d->_edit->clear();
    d->syncFormatActions();
}

void ShadRichTextEditor::setBold(bool bold)
{
    Q_D(ShadRichTextEditor);
    QTextCharFormat format;
    format.setFontWeight(bold ? QFont::Bold : QFont::Normal);
    d->_edit->mergeCurrentCharFormat(format);
    d->syncFormatActions();
}

void ShadRichTextEditor::setItalic(bool italic)
{
    Q_D(ShadRichTextEditor);
    QTextCharFormat format;
    format.setFontItalic(italic);
    d->_edit->mergeCurrentCharFormat(format);
    d->syncFormatActions();
}

void ShadRichTextEditor::setUnderline(bool underline)
{
    Q_D(ShadRichTextEditor);
    QTextCharFormat format;
    format.setFontUnderline(underline);
    d->_edit->mergeCurrentCharFormat(format);
    d->syncFormatActions();
}

void ShadRichTextEditor::setStrikeOut(bool strikeOut)
{
    Q_D(ShadRichTextEditor);
    QTextCharFormat format;
    format.setFontStrikeOut(strikeOut);
    d->_edit->mergeCurrentCharFormat(format);
    d->syncFormatActions();
}

void ShadRichTextEditor::setHeadingLevel(int level)
{
    Q_D(ShadRichTextEditor);
    d->applyHeading(level);
    d->syncFormatActions();
}

void ShadRichTextEditor::setBulletList(bool enabled)
{
    Q_D(ShadRichTextEditor);
    d->applyList(QTextListFormat::ListDisc, enabled);
    d->syncFormatActions();
}

void ShadRichTextEditor::setOrderedList(bool enabled)
{
    Q_D(ShadRichTextEditor);
    d->applyList(QTextListFormat::ListDecimal, enabled);
    d->syncFormatActions();
}

void ShadRichTextEditor::setBlockQuote(bool enabled)
{
    Q_D(ShadRichTextEditor);
    d->applyBlockQuote(enabled);
    d->syncFormatActions();
}

void ShadRichTextEditor::setTextAlignment(Qt::Alignment alignment)
{
    Q_D(ShadRichTextEditor);
    d->_edit->setAlignment(alignment);
    d->syncFormatActions();
}

void ShadRichTextEditor::setLink(const QUrl& url)
{
    Q_D(ShadRichTextEditor);
    d->applyLink(url);
    d->syncFormatActions();
}

void ShadRichTextEditor::clearFormat()
{
    Q_D(ShadRichTextEditor);
    d->applyClearFormat();
    d->syncFormatActions();
}

void ShadRichTextEditor::undo()
{
    Q_D(ShadRichTextEditor);
    d->_edit->undo();
    d->syncFormatActions();
}

void ShadRichTextEditor::redo()
{
    Q_D(ShadRichTextEditor);
    d->_edit->redo();
    d->syncFormatActions();
}

bool ShadRichTextEditor::eventFilter(QObject* watched, QEvent* event)
{
    Q_D(ShadRichTextEditor);
    if (watched == d->_edit && (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut))
    {
        update();
    }
    return QWidget::eventFilter(watched, event);
}

void ShadRichTextEditor::changeEvent(QEvent* event)
{
    Q_D(ShadRichTextEditor);
    if (event->type() == QEvent::LanguageChange)
    {
        d->retranslate();
    }
    else if (event->type() == QEvent::EnabledChange)
    {
        d->applyThemeColors();
    }
    QWidget::changeEvent(event);
}

void ShadRichTextEditor::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    Q_D(ShadRichTextEditor);
    d->paintFrame();
}
