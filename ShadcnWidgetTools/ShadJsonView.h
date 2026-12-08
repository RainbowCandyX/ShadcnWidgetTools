#ifndef SHADJSONVIEW_H
#define SHADJSONVIEW_H

#include <QAbstractScrollArea>
#include <QJsonValue>
#include <QSize>
#include <QString>

#include "ShadProperty.h"

class QContextMenuEvent;
class QEvent;
class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;

class ShadJsonViewPrivate;

class SHADCN_EXPORT ShadJsonView : public QAbstractScrollArea
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadJsonView)
    Q_PROPERTY(QString placeholderText READ getPlaceholderText WRITE setPlaceholderText)
    Q_PROPERTY(int indentWidth READ getIndentWidth WRITE setIndentWidth)
    Q_PROPERTY(int initialExpandDepth READ getInitialExpandDepth WRITE setInitialExpandDepth)
    Q_PROPERTY(QString currentPath READ getCurrentPath NOTIFY currentPathChanged)
    Q_PROPERTY(bool readOnly READ isReadOnly WRITE setReadOnly)
    Q_PROPERTY(bool copyButtonVisible READ isCopyButtonVisible WRITE setCopyButtonVisible)

    public:
        explicit ShadJsonView(QWidget* parent = nullptr);
        ~ShadJsonView() override;

        // 顶层必须是对象或数组；解析失败时保留原内容，返回 false 并发出 parseFailed；对象成员按键名排序显示
        bool setJson(const QString& json);
        QString getJson() const;
        void setValue(const QJsonValue& value);
        QJsonValue getValue() const;
        bool isEmpty() const;

        void setPlaceholderText(const QString& text);
        QString getPlaceholderText() const;

        // 每级缩进的字符数，默认 2
        void setIndentWidth(int width);
        int getIndentWidth() const;

        // 载入内容后展开的层数，默认 1，负数为全部展开
        void setInitialExpandDepth(int depth);
        int getInitialExpandDepth() const;

        // JSONPath 形式，例如 $.items[0].name；没有当前项时为空
        QString getCurrentPath() const;
        QJsonValue currentValue() const;

        // 默认 true；为 false 时可行内编辑值与键名、右键添加删除、撤销重做，切回只读时取消正在进行的编辑
        void setReadOnly(bool readOnly);
        bool isReadOnly() const;
        bool canUndo() const;
        bool canRedo() const;

        // 右上角的复制按钮：Ghost 样式，点击后执行 copyJson()，图标变为对勾 2 秒；默认不显示，内容为空时隐藏
        void setCopyButtonVisible(bool visible);
        bool isCopyButtonVisible() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        void expandAll();
        void collapseAll();
        void expandToDepth(int depth);
        void clear();
        void copyValue();
        void copyPath();
        // 复制全文：内容由 setJson 载入且与载入时一致时复制传入的原文，否则复制 getJson() 的结果
        void copyJson();
        void undo();
        void redo();

    Q_SIGNALS:
        void parseFailed(const QString& message, int offset);
        void currentPathChanged(const QString& path);
        // 用户编辑、撤销、重做之后发出；path 为被改节点的 JSONPath（新增时为新节点），删除时为父节点路径，撤销重做时为 "$"
        void valueEdited(const QString& path);

    protected:
        bool event(QEvent* event) override;
        bool viewportEvent(QEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void scrollContentsBy(int dx, int dy) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;
};

#endif // SHADJSONVIEW_H
