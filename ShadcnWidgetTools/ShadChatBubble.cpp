#include "ShadChatBubble.h"

#include <QColor>
#include <QEvent>
#include <QFont>
#include <QIcon>
#include <QPaintEvent>
#include <QPainter>
#include <QRect>
#include <QRectF>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadAvatar.h"
#include "ShadChatBubblePrivate.h"
#include "ShadIconType.h"
#include "ShadLabel.h"
#include "ShadMarkdownView.h"
#include "ShadSpinner.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

ShadChatBubble::ShadChatBubble(QWidget* parent)
    : QWidget(parent), d_ptr(new ShadChatBubblePrivate())
{
    Q_D(ShadChatBubble);
    d->q_ptr = this;
    QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    d->_avatar = new ShadAvatar(this);
    d->_avatar->setAvatarSize(ShadAvatarType::Medium);
    d->_textLabel = new ShadLabel(this);
    d->_textLabel->setTextFormat(Qt::PlainText);
    d->_textLabel->setWordWrap(true);
    d->_textLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    d->_spinner = new ShadSpinner(this);
    d->updateStyle();
    d->syncContent();
    d->updateVisibility();
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
}

ShadChatBubble::ShadChatBubble(ShadChatType::Role role, const QString& text, QWidget* parent)
    : ShadChatBubble(parent)
{
    setRole(role);
    setText(text);
}

ShadChatBubble::~ShadChatBubble()
{
}

void ShadChatBubble::setRole(ShadChatType::Role role)
{
    Q_D(ShadChatBubble);
    if (d->_role == role)
    {
        return;
    }
    const bool wasMarkdown = d->usesMarkdown();
    d->_role = role;
    if (d->usesMarkdown() != wasMarkdown)
    {
        d->syncContent();
    }
    d->updateStyle();
    d->updateVisibility();
    d->relayout();
}

ShadChatType::Role ShadChatBubble::getRole() const
{
    Q_D(const ShadChatBubble);
    return d->_role;
}

void ShadChatBubble::setFormat(ShadChatType::Format format)
{
    Q_D(ShadChatBubble);
    if (d->_format == format)
    {
        return;
    }
    const bool wasMarkdown = d->usesMarkdown();
    d->_format = format;
    if (d->usesMarkdown() != wasMarkdown)
    {
        d->syncContent();
    }
    d->updateStyle();
    d->updateVisibility();
    d->relayout();
}

ShadChatType::Format ShadChatBubble::getFormat() const
{
    Q_D(const ShadChatBubble);
    return d->_format;
}

void ShadChatBubble::setStatus(ShadChatType::Status status)
{
    Q_D(ShadChatBubble);
    if (d->_status == status)
    {
        return;
    }
    d->_status = status;
    d->updateVisibility();
    d->relayout();
}

ShadChatType::Status ShadChatBubble::getStatus() const
{
    Q_D(const ShadChatBubble);
    return d->_status;
}

void ShadChatBubble::setText(const QString& text)
{
    Q_D(ShadChatBubble);
    if (d->_text == text)
    {
        return;
    }
    d->_text = text;
    d->syncContent();
    d->updateVisibility();
    d->relayout();
}

QString ShadChatBubble::getText() const
{
    Q_D(const ShadChatBubble);
    return d->_text;
}

void ShadChatBubble::appendText(const QString& text)
{
    Q_D(ShadChatBubble);
    if (text.isEmpty())
    {
        return;
    }
    d->_text += text;
    if (d->usesMarkdown())
    {
        d->_markdownView->appendMarkdown(text);
    }
    else
    {
        d->_textLabel->setText(d->_text);
    }
    d->updateVisibility();
    d->relayout();
}

void ShadChatBubble::setName(const QString& name)
{
    Q_D(ShadChatBubble);
    if (d->_name == name)
    {
        return;
    }
    d->_name = name;
    d->relayout();
}

QString ShadChatBubble::getName() const
{
    Q_D(const ShadChatBubble);
    return d->_name;
}

void ShadChatBubble::setTimeText(const QString& timeText)
{
    Q_D(ShadChatBubble);
    if (d->_timeText == timeText)
    {
        return;
    }
    d->_timeText = timeText;
    d->relayout();
}

QString ShadChatBubble::getTimeText() const
{
    Q_D(const ShadChatBubble);
    return d->_timeText;
}

