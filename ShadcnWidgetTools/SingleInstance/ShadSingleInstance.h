#ifndef SHADSINGLEINSTANCE_H
#define SHADSINGLEINSTANCE_H

#include <QByteArray>
#include <QObject>
#include <QString>

#include "ShadProperty.h"

class QWidget;
class ShadSingleInstancePrivate;

class ShadSingleInstance : public QObject
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadSingleInstance)

    public:
        explicit ShadSingleInstance(const QString& name, QObject* parent = nullptr);
        ~ShadSingleInstance() override;

        QString getName() const;
        bool isPrimary() const;

        void setActivationWindow(QWidget* window);
        QWidget* getActivationWindow() const;

        bool sendMessage(const QByteArray& message, int timeoutMs = 5000);

    Q_SIGNALS:
        void messageReceived(const QByteArray& message);
};

#endif
