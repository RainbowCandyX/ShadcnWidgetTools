#include "ShadTerminalBackend.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QObject>
#include <QProcessEnvironment>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtGlobal>

#include <cerrno>
#include <cstring>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

namespace
{
    constexpr qsizetype kReadBufferSize = 16384;
    constexpr qsizetype kMaxReadPerActivation = 262144;
    constexpr qsizetype kMaxPendingWrite = 16 * 1024 * 1024;
    constexpr int kStopTimeoutMs = 1000;
    constexpr int kExitPollIntervalMs = 500;
    constexpr long kWaitSliceNs = 10 * 1000 * 1000;
    constexpr long kMaxClosedDescriptor = 65536;
    constexpr int kResetSignals[] = {SIGCHLD, SIGHUP, SIGINT, SIGQUIT, SIGTERM, SIGPIPE, SIGALRM, SIGTSTP, SIGTTIN, SIGTTOU, SIGWINCH};

    int decodeExitStatus(int status)
    {
        if (WIFEXITED(status))
        {
            return WEXITSTATUS(status);
        }
        if (WIFSIGNALED(status))
        {
            return 128 + WTERMSIG(status);
        }
        return -1;
    }

    void setCloseOnExec(int fd)
    {
        const int flags = ::fcntl(fd, F_GETFD);
        if (flags >= 0)
        {
            ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
        }
    }

    winsize windowSize(int columns, int rows)
    {
        winsize size{};
        size.ws_col = static_cast<unsigned short>(qBound(1, columns, 0xFFFF));
        size.ws_row = static_cast<unsigned short>(qBound(1, rows, 0xFFFF));
        return size;
    }

    void reapInBackground(pid_t pid)
    {
        std::thread([pid]()
        {
            int status = 0;
            pid_t result = -1;
            do
            {
                result = ::waitpid(pid, &status, 0);
            } while (result < 0 && errno == EINTR);
        }).detach();
    }

    class ShadTerminalBackendUnix : public ShadTerminalBackend
    {
        public:
            explicit ShadTerminalBackendUnix(QObject* parent);
            ~ShadTerminalBackendUnix() override;

            bool start(const QString& program, const QStringList& arguments, const QString& workingDirectory, int columns, int rows) override;
            void write(const QByteArray& data) override;
            void resize(int columns, int rows) override;
            void stop() override;
            bool isRunning() const override;

        private:
            bool readAvailable();
            qsizetype writeSome(const char* data, qsizetype size);
            void flushPendingWrite();
            void pollExit();
            void finish(bool sendHangup);
            void shutdown(bool sendHangup);
            void closeMaster();
            bool reap(int timeoutMs, int* exitCode);

            QSocketNotifier* _readNotifier{nullptr};
            QSocketNotifier* _writeNotifier{nullptr};
            QTimer* _exitTimer{nullptr};
            QByteArray _pendingWrite;
            pid_t _pid{-1};
            int _masterFd{-1};
            int _exitCode{-1};
            bool _isRunning{false};
    };

    ShadTerminalBackendUnix::ShadTerminalBackendUnix(QObject* parent)
        : ShadTerminalBackend(parent)
    {
    }

    ShadTerminalBackendUnix::~ShadTerminalBackendUnix()
    {
        if (_isRunning)
        {
            _isRunning = false;
            shutdown(true);
        }
    }