void ShadChatBubble::setAvatarVisible(bool visible)
{
    Q_D(ShadChatBubble);
    if (d->_isAvatarVisible == visible)
    {
        return;
    }
    d->_isAvatarVisible = visible;
    d->updateVisibility();
    d->relayout();
}

bool ShadChatBubble::isAvatarVisible() const
{
    Q_D(const ShadChatBubble);
    return d->_isAvatarVisible;
}

ShadAvatar* ShadChatBubble::avatar() const
{
    Q_D(const ShadChatBubble);
    return d->_avatar;
}

bool ShadChatBubble::hasHeightForWidth() const
{
    return true;
}

int ShadChatBubble::heightForWidth(int width) const
{
    Q_D(const ShadChatBubble);
    return d->computeLayout(width).height;
}

QSize ShadChatBubble::sizeHint() const
{
    return QSize(ShadChatBubblePrivate::kDefaultWidth, heightForWidth(ShadChatBubblePrivate::kDefaultWidth));
}

QSize ShadChatBubble::minimumSizeHint() const
{
    Q_D(const ShadChatBubble);
    return QSize(d->avatarSpace() + 2 * ShadChatBubblePrivate::kPaddingX, 0);
}

bool ShadChatBubble::event(QEvent* event)
{
    if (event->type() == QEvent::LayoutRequest)
    {
        Q_D(ShadChatBubble);
        d->relayout();
    }
    return QWidget::event(event);
}

void ShadChatBubble::changeEvent(QEvent* event)
{
    Q_D(ShadChatBubble);
    if (event->type() == QEvent::FontChange)
    {
        d->relayout();
    }
    else if (event->type() == QEvent::LayoutDirectionChange)
    {
        d->arrange();
        update();
    }
    else if (event->type() == QEvent::EnabledChange || event->type() == QEvent::LanguageChange)
    {
        update();
    }
    QWidget::changeEvent(event);
}

void ShadChatBubble::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadChatBubble);
    QWidget::resizeEvent(event);
    d->arrange();
}

void ShadChatBubble::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    Q_D(ShadChatBubble);
    using namespace ShadStyleHelper;
    if (d->isSystem())
    {
        return;
    }
    const ShadChatBubblePrivate::Layout layout = d->computeLayout(width());
    const Qt::LayoutDirection direction = layoutDirection();
    const QRect bounds = rect();
    const QFont captionFont = d->captionFont();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setOpacity(isEnabled() ? 1.0 : kDisabledOpacity);
    fillRoundedRect(&painter, QRectF(visualRect(direction, bounds, layout.bubble)), shadTheme->getRadius(ShadThemeType::Large), shadTheme->getColor(d->bubbleColorRole()));
    if (d->hasHeader())
    {
        const int timeWidth = textWidth(captionFont, d->_timeText);
        const int spacing = (!d->_name.isEmpty() && !d->_timeText.isEmpty()) ? ShadChatBubblePrivate::kHeaderSpacing : 0;
        const QString name = elideText(captionFont, d->_name, qMax(0, layout.header.width() - spacing - timeWidth));
        const int nameWidth = textWidth(captionFont, name);
        const int totalWidth = nameWidth + spacing + timeWidth;
        const int left = d->isEndAligned() ? layout.header.x() + layout.header.width() - totalWidth : layout.header.x();
        const Qt::Alignment alignment = visualAlignment(direction, Qt::AlignLeft | Qt::AlignVCenter);
        painter.setFont(captionFont);
        painter.setPen(shadTheme->getColor(ShadThemeType::MutedForeground));
        painter.drawText(visualRect(direction, bounds, QRect(left, layout.header.y(), nameWidth, layout.header.height())), alignment, name);
        painter.drawText(visualRect(direction, bounds, QRect(left + nameWidth + spacing, layout.header.y(), timeWidth, layout.header.height())), alignment, d->_timeText);
    }
    if (d->_status == ShadChatType::Failed)
    {
        const Qt::Alignment alignment = (d->isEndAligned() ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter;
        drawIconText(&painter, QRectF(visualRect(direction, bounds, layout.failed)), ShadIconType::CircleAlert, QIcon(), tr("发送失败"), captionFont, shadTheme->getColor(ShadThemeType::Destructive), ShadChatBubblePrivate::kFailedIconGap, alignment, ShadChatBubblePrivate::kFailedIconSize, 0.0, direction);
    }
}
