#ifndef SHADTOURCARD_H
#define SHADTOURCARD_H

#include <QRect>
#include <QSize>
#include <QString>
#include <QWidget>

class QEvent;
class QKeyEvent;
class QObject;
class QPaintEvent;
class ShadButton;
class ShadLabel;

// ShadTour 的步骤卡片，四周留出绘制阴影的透明边距
class ShadTourCard : public QWidget
{
    Q_OBJECT

    public:
        static constexpr int kShadowMargin = 12;
        static constexpr int kCardWidth = 320;

        explicit ShadTourCard(QWidget* parent);
        ~ShadTourCard() override;

        // index 从 0 开始
        void setContent(const QString& title, const QString& description, int index, int count);
        // 不含阴影边距
        QSize cardSize() const;
        QRect cardRect() const;

    Q_SIGNALS:
        void previousRequested();
        void nextRequested();
        void closeRequested();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;
        void changeEvent(QEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void paintEvent(QPaintEvent* event) override;

    private:
        bool handleKey(int key);
        void retranslate();

        ShadLabel* _titleLabel{nullptr};
        ShadLabel* _descriptionLabel{nullptr};
        ShadLabel* _stepLabel{nullptr};
        ShadButton* _closeButton{nullptr};
        ShadButton* _previousButton{nullptr};
        ShadButton* _nextButton{nullptr};
        int _index{0};
        int _count{0};
};

#endif // SHADTOURCARD_H
