#ifndef SHADRICHTEXTHIGHLIGHTER_H
#define SHADRICHTEXTHIGHLIGHTER_H

#include <QString>
#include <QSyntaxHighlighter>
#include <QtGlobal>

class QTextDocument;

// 链接与引用的颜色只作用于排版，不写入文档；修改颜色后需调用 rehighlight
class ShadRichTextHighlighter : public QSyntaxHighlighter
{
    public:
        explicit ShadRichTextHighlighter(QTextDocument* document);
        ~ShadRichTextHighlighter() override;

        void setColorOpacity(qreal opacity);

    protected:
        void highlightBlock(const QString& text) override;

    private:
        qreal _colorOpacity{1.0};
};

#endif // SHADRICHTEXTHIGHLIGHTER_H
