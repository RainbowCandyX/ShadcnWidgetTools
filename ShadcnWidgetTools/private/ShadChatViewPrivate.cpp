#include "ShadChatViewPrivate.h"

#include <QObject>
#include <QScrollBar>
#include <QVBoxLayout>

#include "ShadChatBubble.h"
#include "ShadChatView.h"
#include "ShadLabel.h"
#include "ShadStyleHelper.h"

ShadChatViewPrivate::ShadChatViewPrivate()
{
}

ShadChatViewPrivate::~ShadChatViewPrivate()
{
}

void ShadChatViewPrivate::updateEmptyLabel()
{
    _emptyLabel->setVisible(_bubbles.isEmpty() && !_emptyText.isEmpty());
}

void ShadChatViewPrivate::syncFollowing()
{
    Q_Q(ShadChatView);
    const QScrollBar* scrollBar = q->verticalScrollBar();
    _isFollowing = scrollBar->value() >= scrollBar->maximum() - kFollowThreshold;
}

void ShadChatViewPrivate::followRange()
{
    Q_Q(ShadChatView);
    if (_isAutoScroll && _isFollowing)
    {
        QScrollBar* scrollBar = q->verticalScrollBar();
        scrollBar->setValue(scrollBar->maximum());
    }
}

void ShadChatViewPrivate::releaseBubble(ShadChatBubble* bubble)
{
    Q_Q(ShadChatView);
    QObject::disconnect(bubble, &QObject::destroyed, q, nullptr);
    ShadStyleHelper::clearFocusWithin(bubble);
    _layout->removeWidget(bubble);
    bubble->hide();
    bubble->deleteLater();
}
