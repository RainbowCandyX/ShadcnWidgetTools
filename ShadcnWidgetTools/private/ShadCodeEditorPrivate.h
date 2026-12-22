#ifndef SHADCODEEDITORPRIVATE_H
#define SHADCODEEDITORPRIVATE_H

#include <QColor>
#include <QList>
#include <QPointF>
#include <QPointer>
#include <QRect>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTextBlock>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadProperty.h"
#include "ShadStyleHelper.h"

class QEvent;
class QKeyEvent;
class QObject;
class QPainter;
class QWidget;
class ShadAutoCompletePopup;
class ShadCodeEditor;
class ShadCodeEditorDocumentLayout;
class ShadCodeEditorGutter;
class ShadCodeEditorHighlighter;
class ShadCodeFindBar;

class ShadCodeEditorPrivate
{
    SHAD_D_CREATE(ShadCodeEditor)

    public:
        ShadCodeEditorPrivate();
        ~ShadCodeEditorPrivate();

        // 1px 边框加焦点环边距，作为 QFrame 线宽
        static constexpr int kFrameInset = 1 + ShadStyleHelper::kFocusRingWidth;
        static constexpr int kPaddingX = 12;
        static constexpr int kPaddingY = 8;
        static constexpr int kFontPixelSize = 14;
        static constexpr qreal kLineHeightRatio = 1.625;
        static constexpr int kDefaultTabSize = 4;

        // muted 色，代码区与行号栏共用
        static QColor currentLineColor();

        void applyFont();
        void applyThemeColors();
        void applyTabStop();
        void updateLineHeight();
        int lineHeight() const;
        // 按整行高度绘制当前行与选区背景
        void paintLineBackgrounds(const QRect& exposed);
        // 把落在行内上下空白中的坐标移到该行文字范围内
        QPointF mapToTextLine(const QPointF& position) const;
        void updateViewportMargins();
        void updateGutterGeometry();
        // 背景跨越整行高度而基类只重绘文字范围，所以整体重绘
        void updateCurrentLine();
        void paintFrame();
        // 文档边距计入内边距，视口边距需扣除
        int documentMargin() const;

        // start 为文档中的位置
        struct Match
        {
            int start{0};
            int length{0};
        };

        static bool isReplaceKey(const QKeyEvent* event);
        // 优先于应用快捷键处理的按键
        bool isOverrideKey(const QKeyEvent* event) const;
        bool handleFindKey(const QKeyEvent* event);
        bool handleIndentKey(const QKeyEvent* event);
        static bool isCompletionKey(const QKeyEvent* event);
        void afterKeyPress(const QKeyEvent* event);
        void afterTextChange();
        void afterCursorChange();

        void ensureFindBar();
        void updateFindBarGeometry();
        void updateFindBar();
        // 用单行选区填入查找文字
        void openFindBar(bool withReplace);
        QRegularExpression findExpression() const;
        void invalidateMatches();
        void ensureMatches() const;
        // 当前选区不是匹配项时为 -1
        int currentMatchIndex() const;
        bool selectMatchFrom(int position, bool backward);
        QString replacementText(const QRegularExpression& expression, const Match& match) const;

        QString indentUnit(const QString& lineIndent) const;
        void insertNewLine();
        void indentLines(bool increase);
        void insertIndentSpaces();
        void alignClosingBracket();
        // position 为行内位置，返回文档中的位置，没有配对时为 -1
        int matchingBracket(const QTextBlock& block, int position) const;
        void updateBracketMatch();

        // 该行折叠时隐藏的行，没有可折叠的内容时返回 false
        bool foldRange(const QTextBlock& block, int* firstLine, int* lastLine) const;
        void applyFolding();
        void toggleFold(const QTextBlock& block);
        void moveCursorToVisible();
        void revealBlock(const QTextBlock& block);
        void paintFoldMarkers(QPainter* painter, const QRect& exposed) const;

        QString completionPrefix() const;
        void rebuildCompletionCandidates();
        void updateCompletion(int minimumLength);
        void hideCompletion();
        bool isCompletionVisible() const;
        bool handleCompletionKey(const QKeyEvent* event);
        void insertCompletion(const QString& word);
        void watchOutside(bool watch);
        void handleOutsideEvent(QObject* watched, QEvent* event);

        ShadCodeFindBar* _findBar{nullptr};
        QString _findText;
        QString _replaceText;
        ShadCodeEditorType::FindOptions _findOptions{ShadCodeEditorType::NoFindOption};
        mutable QList<Match> _matches;
        mutable bool _isMatchesDirty{false};
        mutable bool _isFindValid{true};
        bool _isReplaceVisible{false};

        // 文档中的位置，没有时为 -1
        int _bracketPosition{-1};
        int _matchedBracketPosition{-1};

        bool _isApplyingFolding{false};
        int _foldCount{0};

        ShadAutoCompletePopup* _completionPopup{nullptr};
        QWidget* _completionAnchor{nullptr};
        QStringList _completionWords;
        QStringList _completionCandidates;
        QStringList _shownCompletions;
        QPointer<QWidget> _watchedWindow;
        bool _isWatchingOutside{false};

        bool _isAutoIndent{true};
        bool _isIndentWithSpaces{false};
        bool _isBracketMatching{true};
        bool _isCodeFoldingEnabled{false};
        bool _isCompletionEnabled{false};

        ShadCodeEditorGutter* _gutter{nullptr};
        ShadCodeEditorHighlighter* _highlighter{nullptr};
        ShadCodeEditorDocumentLayout* _documentLayout{nullptr};
        QString _language;
        int _tabSize{kDefaultTabSize};
        bool _isLineNumbersVisible{true};
        bool _isInvalid{false};
};

#endif // SHADCODEEDITORPRIVATE_H
