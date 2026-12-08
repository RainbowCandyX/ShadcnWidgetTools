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
    Q_PROPERTY(bool readOnly READ isReadOnly WRITE setReadOnly)
    Q_PROPERTY(bool overwriteMode READ isOverwriteMode WRITE setOverwriteMode NOTIFY overwriteModeChanged)
    Q_PROPERTY(bool modified READ isModified NOTIFY modifiedChanged)
    Q_PROPERTY(bool findBarVisible READ isFindBarVisible WRITE setFindBarVisible)

    public:
        explicit ShadHexView(QWidget* parent = nullptr);
        ~ShadHexView() override;

        // 丢弃未写回的修改和撤销记录
        void setData(const QByteArray& data);
        // 数据源为设备时返回空；内存数据源返回编辑后的内容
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

        // 默认 true；可编辑的内存数据源允许光标停在末尾之后（offset == size）用于追加
        void setReadOnly(bool readOnly);
        bool isReadOnly() const;

        // 默认 true（覆盖），Insert 键切换；设备数据源始终按覆盖处理，不能插入或删除字节
        void setOverwriteMode(bool overwriteMode);
        bool isOverwriteMode() const;

        // 内存数据源：自上次 setData 或 writeChanges 以来内容被改过；设备数据源：存在未写回设备的修改
        bool isModified() const;
        // 只读时返回 false
        bool canUndo() const;
        bool canRedo() const;
        // 设备数据源把修改写回设备，设备不可写或写入失败时返回 false 并保留修改；内存数据源只清除 modified 并返回 true
        bool writeChanges();

        // 从光标处查找下一个或上一个匹配并回绕一圈，找到后选中匹配；内存数据源在返回前发出 findFinished，设备数据源分块异步查找
        void find(const QByteArray& pattern, bool backward = false);
        // 显示时把焦点放到查找栏的输入框
        void setFindBarVisible(bool visible);
        bool isFindBarVisible() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        void goTo(qint64 offset);
        void selectAll();
        void clearSelection();
        void copyHex();
        void copyText();
        void clear();
        // 设备的内容或大小变化后调用；丢弃超出新大小的修改
        void refresh();
        void undo();
        void redo();
        // 复制选区的十六进制文本后删除选区，仅内存数据源且非只读时有效
        void cut();
        // 十六进制栏按十六进制文本解析剪贴板，ASCII 栏按 UTF-8 字节写入；只读时无效
        void paste();

    Q_SIGNALS:
        void bytesPerRowChanged(int count);
        void cursorOffsetChanged(qint64 offset);
        void selectionChanged(qint64 start, qint64 length);
        void dataChanged();
        void modifiedChanged(bool modified);
        void overwriteModeChanged(bool overwriteMode);
        // 未找到或 pattern 为空时为 -1
        void findFinished(qint64 offset);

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
