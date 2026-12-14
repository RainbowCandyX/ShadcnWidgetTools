#ifndef SHADTHEMETRANSITION_H
#define SHADTHEMETRANSITION_H

#include <QPixmap>
#include <QWidget>
#include <QtGlobal>

class QPaintEvent;
class ShadFrameAnimation;

// 主题切换动画：切换前的窗口截图覆盖在窗口之上并淡出，结束后自行销毁
class ShadThemeTransition : public QWidget
{
    Q_OBJECT

    public:
        ~ShadThemeTransition() override;

        // 在主题改变之前调用，只处理可见的普通窗口与对话框
        static void start(int duration);

    protected:
        void paintEvent(QPaintEvent* event) override;

    private:
        explicit ShadThemeTransition(QWidget* window, const QPixmap& snapshot, int duration);
        void finish();

        ShadFrameAnimation* _animation{nullptr};
        QPixmap _snapshot;
        qreal _progress{0.0};
};

#endif // SHADTHEMETRANSITION_H
