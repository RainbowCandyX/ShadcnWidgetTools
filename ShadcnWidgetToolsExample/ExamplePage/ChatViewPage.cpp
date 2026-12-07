#include "ChatViewPage.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <QtGlobal>

#include <initializer_list>

#include "ExampleI18n.h"
#include "ShadAvatar.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadChatBubble.h"
#include "ShadChatView.h"
#include "ShadDef.h"
#include "ShadInput.h"
#include "ShadLabel.h"

namespace
{
    constexpr int kChatViewHeight = 360;
    constexpr int kInputSpacing = 8;
    constexpr int kThinkingDelayMs = 600;
    constexpr int kStreamIntervalMs = 40;
    constexpr int kStreamChunkSize = 3;

    void setupAvatar(ShadChatBubble* bubble)
    {
        bubble->avatar()->setFallbackText(bubble->getRole() == ShadChatType::User ? QStringLiteral("CN") : QStringLiteral("AI"));
    }

    ShadChatBubble* createBubble(ShadChatType::Role role, QWidget* parent)
    {
        ShadChatBubble* bubble = new ShadChatBubble(parent);
        bubble->setRole(role);
        setupAvatar(bubble);
        return bubble;
    }

    QString replyMarkdown(const QString& prompt)
    {
        return ChatViewPage::tr("收到你的消息：**%1**\n\n这是一条模拟的流式回复，每隔几十毫秒追加一段文字：\n\n1. 先加入 Pending 状态的空气泡，显示加载指示\n2. 再用 `appendText` 逐段追加 Markdown 文字\n3. 全部追加完后把状态设为 Normal\n\n停在底部时列表自动跟随新内容，向上滚动后暂停跟随。").arg(prompt);
    }

    void streamReply(ShadChatView* chatView, const QString& prompt)
    {
        ShadChatBubble* reply = chatView->addMessage(ShadChatType::Assistant, QString(), ShadChatType::Markdown);
        setupAvatar(reply);
        reply->setStatus(ShadChatType::Pending);
        QTimer* timer = new QTimer(reply);
        timer->setInterval(kStreamIntervalMs);
        QObject::connect(timer, &QTimer::timeout, reply, [reply, timer, text = replyMarkdown(prompt), offset = qsizetype(0)]() mutable
        {
            reply->appendText(text.mid(offset, kStreamChunkSize));
            offset += kStreamChunkSize;
            if (offset >= text.size())
            {
                timer->stop();
                timer->deleteLater();
                reply->setStatus(ShadChatType::Normal);
            }
        });
        QTimer::singleShot(kThinkingDelayMs, timer, [timer]() { timer->start(); });
    }
} // namespace

