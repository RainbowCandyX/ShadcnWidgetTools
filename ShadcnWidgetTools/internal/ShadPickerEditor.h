#ifndef SHADPICKEREDITOR_H
#define SHADPICKEREDITOR_H

#include <QString>

#include "ShadInput.h"

class QFocusEvent;
class QKeyEvent;
class QWidget;

// 选择器触发框内的输入框，组件库内部使用，三个选择器的可键入模式共用
// 回车或失去焦点且内容有变化时发出 committed，向下键发出 popupRequested，Esc 恢复原文字
class ShadPickerEditor : public ShadInput
{
    Q_OBJECT

    public:
        explicit ShadPickerEditor(QWidget* picker);
        ~ShadPickerEditor() override;

        // active 为 false 时隐藏
        void sync(bool active, bool hasLeadingIcon, const QString& text, const QString& placeholderText);
        bool isActive() const;
        // 内容与上一次同步的文字不同
        bool hasPendingText() const;

    Q_SIGNALS:
        void committed(const QString& text);
        void popupRequested();

    protected:
        void keyPressEvent(QKeyEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;

    private:
        QString _syncedText;
};

#endif // SHADPICKEREDITOR_H
