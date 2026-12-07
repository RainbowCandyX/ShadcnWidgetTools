#include "ShadTerminalBackend.h"

#include <QObject>
#include <QString>
#include <QtGlobal>

ShadTerminalBackend* ShadTerminalBackend::create(QObject* parent)
{
    Q_UNUSED(parent);
    return nullptr;
}

bool ShadTerminalBackend::isSupported()
{
    return false;
}

QString ShadTerminalBackend::defaultProgram()
{
    return QString();
}