ChatViewPage::ChatViewPage(QWidget* parent)
    : ExampleBasePage([] { return tr("聊天"); }, [] { return tr("ShadChatBubble 与 ShadChatView：聊天消息气泡与可自动跟随的消息列表。"); }, parent)
{
    ShadCard* bubbleCard = addSection([] { return tr("气泡"); }, [] { return tr("User 靠结束侧，Assistant 靠起始侧，System 为居中的弱化小字；可显示名称与时间、加载中、发送失败与 Markdown 内容"); });
    ShadChatBubble* systemBubble = createBubble(ShadChatType::System, this);
    ExampleI18n::bind(systemBubble, [systemBubble]() { systemBubble->setText(tr("今天 10:24")); });
    ShadChatBubble* userBubble = createBubble(ShadChatType::User, this);
    userBubble->setTimeText(QStringLiteral("10:24"));
    ExampleI18n::bind(userBubble, [userBubble]()
    {
        userBubble->setName(tr("我"));
        userBubble->setText(tr("你好，能帮我写一个 Qt 定时器的例子吗？"));
    });
    ShadChatBubble* assistantBubble = createBubble(ShadChatType::Assistant, this);
    assistantBubble->setTimeText(QStringLiteral("10:25"));
    ExampleI18n::bind(assistantBubble, [assistantBubble]()
    {
        assistantBubble->setName(tr("助手"));
        assistantBubble->setText(tr("当然可以，先说明思路，再给出完整代码。"));
    });
    ShadChatBubble* pendingBubble = createBubble(ShadChatType::Assistant, this);
    pendingBubble->setStatus(ShadChatType::Pending);
    ShadChatBubble* failedBubble = createBubble(ShadChatType::User, this);
    failedBubble->setStatus(ShadChatType::Failed);
    ExampleI18n::bind(failedBubble, [failedBubble]() { failedBubble->setText(tr("这条消息没有发送成功")); });
    ShadChatBubble* markdownBubble = createBubble(ShadChatType::Assistant, this);
    markdownBubble->setFormat(ShadChatType::Markdown);
    ExampleI18n::bind(markdownBubble, [markdownBubble]() { markdownBubble->setText(tr("支持 **Markdown**：\n\n- 列表与 `行内代码`\n- [链接](https://ui.shadcn.com)\n\n```cpp\nQTimer::singleShot(1000, [] { qDebug() << \"done\"; });\n```")); });
    for (ShadChatBubble* bubble : {systemBubble, userBubble, assistantBubble, pendingBubble, failedBubble, markdownBubble})
    {
        addStretchItem(bubbleCard, bubble);
    }

    ShadCard* chatCard = addSection([] { return tr("消息列表"); }, [] { return tr("停在底部时自动跟随新内容，向上滚动后暂停跟随；发送后模拟一条流式 Markdown 回复"); });
    ShadChatView* chatView = new ShadChatView(this);
    chatView->setFixedHeight(kChatViewHeight);
    ExampleI18n::bind(chatView, [chatView]() { chatView->setEmptyText(tr("发送一条消息开始对话")); });
    chatView->addMessage(ShadChatType::System, tr("对话已开始"));
    setupAvatar(chatView->addMessage(ShadChatType::User, tr("ShadChatView 适合用来做什么？")));
    setupAvatar(chatView->addMessage(ShadChatType::Assistant, tr("适合展示**聊天记录**和 **AI 对话**：\n\n- 消息之间自动留出间距\n- 停在底部时新内容自动跟随\n- 回复可以用 Markdown 流式输出"), ShadChatType::Markdown));

    ShadInput* messageInput = new ShadInput(this);
    ExampleI18n::bind(messageInput, [messageInput]() { messageInput->setPlaceholderText(tr("输入消息，按回车发送")); });
    ShadButton* sendButton = new ShadButton(this);
    ExampleI18n::bind(sendButton, [sendButton]() { sendButton->setText(tr("发送")); });
    QWidget* inputRow = new QWidget(this);
    QHBoxLayout* inputLayout = new QHBoxLayout(inputRow);
    inputLayout->setContentsMargins(0, 0, 0, 0);
    inputLayout->setSpacing(kInputSpacing);
    inputLayout->addWidget(messageInput, 1);
    inputLayout->addWidget(sendButton);
    const auto sendMessage = [chatView, messageInput]()
    {
        const QString text = messageInput->text().trimmed();
        if (text.isEmpty())
        {
            return;
        }
        messageInput->clear();
        setupAvatar(chatView->addMessage(ShadChatType::User, text));
        streamReply(chatView, text);
    };
    connect(sendButton, &QAbstractButton::clicked, chatView, sendMessage);
    connect(messageInput, &QLineEdit::returnPressed, chatView, sendMessage);

    ShadButton* clearButton = new ShadButton(this);
    clearButton->setVariant(ShadButtonType::Outline);
    ExampleI18n::bind(clearButton, [clearButton]() { clearButton->setText(tr("清空")); });
    connect(clearButton, &QAbstractButton::clicked, chatView, &ShadChatView::clear);
    ShadLabel* countLabel = new ShadLabel(this);
    countLabel->setColorRole(ShadThemeType::MutedForeground);
    const auto updateCountLabel = [chatView, countLabel]() { countLabel->setText(tr("共 %1 条消息").arg(chatView->count())); };
    ExampleI18n::bind(countLabel, updateCountLabel);
    connect(chatView, &ShadChatView::countChanged, countLabel, updateCountLabel);

    addStretchItem(chatCard, chatView);
    addStretchItem(chatCard, inputRow);
    addRow(chatCard, {clearButton, countLabel});
}

ChatViewPage::~ChatViewPage()
{
}
