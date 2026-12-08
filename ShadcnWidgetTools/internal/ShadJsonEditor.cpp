#include "ShadJsonEditor.h"

#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include "ShadTextContextMenu.h"

namespace
{
    bool isEditorKey(int key)
    {
        return key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Escape;
    }
} // namespace

ShadJsonEditor::ShadJsonEditor(QWidget* parent)
    : QLineEdit(parent)
{
    setFrame(false);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    ShadTextContextMenu::install(this);
}

ShadJsonEditor::~ShadJsonEditor()
{
}

bool ShadJsonEditor::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride && isEditorKey(static_cast<QKeyEvent*>(event)->key()))
    {
        event->accept();
        return true;
    }
    return QLineEdit::event(event);
}

void ShadJsonEditor::keyPressEvent(QKeyEvent* event)
{
    switch (event->key())
    {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            event->accept();
            Q_EMIT submitted();
            return;
        case Qt::Key_Escape:
            event->accept();
            Q_EMIT cancelled();
            return;
        default:
            break;
    }
    QLineEdit::keyPressEvent(event);
}

void ShadJsonEditor::focusOutEvent(QFocusEvent* event)
{
    QLineEdit::focusOutEvent(event);
    if (event->reason() != Qt::PopupFocusReason && event->reason() != Qt::ActiveWindowFocusReason)
    {
        Q_EMIT focusLost();
    }
}
