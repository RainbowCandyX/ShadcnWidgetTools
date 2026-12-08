#ifndef SHADJSONEDITOR_H
#define SHADJSONEDITOR_H

#include <QLineEdit>

class QEvent;
class QFocusEvent;
class QKeyEvent;
class QWidget;

// ShadJsonView 的行内输入框，组件库内部使用；背景与边框由 ShadJsonView 自绘
class ShadJsonEditor : public QLineEdit
{
    Q_OBJECT

    public:
        explicit ShadJsonEditor(QWidget* parent = nullptr);
        ~ShadJsonEditor() override;

    Q_SIGNALS:
        void submitted();
        void cancelled();
        // 弹出菜单或窗口切换引起的失去焦点不发出
        void focusLost();

    protected:
        bool event(QEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
};

#endif // SHADJSONEDITOR_H
