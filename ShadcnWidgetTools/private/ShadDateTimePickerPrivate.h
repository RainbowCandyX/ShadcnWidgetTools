#ifndef SHADDATETIMEPICKERPRIVATE_H
#define SHADDATETIMEPICKERPRIVATE_H

#include <QDateTime>
#include <QString>

#include "ShadProperty.h"

class ShadDateTimePanel;
class ShadDateTimePicker;
class ShadPickerEditor;
class ShadPopover;
class ShadTransition;

class ShadDateTimePickerPrivate
{
    SHAD_D_CREATE(ShadDateTimePicker)

    public:
        ShadDateTimePickerPrivate();
        ~ShadDateTimePickerPrivate();

        QString effectiveFormat() const;
        QString formatDateTime(const QDateTime& dateTime) const;
        QString displayText() const;
        QDateTime normalized(const QDateTime& dateTime) const;
        // 按需创建输入框并同步状态
        void updateEditor();
        // 解析键入的文字，无法解析时恢复原值
        void commitText(const QString& text);

        ShadPickerEditor* _editor{nullptr};
        bool _isEditable{false};
        bool _isHour12{false};
        ShadPopover* _popover{nullptr};
        ShadDateTimePanel* _panel{nullptr};
        ShadTransition* _hoverTransition{nullptr};
        QDateTime _dateTime;
        QString _placeholderText;
        QString _displayFormat;
        bool _isSecondsVisible{true};
        bool _isNowButtonVisible{true};
        bool _isCalendarIconVisible{false};
        bool _isChevronVisible{false};
        bool _isFocusVisible{false};
};

#endif // SHADDATETIMEPICKERPRIVATE_H
