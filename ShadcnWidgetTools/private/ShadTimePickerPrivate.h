#ifndef SHADTIMEPICKERPRIVATE_H
#define SHADTIMEPICKERPRIVATE_H

#include <QString>
#include <QTime>

#include "ShadProperty.h"

class ShadPickerEditor;
class ShadPopover;
class ShadTimePanel;
class ShadTimePicker;
class ShadTransition;

class ShadTimePickerPrivate
{
    SHAD_D_CREATE(ShadTimePicker)

    public:
        ShadTimePickerPrivate();
        ~ShadTimePickerPrivate();

        QString effectiveFormat() const;
        QString displayText() const;
        // 按需创建输入框并同步状态
        void updateEditor();
        // 解析键入的文字，无法解析时恢复原值
        void commitText(const QString& text);

        ShadPickerEditor* _editor{nullptr};
        bool _isEditable{false};
        bool _isHour12{false};
        ShadPopover* _popover{nullptr};
        ShadTimePanel* _panel{nullptr};
        ShadTransition* _hoverTransition{nullptr};
        QTime _time;
        QString _placeholderText;
        QString _displayFormat;
        bool _isSecondsVisible{true};
        bool _isClockIconVisible{false};
        bool _isChevronVisible{false};
        bool _isFocusVisible{false};
};

#endif // SHADTIMEPICKERPRIVATE_H
