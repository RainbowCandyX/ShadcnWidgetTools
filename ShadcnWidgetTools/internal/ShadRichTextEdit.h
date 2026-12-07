#ifndef SHADRICHTEXTEDIT_H
#define SHADRICHTEXTEDIT_H

#include <QString>
#include <QTextEdit>
#include <QUrl>

class QContextMenuEvent;
class QMimeData;
class QMouseEvent;
class QPaintEvent;
class QWidget;

// 粘贴与拖放时丢弃图片，含表格的富文本按纯文本插入
class ShadRichTextEdit : public QTextEdit
{
    Q_OBJECT

    public:
        explicit ShadRichTextEdit(QWidget* parent = nullptr);
        ~ShadRichTextEdit() override;

        using QTextEdit::setViewportMargins;

    Q_SIGNALS:
        // 按住 Ctrl（macOS 为 Cmd）点击链接时发出
        void linkActivated(const QUrl& url);

    protected:
        void paintEvent(QPaintEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;
        bool canInsertFromMimeData(const QMimeData* source) const override;
        void insertFromMimeData(const QMimeData* source) override;

    private:
        QString _pressedAnchor;
};

#endif // SHADRICHTEXTEDIT_H
