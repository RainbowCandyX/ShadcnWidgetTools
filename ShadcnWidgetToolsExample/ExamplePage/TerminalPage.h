#ifndef TERMINALPAGE_H
#define TERMINALPAGE_H

#include "ExampleBasePage.h"

class QWidget;

class TerminalPage : public ExampleBasePage
{
    Q_OBJECT

    public:
        explicit TerminalPage(QWidget* parent = nullptr);
        ~TerminalPage() override;
};

#endif // TERMINALPAGE_H
