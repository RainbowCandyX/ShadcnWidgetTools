#ifndef SHADRICHTEXTEDITOR_H
#define SHADRICHTEXTEDITOR_H

#include <QSize>
#include <QString>
#include <QUrl>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include "ShadProperty.h"

class QEvent;
class QObject;
class QPaintEvent;
class QTextDocument;

class ShadRichTextEditorPrivate;

class SHADCN_EXPORT ShadRichTextEditor : public QWidget
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadRichTextEditor)
    Q_PROPERTY(QString placeholderText READ getPlaceholderText WRITE setPlaceholderText)
    Q_PROPERTY(bool readOnly READ isReadOnly WRITE setReadOnly)
    Q_PROPERTY(bool toolbarVisible READ isToolbarVisible WRITE setToolbarVisible)

    public:
        explicit ShadRichTextEditor(QWidget* parent = nullptr);
        ~ShadRichTextEditor() override;

        void setPlaceholderText(const QString& text);
        QString getPlaceholderText() const;

        // 只读时工具栏禁用
        void setReadOnly(bool readOnly);
        bool isReadOnly() const;

        void setToolbarVisible(bool visible);
        bool isToolbarVisible() const;

        void setHtml(const QString& html);
        QString toHtml() const;
        void setMarkdown(const QString& markdown);
        QString toMarkdown() const;
        void setPlainText(const QString& text);
        QString toPlainText() const;
        bool isEmpty() const;
        QTextDocument* document() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        void clear();
        void setBold(bool bold);
        void setItalic(bool italic);
        void setUnderline(bool underline);
        void setStrikeOut(bool strikeOut);
        // 0 为正文，1 到 3 为标题
        void setHeadingLevel(int level);
        void setBulletList(bool enabled);
        void setOrderedList(bool enabled);
        void setBlockQuote(bool enabled);
        void setTextAlignment(Qt::Alignment alignment);
        // 无选区时作用于光标所在的链接，不在链接上时插入以 URL 为文字的链接；URL 为空时移除链接
        void setLink(const QUrl& url);
        // 清除选区的文字格式与链接，并把所在段落的标题、列表与引用恢复为正文
        void clearFormat();
        void undo();
        void redo();

    Q_SIGNALS:
        void textChanged();
        // 按住 Ctrl（macOS 为 Cmd）点击链接时发出，链接不会自动打开
        void linkActivated(const QUrl& url);

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;
        void changeEvent(QEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
};

#endif // SHADRICHTEXTEDITOR_H
