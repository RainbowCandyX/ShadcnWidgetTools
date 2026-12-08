#ifndef SHADJSONVIEWPRIVATE_H
#define SHADJSONVIEWPRIVATE_H

#include <QJsonValue>
#include <QList>
#include <QPoint>
#include <QRect>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QtGlobal>

#include "ShadProperty.h"
#include "ShadStyleHelper.h"

class QAction;
class QPainter;
class QTimer;
class ShadButton;
class ShadDropdownMenu;
class ShadJsonEditor;
class ShadJsonView;

class ShadJsonViewPrivate
{
    SHAD_D_CREATE(ShadJsonView)

    public:
        ShadJsonViewPrivate();
        ~ShadJsonViewPrivate();

        static constexpr int kFrameInset = 1 + ShadStyleHelper::kFocusRingWidth;
        static constexpr int kPaddingX = 8;
        static constexpr int kPaddingY = 8;
        static constexpr int kFontPixelSize = 13;
        static constexpr int kRowPaddingY = 3;
        static constexpr int kChevronWidth = 18;
        static constexpr int kChevronSize = 14;
        static constexpr int kRowRadius = 4;
        static constexpr int kCountGap = 8;
        static constexpr int kDefaultWidth = 480;
        static constexpr int kDefaultHeight = 320;
        static constexpr int kMinHeight = 80;
        static constexpr int kEditorInset = 4;
        static constexpr int kLineEditMargin = 2;
        static constexpr int kEditorMinChars = 16;
        static constexpr int kMaxUndoSteps = 100;
        static constexpr int kCopyButtonOutset = 4;
        static constexpr int kCopiedResetMs = 2000;

        enum class Kind
        {
            Object = 0,
            Array,
            String,
            Number,
            Bool,
            Null,
        };

        // 节点按先序存放，子树紧跟在节点之后
        struct Node
        {
            QString key;
            QJsonValue value;
            int parent{-1};
            int indexInParent{0};
            int childCount{0};
            int subtreeSize{0};
            int depth{0};
            int units{0};
            Kind kind{Kind::Null};
            bool hasKey{false};
            bool isLast{true};
            bool isExpanded{false};
        };

        struct Row
        {
            int node{-1};
            bool isClosing{false};
        };

        enum class EditField
        {
            None = 0,
            Key,
            Value,
        };

        // 重建节点前记录的展开状态、当前项与滚动位置，节点用 pathKey 对应
        struct ViewState
        {
            QSet<QString> expandedKeys;
            QString currentKey;
            QString currentPath;
            int scrollX{0};
            int scrollY{0};
            bool hasCurrent{false};
        };

        void applyFont();
        void updateMetrics();
        void paintFrame();
        void paintRows(QPainter* painter, const QRect& clipRect);

        void load(const QJsonValue& value);
        int appendNode(const QJsonValue& value, int parent, int depth, const QString& key, bool hasKey, int indexInParent, bool isLast);
        void applyExpandDepth(int depth);
        void rebuildRows();
        void updateScrollBars();
        void refresh();
        void relayout();

        QString pathKey(int node) const;
        QStringList pathKeys() const;
        ViewState captureState(int skipNode) const;
        void applyRoot(const QJsonValue& root, const ViewState& state);
        QJsonValue replaceNode(int node, const QJsonValue& value) const;
        void pushUndo();
        void setNodeValue(int node, const QJsonValue& value);
        void renameNode(int node, const QString& key);
        void removeNode(int node);
        int insertTarget() const;
        void addChild(const QJsonValue& initial);
        void restoreHistory(bool isUndo);

        EditField editFieldAt(int row, const QPoint& viewportPos) const;
        qreal segmentX(int node, EditField field) const;
        int rowOfNode(int node) const;
        void beginEdit(int node, EditField field);
        void commitEdit();
        void closeEditor();
        void setEditError(bool error);
        void updateEditorGeometry();
        void applyEditorStyle();
        void resetContextMenu();
        void updateCopyButton();
        void setCopyFeedback(bool copied);

        bool isContainerNode(int node) const;
        bool isOpen(const Node& node) const;
        bool isExpandable(int node) const;
        void toggle(int node);
        void setCurrentRow(int row);
        void moveCurrent(int step);
        void ensureRowVisible(int row);
        int rowAt(const QPoint& viewportPos) const;
        int openingRow(int row) const;
        bool isChevronHit(int row, const QPoint& viewportPos) const;
        void updateHoveredRow();
        qreal indentOf(const Node& node) const;
        QString pathOf(int node) const;
        QString valueText(int node) const;
        void showContextMenu(const QPoint& globalPos);

        QList<Node> _nodes;
        QList<Row> _rows;
        QList<QJsonValue> _undoStack;
        QList<QJsonValue> _redoStack;
        QString _placeholderText;
        QString _sourceText;
        QJsonValue _sourceValue;
        ShadButton* _copyButton{nullptr};
        QTimer* _copyResetTimer{nullptr};
        ShadDropdownMenu* _contextMenu{nullptr};
        QAction* _copyValueAction{nullptr};
        QAction* _copyPathAction{nullptr};
        QAction* _expandAllAction{nullptr};
        QAction* _collapseAllAction{nullptr};
        QAction* _addAction{nullptr};
        QAction* _addObjectAction{nullptr};
        QAction* _addArrayAction{nullptr};
        QAction* _deleteAction{nullptr};
        QAction* _undoAction{nullptr};
        QAction* _redoAction{nullptr};
        ShadJsonEditor* _editor{nullptr};
        EditField _editField{EditField::None};
        int _editNode{-1};
        bool _isEditError{false};
        bool _isReadOnly{true};
        bool _isCopyButtonVisible{false};
        qreal _charWidth{8.0};
        int _rowHeight{22};
        int _contentWidth{0};
        int _indentWidth{2};
        int _initialExpandDepth{1};
        int _currentNode{-1};
        int _currentRow{-1};
        int _hoveredRow{-1};
        bool _isFocusVisible{false};
};

#endif // SHADJSONVIEWPRIVATE_H
