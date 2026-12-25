#include "ShadSingleInstancePrivate.h"

#include <QCryptographicHash>
#include <QDir>
#include <QLocalSocket>
#include <QMetaObject>
#include <QObject>
#include <QTimer>
#include <QtCore/qnamespace.h>
#include <QtEndian>
#include <QtGlobal>

#include <utility>

#include "ShadSingleInstance.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

ShadSingleInstancePrivate::ShadSingleInstancePrivate()
{
}

ShadSingleInstancePrivate::~ShadSingleInstancePrivate()
{
    _server.reset();
    _lockFile.reset();
}

QString ShadSingleInstancePrivate::createKey(const QString& name)
{
    QString session;
#ifdef Q_OS_WIN
    DWORD sessionId = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &sessionId))
    {
        session = QString::number(sessionId);
    }
#else
    session = qEnvironmentVariable("XDG_SESSION_ID");
#endif
    const QString identity = name + QLatin1Char('\n') + QDir::homePath() + QLatin1Char('\n') + session;
    const QByteArray hash = QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QStringLiteral("shad-") + QString::fromLatin1(hash.left(kKeyHashLength));
}

bool ShadSingleInstancePrivate::acquireLock()
{
    std::unique_ptr<QLockFile> lockFile = std::make_unique<QLockFile>(QDir::tempPath() + QLatin1Char('/') + _key + QStringLiteral(".lock"));
    lockFile->setStaleLockTime(0);
    if (lockFile->tryLock(0))
    {
        _lockFile = std::move(lockFile);
        return true;
    }
    if (lockFile->error() == QLockFile::LockFailedError)
    {
        return false;
    }
    qWarning("无法创建单实例锁文件，重复运行检测不可用");
    return true;
}

void ShadSingleInstancePrivate::startServer()
{
    Q_Q(ShadSingleInstance);
    QLocalServer::removeServer(_key);
    _server = std::make_unique<QLocalServer>();
    _server->setSocketOptions(QLocalServer::UserAccessOption);
    QObject::connect(_server.get(), &QLocalServer::newConnection, q, [this]() { acceptClients(); });
    if (!_server->listen(_key))
    {
        qWarning("首个实例监听失败，无法接收其他实例的消息: %ls", qUtf16Printable(_server->errorString()));
    }
}

void ShadSingleInstancePrivate::acceptClients()
{
    Q_Q(ShadSingleInstance);
    while (QLocalSocket* socket = _server->nextPendingConnection())
    {
        QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        QObject::connect(socket, &QLocalSocket::readyRead, q, [this, socket]() { readMessage(socket); });
        QTimer::singleShot(kClientTimeoutMs, socket, [socket]() { socket->abort(); });
        readMessage(socket);
        if (socket->state() == QLocalSocket::UnconnectedState)
        {
            socket->deleteLater();
        }
    }
}

void ShadSingleInstancePrivate::readMessage(QLocalSocket* socket)
{
    Q_Q(ShadSingleInstance);
    const QByteArray header = socket->peek(kHeaderSize);
    if (header.size() < kHeaderSize)
    {
        return;
    }
    const quint32 length = qFromBigEndian<quint32>(header.constData());
    if (length > static_cast<quint32>(kMaxMessageSize))
    {
        qWarning("收到的单实例消息长度无效，已断开连接");
        socket->abort();
        return;
    }
    if (socket->bytesAvailable() < kHeaderSize + static_cast<qint64>(length))
    {
        return;
    }
    QObject::disconnect(socket, &QLocalSocket::readyRead, q, nullptr);
    socket->skip(kHeaderSize);
    const QByteArray message = socket->read(length);
    socket->write(QByteArray(1, '\1'));
    socket->flush();
    QMetaObject::invokeMethod(q, [this, message]() { deliverMessage(message); }, Qt::QueuedConnection);
}

void ShadSingleInstancePrivate::deliverMessage(const QByteArray& message)
{
    Q_Q(ShadSingleInstance);
    if (_activationWindow)
    {
        QWidget* window = _activationWindow->window();
        if (window->isMinimized())
        {
            window->setWindowState(window->windowState() & ~Qt::WindowMinimized);
        }
        window->show();
        window->raise();
        window->activateWindow();
    }
    Q_EMIT q->messageReceived(message);
}
