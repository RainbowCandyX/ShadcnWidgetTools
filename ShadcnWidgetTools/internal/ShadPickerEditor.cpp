#include "ShadPickerEditor.h"

#include <QFocusEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include "ShadPickerTrigger.h"
#include "ShadStyleHelper.h"

ShadPickerEditor::ShadPickerEditor(QWidget* picker)
    : ShadInput(picker)
{
    ShadStyleHelper::setEmbedded(this, true);
    hide();
    connect(this, &QLineEdit::editingFinished, this, [this]()
    {
        if (hasPendingText())
        {
            Q_EMIT committed(text());
        }
    });
}

ShadPickerEditor::~ShadPickerEditor()
{
}

void ShadPickerEditor::sync(bool active, bool hasLeadingIcon, const QString& text, const QString& placeholderText)
{
    QWidget* picker = parentWidget();
    setVisible(active);
    picker->setFocusProxy(active ? this : nullptr);
    if (!active)
    {
        return;
    }
    setGeometry(ShadPickerTrigger::textRect(picker, hasLeadingIcon, true));
    _syncedText = text;
    if (this->text() != text)
    {
        setText(text);
    }
    setPlaceholderText(placeholderText);
}

bool ShadPickerEditor::isActive() const
{
    return !isHidden();
}

bool ShadPickerEditor::hasPendingText() const
{
    return text() != _syncedText;
}

void ShadPickerEditor::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Down)
    {
        Q_EMIT popupRequested();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape && hasPendingText())
    {
        setText(_syncedText);
        event->accept();
        return;
    }
    ShadInput::keyPressEvent(event);
}

void ShadPickerEditor::focusInEvent(QFocusEvent* event)
{
    ShadInput::focusInEvent(event);
    parentWidget()->update();
}

void ShadPickerEditor::focusOutEvent(QFocusEvent* event)
{
    ShadInput::focusOutEvent(event);
    parentWidget()->update();
}
