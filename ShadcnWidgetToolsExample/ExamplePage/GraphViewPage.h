#ifndef GRAPHVIEWPAGE_H
#define GRAPHVIEWPAGE_H

#include "ExampleBasePage.h"

class GraphViewPage : public ExampleBasePage
{
    Q_OBJECT

    public:
        explicit GraphViewPage(QWidget* parent = nullptr);
        ~GraphViewPage() override;
};

#endif // GRAPHVIEWPAGE_H
