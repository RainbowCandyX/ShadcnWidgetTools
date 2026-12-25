#ifndef SHADSINGLEINSTANCEPRIVATE_H
#define SHADSINGLEINSTANCEPRIVATE_H

#include <QByteArray>
#include <QLocalServer>
#include <QLockFile>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <memory>

#include "ShadProperty.h"

class QLocalSocket;
class ShadSingleInstance;

class ShadSingleInstancePrivate
{
    SHAD_D_CREATE(ShadSingleInstance)

    public:
        ShadSingleInstancePrivate();
        ~ShadSingleInstancePrivate();

        static constexpr int kHeaderSize = 4;
        static constexpr int kMaxMessageSize = 16 * 1024 * 1024;
        static constexpr int kClientTimeoutMs = 5000;
        static constexpr int kRetryIntervalMs = 20;
        static constexpr int kKeyHashLength = 24;

        static QString createKey(const QString& name);
        bool acquireLock();
        void startServer();
        void acceptClients();
        void readMessage(QLocalSocket* socket);
        void deliverMessage(const QByteArray& message);

        QString _name;
        QString _key;
        QPointer<QWidget> _activationWindow;
        bool _isPrimary{false};
        std::unique_ptr<QLockFile> _lockFile;
        std::unique_ptr<QLocalServer> _server;
};

#endif
