#ifndef SHADCODEFINDBAR_H
#define SHADCODEFINDBAR_H

#include <QString>
#include <QWidget>

#include "ShadDef.h"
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
class ShadLabel;
class ShadToggle;

// ShadCodeEditor 的查找替换栏，只负责输入与显示，不对外导出
class ShadCodeFindBar : public QWidget
{
    Q_OBJECT

    public:
        // 卡片四周为阴影预留的透明边距
        static constexpr int kShadowMarginX = 5;
        static constexpr int kShadowMarginTop = 1;
        static constexpr int kShadowMarginBottom = 9;

        explicit ShadCodeFindBar(QWidget* parent = nullptr);
        ~ShadCodeFindBar() override;

        // 下面的设置函数不发出信号
        void setFindText(const QString& text);
        void setReplaceText(const QString& text);
        void setFindOptions(ShadCodeEditorType::FindOptions options);
        void setReplaceVisible(bool visible);
        void setReplaceAllowed(bool allowed);
        // current 从 0 开始，-1 表示当前选区不是匹配项
        void setResult(int current, int count, bool isValid);
        void focusFindInput();

    Q_SIGNALS:
        void findTextChanged(const QString& text);
        void replaceTextChanged(const QString& text);
        void findOptionsChanged(ShadCodeEditorType::FindOptions options);
        void replaceVisibleChanged(bool visible);
        void findRequested(bool backward);
        void replaceRequested();
        void replaceAllRequested();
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
        ShadToggle* createToggle(ShadIconType::IconName icon);
        ShadCodeEditorType::FindOptions findOptions() const;
        void updateReplaceRow();
        void updateResultText();
        void retranslate();

        ShadButton* _expandButton{nullptr};
        ShadInput* _findInput{nullptr};
        ShadLabel* _resultLabel{nullptr};
        ShadToggle* _caseToggle{nullptr};
        ShadToggle* _wordToggle{nullptr};
        ShadToggle* _regexToggle{nullptr};
        ShadButton* _previousButton{nullptr};
        ShadButton* _nextButton{nullptr};
        ShadButton* _closeButton{nullptr};
        QWidget* _replaceRow{nullptr};
        ShadInput* _replaceInput{nullptr};
        ShadButton* _replaceButton{nullptr};
        ShadButton* _replaceAllButton{nullptr};
        int _currentMatch{-1};
        int _matchCount{0};
        bool _isValid{true};
        bool _isReplaceVisible{false};
        bool _isReplaceAllowed{true};
};

#endif // SHADCODEFINDBAR_H
