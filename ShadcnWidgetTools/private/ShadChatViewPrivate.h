#ifndef SHADCHATVIEWPRIVATE_H
#define SHADCHATVIEWPRIVATE_H

#include <QList>
#include <QString>

#include "ShadProperty.h"

class QVBoxLayout;
class QWidget;
class ShadChatBubble;
class ShadChatView;
class ShadLabel;

class ShadChatViewPrivate
{
    SHAD_D_CREATE(ShadChatView)

    public:
        ShadChatViewPrivate();
        ~ShadChatViewPrivate();

        static constexpr int kContentPadding = 16;
        static constexpr int kDefaultSpacing = 16;
        static constexpr int kFollowThreshold = 4;
        static constexpr int kEmptyTextPixelSize = 14;

        void updateEmptyLabel();
        void syncFollowing();
        void followRange();
        void releaseBubble(ShadChatBubble* bubble);

        QWidget* _container{nullptr};
        QVBoxLayout* _layout{nullptr};
        ShadLabel* _emptyLabel{nullptr};
        QList<ShadChatBubble*> _bubbles;
        QString _emptyText;
        int _spacing{kDefaultSpacing};
        bool _isAutoScroll{true};
        bool _isFollowing{true};
};

#endif // SHADCHATVIEWPRIVATE_H
