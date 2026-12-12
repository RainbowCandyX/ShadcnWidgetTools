#ifndef SHADDATETIMEPICKER_H
#define SHADDATETIMEPICKER_H

#include <QDate>
#include <QDateTime>
#include <QSize>
#include <QString>
#include <QTime>
#include <QWidget>

#include "ShadProperty.h"

class QEnterEvent;
class QEvent;
class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;
class ShadCalendar;

class ShadDateTimePickerPrivate;

class SHADCN_EXPORT ShadDateTimePicker : public QWidget
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadDateTimePicker)
    Q_PROPERTY(QDateTime dateTime READ getDateTime WRITE setDateTime NOTIFY dateTimeChanged USER true)
    Q_PROPERTY(bool secondsVisible READ isSecondsVisible WRITE setSecondsVisible)
    Q_PROPERTY(bool nowButtonVisible READ isNowButtonVisible WRITE setNowButtonVisible)
    Q_PROPERTY(QString placeholderText READ getPlaceholderText WRITE setPlaceholderText)
    Q_PROPERTY(QString displayFormat READ getDisplayFormat WRITE setDisplayFormat)
    Q_PROPERTY(bool calendarIconVisible READ isCalendarIconVisible WRITE setCalendarIconVisible)
    Q_PROPERTY(bool chevronVisible READ isChevronVisible WRITE setChevronVisible)
    Q_PROPERTY(bool editable READ isEditable WRITE setEditable)
    Q_PROPERTY(QDate minimumDate READ getMinimumDate WRITE setMinimumDate)
    Q_PROPERTY(QDate maximumDate READ getMaximumDate WRITE setMaximumDate)
    Q_PROPERTY(QTime minimumTime READ getMinimumTime WRITE setMinimumTime)
    Q_PROPERTY(QTime maximumTime READ getMaximumTime WRITE setMaximumTime)
    Q_PROPERTY(int minuteStep READ getMinuteStep WRITE setMinuteStep)
    Q_PROPERTY(int secondStep READ getSecondStep WRITE setSecondStep)
    Q_PROPERTY(bool hour12 READ isHour12 WRITE setHour12)

    public:
        explicit ShadDateTimePicker(QWidget* parent = nullptr);
        ~ShadDateTimePicker() override;

        void setDateTime(const QDateTime& dateTime);
        QDateTime getDateTime() const;

        void setSecondsVisible(bool visible);
        bool isSecondsVisible() const;

        void setNowButtonVisible(bool visible);
        bool isNowButtonVisible() const;

        void setPlaceholderText(const QString& text);
        QString getPlaceholderText() const;

        void setDisplayFormat(const QString& format);
        QString getDisplayFormat() const;
        QString getDisplayText() const;

        void setCalendarIconVisible(bool visible);
        bool isCalendarIconVisible() const;
        void setChevronVisible(bool visible);
        bool isChevronVisible() const;

        ShadCalendar* calendar() const;

        // 可键入：可以直接键入日期时间，回车或失去焦点时按 displayFormat 解析，无法解析时恢复原值；默认关闭
        void setEditable(bool editable);
        bool isEditable() const;

        // 可选择的日期范围，转发给 calendar()
        void setMinimumDate(const QDate& date);
        QDate getMinimumDate() const;
        void setMaximumDate(const QDate& date);
        QDate getMaximumDate() const;

        // 每天允许的时间范围，默认全天
        void setMinimumTime(const QTime& time);
        QTime getMinimumTime() const;
        void setMaximumTime(const QTime& time);
        QTime getMaximumTime() const;

        // 分与秒的步长，取值 1 到 60，默认 1
        void setMinuteStep(int step);
        int getMinuteStep() const;
        void setSecondStep(int step);
        int getSecondStep() const;

        // 12 小时制，默认关闭；范围与步长只约束浮层与键入，不约束 setDateTime
        void setHour12(bool hour12);
        bool isHour12() const;

        bool isPopupVisible() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        void clear();
        void showPopup();
        void hidePopup();

    Q_SIGNALS:
        void dateTimeChanged(const QDateTime& dateTime);

    protected:
        bool event(QEvent* event) override;
        void enterEvent(QEnterEvent* event) override;
        void leaveEvent(QEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
};

#endif // SHADDATETIMEPICKER_H
