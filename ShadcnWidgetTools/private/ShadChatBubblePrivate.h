#ifndef SHADCHATBUBBLEPRIVATE_H
#define SHADCHATBUBBLEPRIVATE_H

#include <QFont>
#include <QHash>
#include <QRect>
#include <QString>

#include "ShadDef.h"
#include "ShadProperty.h"

class ShadAvatar;
class ShadChatBubble;
class ShadLabel;
class ShadMarkdownView;
class ShadSpinner;

class ShadChatBubblePrivate
{
    SHAD_D_CREATE(ShadChatBubble)

    public:
        ShadChatBubblePrivate();
        ~ShadChatBubblePrivate();

        static constexpr int kPaddingX = 12;
        static constexpr int kPaddingY = 8;
        static constexpr int kMaxBubblePercent = 80;
        static constexpr int kAvatarInset = 2;
        static constexpr int kAvatarGap = 8;
        static constexpr int kHeaderGap = 4;
        static constexpr int kHeaderSpacing = 8;
        static constexpr int kFailedGap = 4;
        static constexpr int kFailedIconSize = 14;
        static constexpr int kFailedIconGap = 4;
        static constexpr int kBodyPixelSize = 14;
        static constexpr int kCaptionPixelSize = 12;
        static constexpr int kDefaultWidth = 480;
        static constexpr int kLayoutCacheSize = 8;

        // 均为 LTR 逻辑坐标，使用时按布局方向镜像
        struct Layout
        {
            QRect avatar;
            QRect header;
            QRect bubble;
            QRect content;
            QRect failed;
            int height{0};
        };

        bool isSystem() const;
        bool isEndAligned() const;
        bool usesMarkdown() const;
        bool isLoading() const;
        bool hasAvatar() const;
        bool hasHeader() const;
        int avatarSpace() const;
        ShadThemeType::ThemeColor textColorRole() const;
        ShadThemeType::ThemeColor bubbleColorRole() const;
        QFont captionFont() const;

        int naturalTextWidth(int limit) const;
        int naturalMarkdownWidth(int limit) const;
        Layout computeLayout(int width) const;

        void syncContent();
        void updateStyle();
        void updateVisibility();
        void arrange();
        void relayout();

        ShadChatType::Role _role{ShadChatType::User};
        ShadChatType::Format _format{ShadChatType::PlainText};
        ShadChatType::Status _status{ShadChatType::Normal};
        QString _text;
        QString _name;
        QString _timeText;
        ShadAvatar* _avatar{nullptr};
        ShadLabel* _textLabel{nullptr};
        ShadMarkdownView* _markdownView{nullptr};
        ShadSpinner* _spinner{nullptr};
        mutable QHash<int, Layout> _layoutCache;
        bool _isAvatarVisible{true};
};

#endif // SHADCHATBUBBLEPRIVATE_H
