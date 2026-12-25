#include "ShadSingleInstance.h"

#include <QDeadlineTimer>
#include <QLocalSocket>
#include <QThread>
#include <QWidget>
#include <QtEndian>
#include <QtGlobal>

#include "ShadSingleInstancePrivate.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

ShadSingleInstance::ShadSingleInstance(const QString& name, QObject* parent)
    : QObject(parent), d_ptr(new ShadSingleInstancePrivate())
{
    Q_D(ShadSingleInstance);
    d->q_ptr = this;
    d->_name = name;
    d->_key = ShadSingleInstancePrivate::createKey(name);
    d->_isPrimary = d->acquireLock();
    if (d->_lockFile)
    {
        d->startServer();
    }
}

ShadSingleInstance::~ShadSingleInstance()
{
}

QString ShadSingleInstance::getName() const
{
    Q_D(const ShadSingleInstance);
    return d->_name;
}

bool ShadSingleInstance::isPrimary() const
{
    Q_D(const ShadSingleInstance);
    return d->_isPrimary;
}

void ShadSingleInstance::setActivationWindow(QWidget* window)
{
    Q_D(ShadSingleInstance);
    d->_activationWindow = window;
}

QWidget* ShadSingleInstance::getActivationWindow() const
{
    Q_D(const ShadSingleInstance);
    return d->_activationWindow.data();
}

bool ShadSingleInstance::sendMessage(const QByteArray& message, int timeoutMs)
{
    Q_D(ShadSingleInstance);
    if (d->_isPrimary)
    {
        qWarning("ShadSingleInstance::sendMessage 只能由后启动的实例调用");
        return false;
    }
    if (message.size() > ShadSingleInstancePrivate::kMaxMessageSize)
    {
        qWarning("发送给首个实例的消息超过 %d 字节，已忽略", ShadSingleInstancePrivate::kMaxMessageSize);
        return false;
    }
#ifdef Q_OS_WIN
    AllowSetForegroundWindow(ASFW_ANY);
#endif

    const QDeadlineTimer deadline(qMax(0, timeoutMs));
    QLocalSocket socket;
    socket.connectToServer(d->_key);
    while (!socket.waitForConnected(static_cast<int>(deadline.remainingTime())))
    {
        if (deadline.hasExpired())
        {
            qWarning("连接首个实例失败: %ls", qUtf16Printable(socket.errorString()));
            return false;
        }
        QThread::msleep(ShadSingleInstancePrivate::kRetryIntervalMs);
        socket.abort();
        socket.connectToServer(d->_key);
    }

    QByteArray packet(ShadSingleInstancePrivate::kHeaderSize, '\0');
    qToBigEndian(static_cast<quint32>(message.size()), packet.data());
    packet.append(message);
    socket.write(packet);
    while (socket.bytesAvailable() == 0)
    {
        if (!socket.waitForReadyRead(static_cast<int>(deadline.remainingTime())))
        {
            qWarning("首个实例没有确认收到消息: %ls", qUtf16Printable(socket.errorString()));
            return false;
        }
    }
    return true;
}