    bool ShadTerminalBackendUnix::start(const QString& program, const QStringList& arguments, const QString& workingDirectory, int columns, int rows)
    {
        if (_isRunning || _pid > 0)
        {
            qWarning("终端子进程已在运行");
            return false;
        }
        const QString executable = program.contains(u'/') ? QFileInfo(program).absoluteFilePath() : QStandardPaths::findExecutable(program);
        if (executable.isEmpty() || !QFileInfo(executable).isExecutable())
        {
            qWarning("找不到可执行文件: %s", qUtf8Printable(program));
            return false;
        }
        if (!workingDirectory.isEmpty() && !QFileInfo(workingDirectory).isDir())
        {
            qWarning("工作目录不存在: %s", qUtf8Printable(workingDirectory));
            return false;
        }

        const int masterFd = ::posix_openpt(O_RDWR | O_NOCTTY);
        if (masterFd < 0)
        {
            qWarning("创建伪终端失败: %s", std::strerror(errno));
            return false;
        }
        setCloseOnExec(masterFd);
        if (::grantpt(masterFd) != 0 || ::unlockpt(masterFd) != 0)
        {
            qWarning("初始化伪终端失败: %s", std::strerror(errno));
            ::close(masterFd);
            return false;
        }
        const char* slaveName = ::ptsname(masterFd);
        if (slaveName == nullptr)
        {
            qWarning("获取伪终端从端名称失败: %s", std::strerror(errno));
            ::close(masterFd);
            return false;
        }
        const QByteArray slavePath(slaveName);
        const int slaveFd = ::open(slavePath.constData(), O_RDWR | O_NOCTTY);
        if (slaveFd < 0)
        {
            qWarning("打开伪终端从端失败: %s", std::strerror(errno));
            ::close(masterFd);
            return false;
        }
        setCloseOnExec(slaveFd);
        const winsize initialSize = windowSize(columns, rows);
        if (::ioctl(masterFd, TIOCSWINSZ, &initialSize) < 0)
        {
            qWarning("设置伪终端窗口大小失败: %s", std::strerror(errno));
        }

        // fork 之后子进程只能调用 async-signal-safe 函数
        QList<QByteArray> argumentData;
        argumentData.append(QFile::encodeName(program));
        for (const QString& argument : arguments)
        {
            argumentData.append(argument.toLocal8Bit());
        }
        std::vector<char*> argv;
        argv.reserve(size_t(argumentData.size()) + 1);
        for (QByteArray& argument : argumentData)
        {
            argv.push_back(argument.data());
        }
        argv.push_back(nullptr);

        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("TERM"), QStringLiteral("xterm-256color"));
        environment.insert(QStringLiteral("COLORTERM"), QStringLiteral("truecolor"));
        QList<QByteArray> environmentData;
        for (const QString& entry : environment.toStringList())
        {
            environmentData.append(entry.toLocal8Bit());
        }
        std::vector<char*> envp;
        envp.reserve(size_t(environmentData.size()) + 1);
        for (QByteArray& entry : environmentData)
        {
            envp.push_back(entry.data());
        }
        envp.push_back(nullptr);

        const QByteArray executablePath = QFile::encodeName(executable);
        const QByteArray directoryPath = QFile::encodeName(workingDirectory);
        sigset_t emptyMask;
        sigemptyset(&emptyMask);
        struct sigaction defaultAction{};
        defaultAction.sa_handler = SIG_DFL;
        sigemptyset(&defaultAction.sa_mask);
        const long openMax = ::sysconf(_SC_OPEN_MAX);
        const int maxDescriptor = int(openMax > 0 ? qMin(openMax, kMaxClosedDescriptor) : 1024L);

        const pid_t pid = ::fork();
        if (pid < 0)
        {
            qWarning("创建终端子进程失败: %s", std::strerror(errno));
            ::close(slaveFd);
            ::close(masterFd);
            return false;
        }
        if (pid == 0)
        {
            ::sigprocmask(SIG_SETMASK, &emptyMask, nullptr);
            for (const int signalNumber : kResetSignals)
            {
                ::sigaction(signalNumber, &defaultAction, nullptr);
            }
            if (::setsid() < 0 || ::ioctl(slaveFd, TIOCSCTTY, 0) < 0)
            {
                ::_exit(126);
            }
            if (::dup2(slaveFd, STDIN_FILENO) < 0 || ::dup2(slaveFd, STDOUT_FILENO) < 0 || ::dup2(slaveFd, STDERR_FILENO) < 0)
            {
                ::_exit(126);
            }
            for (int fd = STDERR_FILENO + 1; fd < maxDescriptor; ++fd)
            {
                ::close(fd);
            }
            if (!directoryPath.isEmpty() && ::chdir(directoryPath.constData()) != 0)
            {
                ::_exit(127);
            }
            ::execve(executablePath.constData(), argv.data(), envp.data());
            ::_exit(127);
        }

