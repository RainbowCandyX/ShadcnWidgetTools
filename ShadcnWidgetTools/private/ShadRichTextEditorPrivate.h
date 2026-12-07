#ifndef SHADRICHTEXTEDITORPRIVATE_H
#define SHADRICHTEXTEDITORPRIVATE_H

#include <QList>
#include <QString>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextListFormat>
#include <QUrl>

#include "ShadProperty.h"
#include "ShadStyleHelper.h"

class QAction;
class ShadDropdownMenu;
class ShadRichTextEdit;
class ShadRichTextEditor;
class ShadRichTextHighlighter;
class ShadToolbar;

class ShadRichTextEditorPrivate
{
    SHAD_D_CREATE(ShadRichTextEditor)

    public:
        ShadRichTextEditorPrivate();
        ~ShadRichTextEditorPrivate();

        static constexpr int kFrameInset = 1 + ShadStyleHelper::kFocusRingWidth;
        static constexpr int kSeparatorWidth = 1;
        static constexpr int kPaddingX = 12;
        static constexpr int kPaddingY = 8;
        static constexpr int kFontPixelSize = 14;
        static constexpr int kDefaultWidth = 560;
        static constexpr int kDefaultHeight = 280;
        static constexpr int kMinEditHeight = 64;
        static constexpr int kQuoteIndent = 16;
        static constexpr int kMaxHeadingLevel = 3;

        void setupToolbar();
        void retranslate();
        void applyThemeColors();
        void paintFrame();

        void syncFormatActions();
        void updateActionStates();

        QList<QTextBlock> selectedBlocks(const QTextCursor& cursor) const;
        QTextCursor linkCursor(const QTextCursor& cursor) const;
        QString headingText(int level) const;

        void applyHeading(int level);
        void applyList(QTextListFormat::Style style, bool enabled);
        void applyBlockQuote(bool enabled);
        void applyLink(const QUrl& url);
        void removeLink(const QTextCursor& cursor);
        void applyClearFormat();
        void editLink();

        ShadToolbar* _toolbar{nullptr};
        ShadRichTextEdit* _edit{nullptr};
        ShadRichTextHighlighter* _highlighter{nullptr};
        ShadDropdownMenu* _headingMenu{nullptr};
        QList<QAction*> _headingActions;
        QAction* _undoAction{nullptr};
        QAction* _redoAction{nullptr};
        QAction* _boldAction{nullptr};
        QAction* _italicAction{nullptr};
        QAction* _underlineAction{nullptr};
        QAction* _strikeOutAction{nullptr};
        QAction* _bulletListAction{nullptr};
        QAction* _orderedListAction{nullptr};
        QAction* _blockQuoteAction{nullptr};
        QAction* _alignLeftAction{nullptr};
        QAction* _alignCenterAction{nullptr};
        QAction* _alignRightAction{nullptr};
        QAction* _linkAction{nullptr};
        QAction* _clearFormatAction{nullptr};
        bool _isToolbarVisible{true};
        bool _isRestyling{false};
};

#endif // SHADRICHTEXTEDITORPRIVATE_H
