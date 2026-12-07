#include "ShadChatBubblePrivate.h"

#include <QFontMetrics>
#include <QLatin1Char>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QSize>
#include <QStringList>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFrame>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>
#include <QtMath>

#include "ShadAvatar.h"
#include "ShadChatBubble.h"
#include "ShadLabel.h"
#include "ShadMarkdownView.h"
#include "ShadSpinner.h"
#include "ShadStyleHelper.h"

ShadChatBubblePrivate::ShadChatBubblePrivate()
{
}

ShadChatBubblePrivate::~ShadChatBubblePrivate()
{
}

bool ShadChatBubblePrivate::isSystem() const
{
    return _role == ShadChatType::System;
}

bool ShadChatBubblePrivate::isEndAligned() const
{
    return _role == ShadChatType::User;
}

bool ShadChatBubblePrivate::usesMarkdown() const
{
    return _format == ShadChatType::Markdown && !isSystem();
}

bool ShadChatBubblePrivate::isLoading() const
{
    return _status == ShadChatType::Pending && _text.isEmpty() && !isSystem();
}

bool ShadChatBubblePrivate::hasAvatar() const
{
    return _isAvatarVisible && !isSystem();
}

bool ShadChatBubblePrivate::hasHeader() const
{
    return !isSystem() && (!_name.isEmpty() || !_timeText.isEmpty());
}

int ShadChatBubblePrivate::avatarSpace() const
{
    return hasAvatar() ? _avatar->sizeHint().width() - kAvatarInset + kAvatarGap : 0;
}

ShadThemeType::ThemeColor ShadChatBubblePrivate::textColorRole() const
{
    if (isSystem())
    {
        return ShadThemeType::MutedForeground;
    }
    return bubbleColorRole() == ShadThemeType::Primary ? ShadThemeType::PrimaryForeground : ShadThemeType::Foreground;
}

ShadThemeType::ThemeColor ShadChatBubblePrivate::bubbleColorRole() const
{
    return (_role == ShadChatType::User && !usesMarkdown()) ? ShadThemeType::Primary : ShadThemeType::Muted;
}

QFont ShadChatBubblePrivate::captionFont() const
{
    Q_Q(const ShadChatBubble);
    QFont font = q->font();
    font.setPixelSize(kCaptionPixelSize);
    font.setWeight(QFont::Normal);
    return font;
}

int ShadChatBubblePrivate::naturalTextWidth(int limit) const
{
    const QFont font = _textLabel->font();
    const QStringList lines = _text.split(QLatin1Char('\n'));
    int width = 0;
    for (const QString& line : lines)
    {
        width = qMax(width, ShadStyleHelper::textWidth(font, line));
        if (width >= limit)
        {
            return limit;
        }
    }
    return width;
}

int ShadChatBubblePrivate::naturalMarkdownWidth(int limit) const
{
    int width = 0;
    const QList<QWidget*> segments = _markdownView->findChildren<QWidget*>(Qt::FindDirectChildrenOnly);
    for (QWidget* segment : segments)
    {
        if (segment->isHidden())
        {
            continue;
        }
        // 代码块与表格按可用宽度排版
        QTextEdit* textEdit = qobject_cast<QTextEdit*>(segment);
        if (textEdit == nullptr)
        {
            return limit;
        }
        QTextDocument* document = textEdit->document();
        if (!document->rootFrame()->childFrames().isEmpty())
        {
            return limit;
        }
        const qreal oldWidth = document->textWidth();
        document->setTextWidth(-1);
        const int idealWidth = qCeil(document->idealWidth());
        document->setTextWidth(oldWidth);
        width = qMax(width, idealWidth);
        if (width >= limit)
        {
            return limit;
        }
    }
    return width;
}

