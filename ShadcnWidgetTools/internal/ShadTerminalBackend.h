#ifndef SHADTERMINALBACKEND_H
#define SHADTERMINALBACKEND_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

// 伪终端后端，每个平台只编译一个实现：Unix 为 ShadTerminalBackendUnix.cpp，Windows 为 ShadTerminalBackendWin.cpp，其余为 ShadTerminalBackendUnsupported.cpp
class ShadTerminalBackend : public QObject
{
    Q_OBJECT

    public:
        explicit ShadTerminalBackend(QObject* parent = nullptr);
        ~ShadTerminalBackend() override;

        // 不支持的平台返回 nullptr
        static ShadTerminalBackend* create(QObject* parent);
        static bool isSupported();
        static QString defaultProgram();

        virtual bool start(const QString& program, const QStringList& arguments, const QString& workingDirectory, int columns, int rows) = 0;
        virtual void write(const QByteArray& data) = 0;
        virtual void resize(int columns, int rows) = 0;
        // 结束子进程，之后仍会发出 finished
        virtual void stop() = 0;
        virtual bool isRunning() const = 0;

    Q_SIGNALS:
        void dataReceived(const QByteArray& data);
        void finished(int exitCode);
};

#endif // SHADTERMINALBACKEND_H
