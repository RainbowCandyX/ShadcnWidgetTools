#include "ShadChatView.h"

#include <QFont>
#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <utility>

#include "ShadChatBubble.h"
#include "ShadChatViewPrivate.h"
#include "ShadLabel.h"
#include "ShadStyleHelper.h"

ShadChatView::ShadChatView(QWidget* parent)
    : ShadScrollArea(parent), d_ptr(new ShadChatViewPrivate())
{
    Q_D(ShadChatView);
    d->q_ptr = this;
    d->_container = new QWidget();
    d->_layout = new QVBoxLayout(d->_container);
    d->_layout->setContentsMargins(ShadChatViewPrivate::kContentPadding, ShadChatViewPrivate::kContentPadding, ShadChatViewPrivate::kContentPadding, ShadChatViewPrivate::kContentPadding);
    d->_layout->setSpacing(d->_spacing);
    d->_emptyLabel = new ShadLabel(d->_container);
    ShadStyleHelper::applyFont(d->_emptyLabel, ShadChatViewPrivate::kEmptyTextPixelSize, QFont::Normal);
    d->_emptyLabel->setColorRole(ShadThemeType::MutedForeground);
    d->_emptyLabel->setAlignment(Qt::AlignCenter);
    d->_emptyLabel->setWordWrap(true);
    d->_layout->addWidget(d->_emptyLabel, 1);
    d->_layout->addStretch();
    d->updateEmptyLabel();
    setWidget(d->_container);
    QScrollBar* scrollBar = verticalScrollBar();
    connect(scrollBar, &QScrollBar::valueChanged, this, [d]() { d->syncFollowing(); });
    connect(scrollBar, &QScrollBar::rangeChanged, this, [d]() { d->followRange(); });
}

ShadChatView::~ShadChatView()
{
    Q_D(ShadChatView);
    // 私有数据先于子组件释放，需提前断开依赖它的连接
    QObject::disconnect(verticalScrollBar(), &QScrollBar::valueChanged, this, nullptr);
    QObject::disconnect(verticalScrollBar(), &QScrollBar::rangeChanged, this, nullptr);
    for (ShadChatBubble* bubble : std::as_const(d->_bubbles))
    {
        QObject::disconnect(bubble, &QObject::destroyed, this, nullptr);
    }
}

ShadChatBubble* ShadChatView::addMessage(ShadChatType::Role role, const QString& text, ShadChatType::Format format)
{
    ShadChatBubble* bubble = new ShadChatBubble();
    bubble->setRole(role);
    bubble->setFormat(format);
    bubble->setText(text);
    addBubble(bubble);
    return bubble;
}

void ShadChatView::addBubble(ShadChatBubble* bubble)
{
    insertBubble(count(), bubble);
}

void ShadChatView::insertBubble(int index, ShadChatBubble* bubble)
{
    Q_D(ShadChatView);
    if (bubble == nullptr || d->_bubbles.contains(bubble))
    {
        return;
    }
    const int position = qBound(0, index, count());
    const bool isAppended = position == count();
    d->_bubbles.insert(position, bubble);
    d->_layout->insertWidget(position + 1, bubble);
    connect(bubble, &QObject::destroyed, this, [this, d, bubble]()
    {
        if (d->_bubbles.removeOne(bubble))
        {
            d->updateEmptyLabel();
            Q_EMIT countChanged(count());
        }
    });
    d->updateEmptyLabel();
    if (isAppended && bubble->getRole() == ShadChatType::User)
    {
        d->_isFollowing = true;
        QMetaObject::invokeMethod(this, [this]() { scrollToBottom(); }, Qt::QueuedConnection);
    }
    Q_EMIT countChanged(count());
}

void ShadChatView::removeMessage(int index)
{
    Q_D(ShadChatView);
    if (index < 0 || index >= count())
    {
        return;
    }
    d->releaseBubble(d->_bubbles.takeAt(index));
    d->updateEmptyLabel();
    Q_EMIT countChanged(count());
}

ShadChatBubble* ShadChatView::bubbleAt(int index) const
{
    Q_D(const ShadChatView);
    if (index < 0 || index >= count())
    {
        return nullptr;
    }
    return d->_bubbles.at(index);
}

int ShadChatView::count() const
{
    Q_D(const ShadChatView);
    return int(d->_bubbles.size());
}

void ShadChatView::setAutoScroll(bool autoScroll)
{
    Q_D(ShadChatView);
    if (d->_isAutoScroll == autoScroll)
    {
        return;
    }
    d->_isAutoScroll = autoScroll;
    if (autoScroll)
    {
        scrollToBottom();
    }
}

bool ShadChatView::isAutoScroll() const
{
    Q_D(const ShadChatView);
    return d->_isAutoScroll;
}

void ShadChatView::setSpacing(int spacing)
{
    Q_D(ShadChatView);
    const int value = qMax(0, spacing);
    if (d->_spacing == value)
    {
        return;
    }
    d->_spacing = value;
    d->_layout->setSpacing(value);
}

int ShadChatView::getSpacing() const
{
    Q_D(const ShadChatView);
    return d->_spacing;
}

void ShadChatView::setEmptyText(const QString& text)
{
    Q_D(ShadChatView);
    if (d->_emptyText == text)
    {
        return;
    }
    d->_emptyText = text;
    d->_emptyLabel->setText(text);
    d->updateEmptyLabel();
}

QString ShadChatView::getEmptyText() const
{
    Q_D(const ShadChatView);
    return d->_emptyText;
}

void ShadChatView::clear()
{
    Q_D(ShadChatView);
    if (d->_bubbles.isEmpty())
    {
        return;
    }
    const QList<ShadChatBubble*> bubbles = std::exchange(d->_bubbles, QList<ShadChatBubble*>());
    for (ShadChatBubble* bubble : bubbles)
    {
        d->releaseBubble(bubble);
    }
    d->_isFollowing = true;
    d->updateEmptyLabel();
    Q_EMIT countChanged(0);
}

void ShadChatView::scrollToBottom()
{
    Q_D(ShadChatView);
    QScrollBar* scrollBar = verticalScrollBar();
    scrollBar->setValue(scrollBar->maximum());
    d->_isFollowing = true;
}
