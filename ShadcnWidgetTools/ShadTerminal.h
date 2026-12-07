#ifndef SHADTERMINAL_H
#define SHADTERMINAL_H

#include <QAbstractScrollArea>
#include <QByteArray>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QtCore/qnamespace.h>

#include "ShadDef.h"
#include "ShadProperty.h"

class QContextMenuEvent;
class QEvent;
class QFocusEvent;
class QInputMethodEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;

class ShadTerminalPrivate;

// xterm 兼容的终端模拟器：可启动本地 shell，也可通过 write() 与 dataInput 接入自定义数据源
class SHADCN_EXPORT ShadTerminal : public QAbstractScrollArea
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadTerminal)
    Q_PROPERTY(int scrollbackLines READ getScrollbackLines WRITE setScrollbackLines)
    Q_PROPERTY(ShadTerminalType::CursorShape cursorShape READ getCursorShape WRITE setCursorShape)
    Q_PROPERTY(bool cursorBlink READ isCursorBlink WRITE setCursorBlink)
    Q_PROPERTY(int fontPixelSize READ getFontPixelSize WRITE setFontPixelSize)
    Q_PROPERTY(QString title READ getTitle NOTIFY titleChanged)

    public:
        explicit ShadTerminal(QWidget* parent = nullptr);
        ~ShadTerminal() override;

        // 输出字节交给模拟器解析，按 UTF-8 解码
        void write(const QByteArray& data);

        // program 为空时 Unix 取环境变量 SHELL（缺省 /bin/sh），Windows 取 COMSPEC；已有 shell 在运行时返回 false
        bool startShell(const QString& program = QString(), const QStringList& arguments = QStringList(), const QString& workingDirectory = QString());
        // 结束子进程，之后发出 shellFinished
        void stopShell();
        bool isShellRunning() const;
        static bool isShellSupported();

        int rows() const;
        int columns() const;

        bool hasSelection() const;
        QString selectedText() const;

        void setScrollbackLines(int lines);
        int getScrollbackLines() const;

        void setCursorShape(ShadTerminalType::CursorShape shape);
        ShadTerminalType::CursorShape getCursorShape() const;

        void setCursorBlink(bool blink);
        bool isCursorBlink() const;

        void setFontPixelSize(int pixelSize);
        int getFontPixelSize() const;

        QString getTitle() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;
        QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

    public Q_SLOTS:
        // 清屏并清空回滚，保留光标所在行
        void clear();
        void copy();
        void paste();
        void selectAll();
        void scrollToBottom();

    Q_SIGNALS:
        // 键盘输入、粘贴与对 DSR / DA 查询的应答；shell 运行时这些数据同时写入伪终端
        void dataInput(const QByteArray& data);
        void sizeChanged(int columns, int rows);
        void titleChanged(const QString& title);
        void shellFinished(int exitCode);
        void bell();

    protected:
        bool event(QEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void inputMethodEvent(QInputMethodEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;
};

#endif // SHADTERMINAL_H
