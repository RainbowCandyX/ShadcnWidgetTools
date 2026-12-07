#ifndef CHATVIEWPAGE_H
#define CHATVIEWPAGE_H

#include "ExampleBasePage.h"

class QWidget;

class ChatViewPage : public ExampleBasePage
{
    Q_OBJECT

    public:
        explicit ChatViewPage(QWidget* parent = nullptr);
        ~ChatViewPage() override;
};

#endif // CHATVIEWPAGE_H
