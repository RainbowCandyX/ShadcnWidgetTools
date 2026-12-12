#ifndef SHADPROGRESS_H
#define SHADPROGRESS_H

#include <QSize>
#include <QString>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include "ShadProperty.h"

class QEvent;
class QHideEvent;
class QPaintEvent;
class QShowEvent;

// 进度条，默认取值范围 0 到 100，数值变化带过渡动画
class ShadProgressPrivate;

class SHADCN_EXPORT ShadProgress : public QWidget
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadProgress)
    Q_PROPERTY(int value READ getValue WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(int minimum READ getMinimum WRITE setMinimum)
    Q_PROPERTY(int maximum READ getMaximum WRITE setMaximum)
    Q_PROPERTY(bool indeterminate READ isIndeterminate WRITE setIndeterminate)
    Q_PROPERTY(bool textVisible READ isTextVisible WRITE setTextVisible)
    Q_PROPERTY(QString format READ getFormat WRITE setFormat)
    Q_PROPERTY(QString text READ getText)
    Q_PROPERTY(Qt::Orientation orientation READ getOrientation WRITE setOrientation)
    Q_PROPERTY(bool invertedAppearance READ isInvertedAppearance WRITE setInvertedAppearance)

    public:
        explicit ShadProgress(QWidget* parent = nullptr);
        ~ShadProgress() override;

        // 超出范围的值会被限制到最小值与最大值之间
        void setValue(int value);
        int getValue() const;

        // 取值范围，默认 0 到 100；两者相等时为不确定态
        void setRange(int minimum, int maximum);
        void setMinimum(int minimum);
        int getMinimum() const;
        void setMaximum(int maximum);
        int getMaximum() const;

        // 不确定态：指示条循环移动，默认关闭
        void setIndeterminate(bool indeterminate);
        bool isIndeterminate() const;

        // 进度文字，默认不显示
        void setTextVisible(bool visible);
        bool isTextVisible() const;
        // 文字格式：%p 百分比，%v 当前值，%m 总步数；默认 "%p%"
        void setFormat(const QString& format);
        QString getFormat() const;
        QString getText() const;

        // 方向，默认横向
        void setOrientation(Qt::Orientation orientation);
        Qt::Orientation getOrientation() const;

        // 反向填充，默认关闭
        void setInvertedAppearance(bool inverted);
        bool isInvertedAppearance() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    Q_SIGNALS:
        void valueChanged(int value);

    protected:
        void showEvent(QShowEvent* event) override;
        void hideEvent(QHideEvent* event) override;
        void changeEvent(QEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
};

#endif // SHADPROGRESS_H
