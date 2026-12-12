#ifndef SHADTIMEPANEL_H
#define SHADTIMEPANEL_H

#include <QList>
#include <QTime>
#include <QWidget>

class QEvent;
class QPaintEvent;
class ShadButton;
class ShadTimeColumn;

// ShadTimePicker 浮层中的面板，组件库内部使用：时、分、秒三列（秒可隐藏），12 小时制时多一列上午 / 下午，列之间 1px Border 色分隔线，底部为"确定"按钮
// 列的顺序固定为"时 分 秒 上午下午"从左到右，RTL 下不镜像；页脚随布局方向镜像，确定按钮位于结束侧
// 选择任一列而其余列尚未选择时，其余列自动选择第一个可用的值；各列都有值并且时间在允许的范围内，确定按钮才可用
class ShadTimePanel : public QWidget
{
    Q_OBJECT

    public:
        explicit ShadTimePanel(QWidget* parent = nullptr);
        ~ShadTimePanel() override;

        void setSecondsVisible(bool visible);
        bool isSecondsVisible() const;

        void setFooterVisible(bool visible);

        // 分与秒的步长，取值 1 到 60，默认 1
        void setMinuteStep(int step);
        int minuteStep() const;
        void setSecondStep(int step);
        int secondStep() const;

        // 12 小时制，默认关闭
        void setHour12(bool hour12);
        bool isHour12() const;

        // 允许的时间范围，默认全天；超出范围的格禁用
        void setTimeRange(const QTime& minimum, const QTime& maximum);
        QTime minimumTime() const;
        QTime maximumTime() const;
        bool isTimeAllowed(const QTime& time) const;

        // 面板中待确定的时间，传无效时间清空选择；分与秒向下取到步长的倍数
        void setTime(const QTime& time);
        // 任一可见列未选择时返回无效时间；隐藏秒时秒为 0
        QTime time() const;

        // 各列立即滚动到选中值，未选择的列滚动到第一格
        void scrollToSelection();
        void focusFirstColumn();

    Q_SIGNALS:
        void confirmed(const QTime& time);
        void timeEdited();

    protected:
        void changeEvent(QEvent* event) override;
        void paintEvent(QPaintEvent* event) override;

    private:
        // 各列的无障碍名称与确定按钮文字，构造时与切换语言时设置
        void retranslate();
        void updatePeriodTexts();
        QList<ShadTimeColumn*> visibleColumns() const;
        // 24 小时制的小时，小时或上午 / 下午未选择时为 -1
        int selectedHour() const;
        void selectHour(int hour);
        // [first, last] 与允许的时间范围有交集
        bool isRangeAllowed(const QTime& first, const QTime& last) const;
        void updateDisabledValues();
        void onValueSelected();
        void moveFocus(ShadTimeColumn* column, int direction);
        void confirm();
        void updateConfirmButton();

        QWidget* _columnsArea{nullptr};
        QWidget* _footer{nullptr};
        ShadTimeColumn* _hourColumn{nullptr};
        ShadTimeColumn* _minuteColumn{nullptr};
        ShadTimeColumn* _secondColumn{nullptr};
        ShadTimeColumn* _periodColumn{nullptr};
        ShadButton* _confirmButton{nullptr};
        int _minuteStep{1};
        int _secondStep{1};
        bool _isHour12{false};
        QTime _minimumTime{0, 0, 0};
        QTime _maximumTime{23, 59, 59, 999};
};

#endif // SHADTIMEPANEL_H
