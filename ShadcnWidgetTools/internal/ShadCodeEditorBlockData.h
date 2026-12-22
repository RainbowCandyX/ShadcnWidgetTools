#ifndef SHADCODEEDITORBLOCKDATA_H
#define SHADCODEEDITORBLOCKDATA_H

#include <QChar>
#include <QList>
#include <QTextBlock>
#include <QTextBlockUserData>

// ShadCodeEditor 每行附带的数据，由 ShadCodeEditorHighlighter 创建并更新
class ShadCodeEditorBlockData : public QTextBlockUserData
{
    public:
        struct Bracket
        {
            // 行内字符位置
            int position{0};
            QChar character;
        };

        // 尚未高亮的行返回空指针
        static ShadCodeEditorBlockData* of(const QTextBlock& block)
        {
            return static_cast<ShadCodeEditorBlockData*>(block.userData());
        }

        // 不含字符串与注释中的括号
        QList<Bracket> brackets;
        bool isFolded{false};
};

#endif // SHADCODEEDITORBLOCKDATA_H
