#include "ShadRichTextHighlighter.h"

#include <QColor>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextFormat>
#include <QTextFragment>

#include "ShadDef.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

ShadRichTextHighlighter::ShadRichTextHighlighter(QTextDocument* document)
    : QSyntaxHighlighter(document)
{
}

ShadRichTextHighlighter::~ShadRichTextHighlighter()
{
}

void ShadRichTextHighlighter::setColorOpacity(qreal opacity)
{
    _colorOpacity = opacity;
}

void ShadRichTextHighlighter::highlightBlock(const QString& text)
{
    const QTextBlock block = currentBlock();
    if (block.blockFormat().intProperty(QTextFormat::BlockQuoteLevel) > 0)
    {
        QTextCharFormat quoteFormat;
        quoteFormat.setForeground(ShadStyleHelper::withAlpha(shadTheme->getColor(ShadThemeType::MutedForeground), _colorOpacity));
        setFormat(0, int(text.size()), quoteFormat);
    }
    QTextCharFormat linkFormat;
    linkFormat.setForeground(ShadStyleHelper::withAlpha(shadTheme->getColor(ShadThemeType::Primary), _colorOpacity));
    linkFormat.setFontUnderline(true);
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it)
    {
        const QTextFragment fragment = it.fragment();
        if (!fragment.isValid())
        {
            continue;
        }
        const QTextCharFormat format = fragment.charFormat();
        if (format.isAnchor() && !format.anchorHref().isEmpty())
        {
            setFormat(fragment.position() - block.position(), fragment.length(), linkFormat);
        }
    }
}
