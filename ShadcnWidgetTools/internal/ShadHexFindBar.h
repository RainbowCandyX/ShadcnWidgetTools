#ifndef SHADHEXFINDBAR_H
#define SHADHEXFINDBAR_H

#include <QByteArray>
#include <QChar>
#include <QString>
#include <QWidget>

#include "ShadIconType.h"

class QContextMenuEvent;
class QEvent;
class QKeyEvent;
class QMouseEvent;
class QObject;
class QPaintEvent;
class QWheelEvent;
class ShadButton;
class ShadInput;
class ShadSegmented;

// ShadHexView 右上角的查找栏，组件库内部使用：输入框、十六进制 / 文本模式切换、上一个、下一个与关闭按钮
class ShadHexFindBar : public QWidget
{
    Q_OBJECT

    public:
        // 卡片四周为阴影预留的透明边距
        static constexpr int kShadowMarginX = 5;
        static constexpr int kShadowMarginTop = 1;
        static constexpr int kShadowMarginBottom = 9;

        explicit ShadHexFindBar(QWidget* parent = nullptr);
        ~ShadHexFindBar() override;

        // 非十六进制字符返回 -1
        static int hexValue(QChar character);
        // 忽略空白、逗号和 0x 前缀；出现非法字符或半字节数为奇数时返回 false 且不修改 bytes
        static bool parseHex(const QString& text, QByteArray* bytes);

        // 按当前模式解析输入，十六进制模式下非法时返回 false
        bool pattern(QByteArray* bytes) const;
        // 按当前模式填入；文本模式下含控制字符或不是合法 UTF-8 时切换到十六进制模式
        void setPattern(const QByteArray& bytes);
        void setNotFound(bool notFound);
        void focusInput();

    Q_SIGNALS:
        void findRequested(bool backward);
        void closeRequested();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;
        void changeEvent(QEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void wheelEvent(QWheelEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;
        void paintEvent(QPaintEvent* event) override;

    private:
        ShadButton* createButton(ShadIconType::IconName icon);
        bool isTextMode() const;
        void updateInvalid();
        void retranslate();

        ShadInput* _input{nullptr};
        ShadSegmented* _modeSegmented{nullptr};
        ShadButton* _previousButton{nullptr};
        ShadButton* _nextButton{nullptr};
        ShadButton* _closeButton{nullptr};
        bool _isNotFound{false};
};

#endif // SHADHEXFINDBAR_H
