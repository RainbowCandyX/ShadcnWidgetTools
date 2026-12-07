#ifndef JSONVIEWPAGE_H
#define JSONVIEWPAGE_H

#include "ExampleBasePage.h"

class QWidget;

class JsonViewPage : public ExampleBasePage
{
    Q_OBJECT

    public:
        explicit JsonViewPage(QWidget* parent = nullptr);
        ~JsonViewPage() override;
};

#endif // JSONVIEWPAGE_H
