#ifndef RICHTEXTEDITORPAGE_H
#define RICHTEXTEDITORPAGE_H

#include "ExampleBasePage.h"

class QWidget;

class RichTextEditorPage : public ExampleBasePage
{
    Q_OBJECT

    public:
        explicit RichTextEditorPage(QWidget* parent = nullptr);
        ~RichTextEditorPage() override;
};

#endif // RICHTEXTEDITORPAGE_H
