#include "ShadCodeEditorHighlighter.h"

#include <QChar>
#include <QColor>
#include <QList>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QtGlobal>

#include "ShadCodeEditorBlockData.h"
#include "ShadTheme.h"

namespace
{
    bool isBracket(QChar character)
    {
        return QStringLiteral("()[]{}").contains(character);
    }

    // JSON 键按 Constant 着色，以引号开头
    bool isTextSpan(const QString& text, const ShadCodeHighlighter::Span& span)
    {
        return span.kind == ShadCodeHighlighter::TokenKind::String || span.kind == ShadCodeHighlighter::TokenKind::Comment || (span.start < text.size() && text.at(span.start) == QLatin1Char('"'));
    }

    QList<ShadCodeEditorBlockData::Bracket> collectBrackets(const QString& text, const QList<ShadCodeHighlighter::Span>& spans)
    {
        QList<ShadCodeEditorBlockData::Bracket> brackets;
        qsizetype spanIndex = 0;
        for (int position = 0; position < text.size(); ++position)
        {
            if (!isBracket(text.at(position)))
            {
                continue;
            }
            while (spanIndex < spans.size() && spans.at(spanIndex).start + spans.at(spanIndex).length <= position)
            {
                ++spanIndex;
            }
            if (spanIndex < spans.size() && spans.at(spanIndex).start <= position && isTextSpan(text, spans.at(spanIndex)))
            {
                continue;
            }
            ShadCodeEditorBlockData::Bracket bracket;
            bracket.position = position;
            bracket.character = text.at(position);
            brackets.append(bracket);
        }
        return brackets;
    }
} // namespace

ShadCodeEditorHighlighter::ShadCodeEditorHighlighter(QTextDocument* document)
    : QSyntaxHighlighter(document)
{
}

ShadCodeEditorHighlighter::~ShadCodeEditorHighlighter()
{
}

void ShadCodeEditorHighlighter::setLanguage(ShadCodeHighlighter::Language language)
{
    if (_language == language)
    {
        return;
    }
    _language = language;
    rehighlight();
}

ShadCodeHighlighter::Language ShadCodeEditorHighlighter::getLanguage() const
{
    return _language;
}

void ShadCodeEditorHighlighter::highlightBlock(const QString& text)
{
    // previousBlockState 为 -1 时按初始状态 0 解析
    int state = qMax(0, previousBlockState());
    const QList<ShadCodeHighlighter::Span> spans = ShadCodeHighlighter::highlightLine(_language, text, state);
    const bool isDark = shadTheme->isDark();
    for (const ShadCodeHighlighter::Span& span : spans)
    {
        // Plain 片段颜色无效，沿用编辑器文字颜色
        const QColor color = ShadCodeHighlighter::tokenColor(span.kind, isDark);
        if (!color.isValid())
        {
            continue;
        }
        QTextCharFormat format;
        format.setForeground(color);
        setFormat(span.start, span.length, format);
    }
    setCurrentBlockState(state);

    ShadCodeEditorBlockData* blockData = static_cast<ShadCodeEditorBlockData*>(currentBlockUserData());
    if (blockData == nullptr)
    {
        blockData = new ShadCodeEditorBlockData();
        setCurrentBlockUserData(blockData);
    }
    blockData->brackets = collectBrackets(text, spans);
}