        ::close(slaveFd);
        const int statusFlags = ::fcntl(masterFd, F_GETFL);
        if (statusFlags < 0 || ::fcntl(masterFd, F_SETFL, statusFlags | O_NONBLOCK) < 0)
        {
            qWarning("设置伪终端非阻塞模式失败: %s", std::strerror(errno));
            ::close(masterFd);
            _pid = pid;
            ::kill(_pid, SIGKILL);
            int exitCode = -1;
            if (!reap(kStopTimeoutMs, &exitCode))
            {
                reapInBackground(_pid);
            }
            _pid = -1;
            return false;
        }

        _pid = pid;
        _masterFd = masterFd;
        _exitCode = -1;
        _isRunning = true;
        _pendingWrite.clear();
        _readNotifier = new QSocketNotifier(masterFd, QSocketNotifier::Read, this);
        connect(_readNotifier, &QSocketNotifier::activated, this, [this]()
        {
            if (readAvailable())
            {
                finish(false);
            }
        });
        _writeNotifier = new QSocketNotifier(masterFd, QSocketNotifier::Write, this);
        _writeNotifier->setEnabled(false);
        connect(_writeNotifier, &QSocketNotifier::activated, this, [this]() { flushPendingWrite(); });
        _exitTimer = new QTimer(this);
        _exitTimer->setInterval(kExitPollIntervalMs);
        connect(_exitTimer, &QTimer::timeout, this, [this]() { pollExit(); });
        _exitTimer->start();
        return true;
    }

    void ShadTerminalBackendUnix::write(const QByteArray& data)
    {
        if (_masterFd < 0 || data.isEmpty())
        {
            return;
        }
        if (!_pendingWrite.isEmpty())
        {
            if (_pendingWrite.size() + data.size() > kMaxPendingWrite)
            {
                qWarning("终端输入缓冲已满，丢弃 %lld 字节", qlonglong(data.size()));
                return;
            }
            _pendingWrite.append(data);
            return;
        }
        const qsizetype written = writeSome(data.constData(), data.size());
        if (written >= 0 && written < data.size())
        {
            _pendingWrite = data.mid(written);
            _writeNotifier->setEnabled(true);
        }
    }

    void ShadTerminalBackendUnix::resize(int columns, int rows)
    {
        if (_masterFd < 0)
        {
            return;
        }
        const winsize size = windowSize(columns, rows);
        if (::ioctl(_masterFd, TIOCSWINSZ, &size) < 0)
        {
            qWarning("设置伪终端窗口大小失败: %s", std::strerror(errno));
        }
    }

    void ShadTerminalBackendUnix::stop()
    {
        finish(true);
    }

    bool ShadTerminalBackendUnix::isRunning() const
    {
        return _isRunning;
    }

    bool ShadTerminalBackendUnix::readAvailable()
    {
        if (_masterFd < 0)
        {
            return false;
        }
        QByteArray data;
        char buffer[kReadBufferSize];
        bool isClosed = false;
        while (data.size() < kMaxReadPerActivation)
        {
            const ssize_t count = ::read(_masterFd, buffer, sizeof(buffer));
            if (count > 0)
            {
                data.append(buffer, qsizetype(count));
                continue;
            }
            if (count < 0 && errno == EINTR)
            {
                continue;
            }
            if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            {
                break;
            }
            // Linux 在从端全部关闭后返回 EIO，macOS 返回 0
            if (count < 0 && errno != EIO)
            {
                qWarning("读取伪终端失败: %s", std::strerror(errno));
            }
            isClosed = true;
            break;
        }
        if (!data.isEmpty())
        {
            Q_EMIT dataReceived(data);
        }
        return isClosed;
    }

    qsizetype ShadTerminalBackendUnix::writeSome(const char* data, qsizetype size)
    {
        qsizetype total = 0;
        while (total < size)
        {
            const ssize_t count = ::write(_masterFd, data + total, size_t(size - total));
            if (count > 0)
            {
                total += qsizetype(count);
                continue;
            }
            if (count < 0 && errno == EINTR)
            {
                continue;
            }
            if (count == 0 || errno == EAGAIN || errno == EWOULDBLOCK)
            {
                break;
            }
            qWarning("写入伪终端失败: %s", std::strerror(errno));
            return -1;
        }
        return total;
    }

    void ShadTerminalBackendUnix::flushPendingWrite()
    {
        if (_masterFd < 0 || _pendingWrite.isEmpty())
        {
            _writeNotifier->setEnabled(false);
            return;
        }
        const qsizetype written = writeSome(_pendingWrite.constData(), _pendingWrite.size());
        if (written < 0)
        {
            _pendingWrite.clear();
        }
        else
        {
            _pendingWrite.remove(0, written);
        }
        if (_pendingWrite.isEmpty())
        {
            _writeNotifier->setEnabled(false);
        }
    }

    void ShadTerminalBackendUnix::pollExit()
    {
        if (_pid <= 0)
        {
            return;
        }
        int status = 0;
        const pid_t result = ::waitpid(_pid, &status, WNOHANG);
        if (result == 0 || (result < 0 && errno == EINTR))
        {
            return;
        }
        _exitCode = result == _pid ? decodeExitStatus(status) : -1;
        _pid = -1;
        readAvailable();
        finish(false);
    }

    void ShadTerminalBackendUnix::finish(bool sendHangup)
    {
        if (!_isRunning)
        {
            return;
        }
        _isRunning = false;
        shutdown(sendHangup);
        Q_EMIT finished(_exitCode);
    }

    void ShadTerminalBackendUnix::shutdown(bool sendHangup)
    {
        if (_exitTimer != nullptr)
        {
            _exitTimer->stop();
        }
        closeMaster();
        if (_pid <= 0)
        {
            return;
        }
        if (sendHangup)
        {
            ::kill(_pid, SIGHUP);
        }
        int exitCode = -1;
        if (!reap(kStopTimeoutMs, &exitCode))
        {
            ::kill(_pid, SIGKILL);
            if (!reap(kStopTimeoutMs, &exitCode))
            {
                qWarning("终端子进程 %d 未能及时退出，改为后台回收", int(_pid));
                reapInBackground(_pid);
            }
        }
        _exitCode = exitCode;
        _pid = -1;
    }

    void ShadTerminalBackendUnix::closeMaster()
    {
        if (_readNotifier != nullptr)
        {
            _readNotifier->setEnabled(false);
        }
        if (_writeNotifier != nullptr)
        {
            _writeNotifier->setEnabled(false);
        }
        if (_masterFd >= 0)
        {
            ::close(_masterFd);
            _masterFd = -1;
        }
        _pendingWrite.clear();
    }

    bool ShadTerminalBackendUnix::reap(int timeoutMs, int* exitCode)
    {
        QElapsedTimer timer;
        timer.start();
        while (true)
        {
            int status = 0;
            const pid_t result = ::waitpid(_pid, &status, WNOHANG);
            if (result == _pid)
            {
                *exitCode = decodeExitStatus(status);
                return true;
            }
            // ECHILD 表示已被其他代码回收
            if (result < 0 && errno != EINTR)
            {
                *exitCode = -1;
                return true;
            }
            if (timer.elapsed() >= timeoutMs)
            {
                return false;
            }
            const timespec delay{0, kWaitSliceNs};
            ::nanosleep(&delay, nullptr);
        }
    }
} // namespace

ShadTerminalBackend* ShadTerminalBackend::create(QObject* parent)
{
    return new ShadTerminalBackendUnix(parent);
}

bool ShadTerminalBackend::isSupported()
{
    return true;
}

QString ShadTerminalBackend::defaultProgram()
{
    const QString shell = qEnvironmentVariable("SHELL");
    return shell.isEmpty() ? QStringLiteral("/bin/sh") : shell;
}
