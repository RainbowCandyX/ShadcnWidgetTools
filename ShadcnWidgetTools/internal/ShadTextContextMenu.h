#ifndef SHADTEXTCONTEXTMENU_H
#define SHADTEXTCONTEXTMENU_H

#include <QPoint>
#include <QString>

#include <functional>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTextEdit;
class QWidget;

namespace ShadTextContextMenu
{
    // 只有复制与全选的菜单，用于自绘内容
    void show(QWidget* owner, const QPoint& globalPos, bool canCopy, bool canSelectAll, const std::function<void()>& copy, const std::function<void()>& selectAll);
    void show(QLineEdit* edit, const QPoint& globalPos);
    void show(QPlainTextEdit* edit, const QPoint& globalPos);
    void show(QTextEdit* edit, const QPoint& globalPos, const QString& link = QString());
    void show(QLabel* label, const QPoint& globalPos);

    void install(QLineEdit* edit);
    void install(QLabel* label);
} // namespace ShadTextContextMenu

#endif // SHADTEXTCONTEXTMENU_H
