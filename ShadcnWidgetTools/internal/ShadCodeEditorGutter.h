#ifndef SHADCODEEDITORGUTTER_H
#define SHADCODEEDITORGUTTER_H

#include <QTextBlock>
#include <QWidget>

class QMouseEvent;
class QPaintEvent;
class QPoint;
class ShadCodeEditor;

// ShadCodeEditor 的行号栏：行号右对齐，当前行号高亮；开启折叠时行号右侧显示折叠箭头
class ShadCodeEditorGutter : public QWidget
{
    public:
        explicit ShadCodeEditorGutter(ShadCodeEditor* editor);
        ~ShadCodeEditorGutter() override;

        int gutterWidth() const;

    protected:
        void paintEvent(QPaintEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;

    private:
        // 行号右侧到代码文字的宽度
        int trailingWidth() const;
        // 不在折叠箭头上时无效
        QTextBlock foldBlockAt(const QPoint& position) const;

        static constexpr int kLineNumberMinWidth = 24;
        static constexpr int kLineNumberGap = 12;
        static constexpr int kFoldAreaWidth = 24;
        static constexpr int kFoldIconSize = 14;

        ShadCodeEditor* _editor{nullptr};
};

#endif // SHADCODEEDITORGUTTER_H
