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

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        void expandAll();
        void collapseAll();
        void expandToDepth(int depth);
        void clear();
        void copyValue();
        void copyPath();

    Q_SIGNALS:
        void parseFailed(const QString& message, int offset);
        void currentPathChanged(const QString& path);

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
