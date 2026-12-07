#ifndef SHADCHATVIEW_H
#define SHADCHATVIEW_H

#include <QString>

#include "ShadDef.h"
#include "ShadProperty.h"
#include "ShadScrollArea.h"

class QWidget;
class ShadChatBubble;
class ShadChatViewPrivate;

// 纵向排列的消息列表，背景透明；停在底部时新内容自动跟随，向上滚动后暂停跟随
// 新增到末尾的 User 消息总是滚动到底部
class SHADCN_EXPORT ShadChatView : public ShadScrollArea
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadChatView)
    Q_PROPERTY(bool autoScroll READ isAutoScroll WRITE setAutoScroll)
    Q_PROPERTY(int spacing READ getSpacing WRITE setSpacing)
    Q_PROPERTY(QString emptyText READ getEmptyText WRITE setEmptyText)

    public:
        explicit ShadChatView(QWidget* parent = nullptr);
        ~ShadChatView() override;

        ShadChatBubble* addMessage(ShadChatType::Role role, const QString& text, ShadChatType::Format format = ShadChatType::PlainText);
        // 接管气泡的所有权
        void addBubble(ShadChatBubble* bubble);
        void insertBubble(int index, ShadChatBubble* bubble);
        void removeMessage(int index);
        ShadChatBubble* bubbleAt(int index) const;
        int count() const;

        void setAutoScroll(bool autoScroll);
        bool isAutoScroll() const;

        void setSpacing(int spacing);
        int getSpacing() const;

        void setEmptyText(const QString& text);
        QString getEmptyText() const;

    public Q_SLOTS:
        void clear();
        void scrollToBottom();

    Q_SIGNALS:
        void countChanged(int count);
};

#endif // SHADCHATVIEW_H
