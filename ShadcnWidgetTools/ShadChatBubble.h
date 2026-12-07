#ifndef SHADCHATBUBBLE_H
#define SHADCHATBUBBLE_H

#include <QSize>
#include <QString>
#include <QUrl>
#include <QWidget>

#include "ShadDef.h"
#include "ShadProperty.h"

class QEvent;
class QPaintEvent;
class QResizeEvent;
class ShadAvatar;
class ShadChatBubblePrivate;

// 聊天消息：User 靠结束侧（Primary 底色），Assistant 靠起始侧（Muted 底色），System 为居中的一行弱化小字
// Markdown 文字颜色固定为 Foreground，User 角色的 Markdown 气泡改用 Muted 底色
class SHADCN_EXPORT ShadChatBubble : public QWidget
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadChatBubble)
    Q_PROPERTY(ShadChatType::Role role READ getRole WRITE setRole)
    Q_PROPERTY(ShadChatType::Format format READ getFormat WRITE setFormat)
    Q_PROPERTY(ShadChatType::Status status READ getStatus WRITE setStatus)
    Q_PROPERTY(QString text READ getText WRITE setText)
    Q_PROPERTY(QString name READ getName WRITE setName)
    Q_PROPERTY(QString timeText READ getTimeText WRITE setTimeText)
    Q_PROPERTY(bool avatarVisible READ isAvatarVisible WRITE setAvatarVisible)

    public:
        explicit ShadChatBubble(QWidget* parent = nullptr);
        ShadChatBubble(ShadChatType::Role role, const QString& text, QWidget* parent = nullptr);
        ~ShadChatBubble() override;

        void setRole(ShadChatType::Role role);
        ShadChatType::Role getRole() const;

        void setFormat(ShadChatType::Format format);
        ShadChatType::Format getFormat() const;

        // Pending 且没有文字时显示加载指示
        void setStatus(ShadChatType::Status status);
        ShadChatType::Status getStatus() const;

        void setText(const QString& text);
        QString getText() const;
        void appendText(const QString& text);

        void setName(const QString& name);
        QString getName() const;

        void setTimeText(const QString& timeText);
        QString getTimeText() const;

        void setAvatarVisible(bool visible);
        bool isAvatarVisible() const;

        ShadAvatar* avatar() const;

        bool hasHeightForWidth() const override;
        int heightForWidth(int width) const override;
        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    Q_SIGNALS:
        void linkActivated(const QUrl& url);

    protected:
        bool event(QEvent* event) override;
        void changeEvent(QEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
};

#endif // SHADCHATBUBBLE_H