ShadChatBubblePrivate::Layout ShadChatBubblePrivate::computeLayout(int width) const
{
    const int available = qMax(0, width);
    const auto cached = _layoutCache.constFind(available);
    if (cached != _layoutCache.constEnd())
    {
        return cached.value();
    }
    Layout layout;
    if (isSystem())
    {
        if (!_text.isEmpty())
        {
            const int contentWidth = qMax(1, naturalTextWidth(qMax(1, available)));
            layout.content = QRect((available - contentWidth) / 2, 0, contentWidth, _textLabel->heightForWidth(contentWidth));
            layout.height = layout.content.height();
        }
    }
    else
    {
        const int space = avatarSpace();
        const int columnWidth = qMax(0, available - space);
        const int columnLeft = isEndAligned() ? 0 : space;
        const int maxContentWidth = qMax(1, columnWidth * kMaxBubblePercent / 100 - 2 * kPaddingX);
        const QFontMetrics captionMetrics(captionFont());
        int top = 0;
        if (hasHeader())
        {
            layout.header = QRect(columnLeft, 0, columnWidth, captionMetrics.height());
            top = layout.header.height() + kHeaderGap;
        }
        const int lineHeight = QFontMetrics(_textLabel->font()).height();
        int contentWidth = 0;
        int contentHeight = lineHeight;
        if (isLoading())
        {
            const QSize spinnerSize = _spinner->sizeHint();
            contentWidth = spinnerSize.width();
            contentHeight = qMax(lineHeight, spinnerSize.height());
        }
        else if (!_text.isEmpty() && usesMarkdown())
        {
            contentWidth = qMax(1, naturalMarkdownWidth(maxContentWidth));
            contentHeight = _markdownView->heightForWidth(contentWidth);
        }
        else if (!_text.isEmpty())
        {
            contentWidth = qMax(1, naturalTextWidth(maxContentWidth));
            contentHeight = _textLabel->heightForWidth(contentWidth);
        }
        const int bubbleWidth = contentWidth + 2 * kPaddingX;
        const int bubbleLeft = isEndAligned() ? columnLeft + columnWidth - bubbleWidth : columnLeft;
        layout.bubble = QRect(bubbleLeft, top, bubbleWidth, contentHeight + 2 * kPaddingY);
        layout.content = QRect(bubbleLeft + kPaddingX, top + kPaddingY, contentWidth, contentHeight);
        int bottom = layout.bubble.y() + layout.bubble.height();
        if (_status == ShadChatType::Failed)
        {
            layout.failed = QRect(columnLeft, bottom + kFailedGap, columnWidth, qMax(captionMetrics.height(), kFailedIconSize));
            bottom = layout.failed.y() + layout.failed.height();
        }
        if (hasAvatar())
        {
            // 头像组件四周留有 kAvatarInset，向上偏移使圆形顶部与气泡顶部对齐
            const QSize avatarSize = _avatar->sizeHint();
            layout.avatar = QRect(isEndAligned() ? available - avatarSize.width() : 0, top - kAvatarInset, avatarSize.width(), avatarSize.height());
            bottom = qMax(bottom, layout.avatar.y() + layout.avatar.height());
        }
        layout.height = bottom;
    }
    if (_layoutCache.size() >= kLayoutCacheSize)
    {
        _layoutCache.clear();
    }
    _layoutCache.insert(available, layout);
    return layout;
}

void ShadChatBubblePrivate::syncContent()
{
    Q_Q(ShadChatBubble);
    if (usesMarkdown())
    {
        if (_markdownView == nullptr)
        {
            _markdownView = new ShadMarkdownView(q);
            QObject::connect(_markdownView, &ShadMarkdownView::linkActivated, q, &ShadChatBubble::linkActivated);
        }
        _textLabel->clear();
        _markdownView->setMarkdown(_text);
    }
    else
    {
        if (_markdownView != nullptr)
        {
            _markdownView->clear();
        }
        _textLabel->setText(_text);
    }
}

void ShadChatBubblePrivate::updateStyle()
{
    const ShadThemeType::ThemeColor colorRole = textColorRole();
    ShadStyleHelper::applyFont(_textLabel, isSystem() ? kCaptionPixelSize : kBodyPixelSize, QFont::Normal);
    _textLabel->setAlignment((isSystem() ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignTop);
    _textLabel->setColorRole(colorRole);
    _spinner->setColorRole(colorRole);
}

void ShadChatBubblePrivate::updateVisibility()
{
    const bool showsText = !_text.isEmpty() && !isLoading();
    _avatar->setVisible(hasAvatar());
    _spinner->setVisible(isLoading());
    _textLabel->setVisible(showsText && !usesMarkdown());
    if (_markdownView != nullptr)
    {
        _markdownView->setVisible(showsText && usesMarkdown());
    }
}

void ShadChatBubblePrivate::arrange()
{
    Q_Q(ShadChatBubble);
    const Layout layout = computeLayout(q->width());
    const Qt::LayoutDirection direction = q->layoutDirection();
    const QRect bounds = q->rect();
    if (hasAvatar())
    {
        _avatar->setGeometry(ShadStyleHelper::visualRect(direction, bounds, layout.avatar));
    }
    const QRect content = ShadStyleHelper::visualRect(direction, bounds, layout.content);
    if (isLoading())
    {
        QRect spinnerRect(QPoint(0, 0), _spinner->sizeHint());
        spinnerRect.moveCenter(content.center());
        _spinner->setGeometry(spinnerRect);
    }
    else if (usesMarkdown())
    {
        _markdownView->setGeometry(content);
    }
    else
    {
        _textLabel->setGeometry(content);
    }
}

void ShadChatBubblePrivate::relayout()
{
    Q_Q(ShadChatBubble);
    _layoutCache.clear();
    q->updateGeometry();
    arrange();
    q->update();
}
