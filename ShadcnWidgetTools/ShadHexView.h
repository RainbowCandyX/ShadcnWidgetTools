#ifndef SHADHEXVIEW_H
#define SHADHEXVIEW_H

#include <QAbstractScrollArea>
#include <QByteArray>
#include <QSize>
#include <QString>
#include <QtGlobal>

#include "ShadProperty.h"

class QContextMenuEvent;
class QEvent;
class QFocusEvent;
class QIODevice;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;
class QWheelEvent;

class ShadHexViewPrivate;

class SHADCN_EXPORT ShadHexView : public QAbstractScrollArea
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadHexView)
    Q_PROPERTY(int bytesPerRow READ getBytesPerRow WRITE setBytesPerRow NOTIFY bytesPerRowChanged)
    Q_PROPERTY(bool asciiVisible READ isAsciiVisible WRITE setAsciiVisible)
    Q_PROPERTY(QString placeholderText READ getPlaceholderText WRITE setPlaceholderText)
    Q_PROPERTY(qint64 cursorOffset READ getCursorOffset WRITE setCursorOffset NOTIFY cursorOffsetChanged)

    public:
        explicit ShadHexView(QWidget* parent = nullptr);
        ~ShadHexView() override;

        void setData(const QByteArray& data);
        // 数据源为设备时返回空
        QByteArray getData() const;
        // 不接管所有权；设备必须已打开、可读且支持随机访问，否则返回 false 并保留原内容；只读取可见区域，读取时会移动设备的读写位置
        bool setDevice(QIODevice* device);
        QIODevice* getDevice() const;
        qint64 size() const;

        // 范围 1 到 64，默认 16；用户拖动十六进制栏右侧的分隔线也会改变该值
        void setBytesPerRow(int count);
        int getBytesPerRow() const;

        void setAsciiVisible(bool visible);
        bool isAsciiVisible() const;

        void setPlaceholderText(const QString& text);
        QString getPlaceholderText() const;

        // 没有光标时为 -1
        void setCursorOffset(qint64 offset);
        qint64 getCursorOffset() const;

        // length 不大于 0 时清除选区
        void setSelection(qint64 start, qint64 length);
        qint64 selectionStart() const;
        qint64 selectionLength() const;
        bool hasSelection() const;
        // 最多返回 4 MiB，超出部分截断
        QByteArray selectedData() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        void goTo(qint64 offset);
        void selectAll();
        void clearSelection();
        void copyHex();
        void copyText();
        void clear();
        // 设备的内容或大小变化后调用
        void refresh();

    Q_SIGNALS:
        void bytesPerRowChanged(int count);
        void cursorOffsetChanged(qint64 offset);
        void selectionChanged(qint64 start, qint64 length);

    protected:
        bool event(QEvent* event) override;
        bool viewportEvent(QEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void scrollContentsBy(int dx, int dy) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void wheelEvent(QWheelEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;
};

#endif // SHADHEXVIEW_H
