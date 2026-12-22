#ifndef SHADCODEEDITOR_H
#define SHADCODEEDITOR_H

#include <QPlainTextEdit>
#include <QString>
#include <QStringList>

#include "ShadDef.h"
#include "ShadProperty.h"

class QContextMenuEvent;
class QEvent;
class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QObject;
class QPaintEvent;
class QResizeEvent;
class ShadCodeEditorGutter;
class ShadCodeEditorPrivate;

// 代码编辑器：继承 QPlainTextEdit，带行号栏、语法高亮与当前行高亮，外框样式与 ShadTextarea 一致
// 行高依赖自带文档的排版，不要用 setDocument 替换文档；布局始终从左到右
// 快捷键：Ctrl+F / Cmd+F 查找，Ctrl+H / Cmd+Option+F 替换，Ctrl+Space 补全
class SHADCN_EXPORT ShadCodeEditor : public QPlainTextEdit
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadCodeEditor)
    Q_PROPERTY(QString language READ getLanguage WRITE setLanguage)
    Q_PROPERTY(int tabSize READ getTabSize WRITE setTabSize)
    Q_PROPERTY(bool lineNumbersVisible READ isLineNumbersVisible WRITE setLineNumbersVisible)
    Q_PROPERTY(bool invalid READ isInvalid WRITE setInvalid NOTIFY invalidChanged)
    Q_PROPERTY(bool autoIndent READ isAutoIndent WRITE setAutoIndent)
    Q_PROPERTY(bool indentWithSpaces READ isIndentWithSpaces WRITE setIndentWithSpaces)
    Q_PROPERTY(bool bracketMatching READ isBracketMatching WRITE setBracketMatching)
    Q_PROPERTY(bool findBarVisible READ isFindBarVisible WRITE setFindBarVisible)
    Q_PROPERTY(bool replaceVisible READ isReplaceVisible WRITE setReplaceVisible)
    Q_PROPERTY(QString findText READ getFindText WRITE setFindText)
    Q_PROPERTY(QString replaceText READ getReplaceText WRITE setReplaceText)
    Q_PROPERTY(ShadCodeEditorType::FindOptions findOptions READ getFindOptions WRITE setFindOptions)
    Q_PROPERTY(bool codeFoldingEnabled READ isCodeFoldingEnabled WRITE setCodeFoldingEnabled)
    Q_PROPERTY(bool completionEnabled READ isCompletionEnabled WRITE setCompletionEnabled)
    Q_PROPERTY(QStringList completionWords READ getCompletionWords WRITE setCompletionWords)

    public:
        explicit ShadCodeEditor(QWidget* parent = nullptr);
        explicit ShadCodeEditor(const QString& code, QWidget* parent = nullptr);
        ~ShadCodeEditor() override;

        // 语法高亮语言（bash、css、cpp、json、javascript、typescript、python 及常见别名），其他按纯文本显示
        void setLanguage(const QString& language);
        QString getLanguage() const;

        // Tab 显示宽度（空格数），默认 4
        void setTabSize(int size);
        int getTabSize() const;

        // 行号栏，默认显示
        void setLineNumbersVisible(bool visible);
        bool isLineNumbersVisible() const;

        // 错误态，边框与焦点环变为 destructive 色
        void setInvalid(bool invalid);
        bool isInvalid() const;

        // 回车继承缩进，选中多行时 Tab / Shift+Tab 整体缩进，默认开启
        void setAutoIndent(bool enabled);
        bool isAutoIndent() const;
        // 按 Tab 插入空格，默认关闭
        void setIndentWithSpaces(bool enabled);
        bool isIndentWithSpaces() const;
        // 高亮光标旁的配对括号，默认开启
        void setBracketMatching(bool enabled);
        bool isBracketMatching() const;

        // 右上角的查找栏，默认隐藏
        void setFindBarVisible(bool visible);
        bool isFindBarVisible() const;
        // 只读时不显示
        void setReplaceVisible(bool visible);
        bool isReplaceVisible() const;
        void setFindText(const QString& text);
        QString getFindText() const;
        void setReplaceText(const QString& text);
        QString getReplaceText() const;
        void setFindOptions(ShadCodeEditorType::FindOptions options);
        ShadCodeEditorType::FindOptions getFindOptions() const;
        int getMatchCount() const;

        // 按括号折叠，Python 按缩进折叠，默认关闭
        void setCodeFoldingEnabled(bool enabled);
        bool isCodeFoldingEnabled() const;
        // line 从 0 开始
        void setFolded(int line, bool folded);
        bool isFolded(int line) const;

        // 候选为语言关键字、文档中的单词与 setCompletionWords 设置的单词，默认关闭
        void setCompletionEnabled(bool enabled);
        bool isCompletionEnabled() const;
        void setCompletionWords(const QStringList& words);
        QStringList getCompletionWords() const;

        bool eventFilter(QObject* watched, QEvent* event) override;

    public Q_SLOTS:
        // 循环查找，没有匹配项时返回 false
        bool findNext();
        bool findPrevious();
        // 当前选区不是匹配项时只选中下一个
        bool replaceCurrent();
        // 返回替换的数量
        int replaceAll();
        void foldAll();
        void unfoldAll();
        // 不受 completionEnabled 限制
        void showCompletion();

    Q_SIGNALS:
        void invalidChanged();
        void completionActivated(const QString& word);

    protected:
        // paintEvent 只负责视口，外框在 event 中拦截绘制
        bool event(QEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        // 基类选区只按文字高度绘制，因此先自绘整行高度的当前行与选区背景
        void paintEvent(QPaintEvent* event) override;
        // 行内文字上下的空白不属于任何文字行，鼠标坐标先映射到文字行再交给基类
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;

    private:
        friend class ShadCodeEditorGutter;
        friend class ShadCodeEditorPrivate;
};

#endif // SHADCODEEDITOR_H
