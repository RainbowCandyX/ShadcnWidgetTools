#include "ShadTerminalBackend.h"

#include <QByteArray>
#include <QChar>
#include <QDir>
#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QWinEventNotifier>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <atomic>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>

namespace
{
    // HPCON 与 PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE 在旧 SDK 与 MinGW 中可能未定义，这里自行声明
    using PseudoConsoleHandle = void*;
    using CreatePseudoConsoleFunction = HRESULT(WINAPI*)(COORD, HANDLE, HANDLE, DWORD, PseudoConsoleHandle*);
    using ResizePseudoConsoleFunction = HRESULT(WINAPI*)(PseudoConsoleHandle, COORD);
    using ClosePseudoConsoleFunction = void(WINAPI*)(PseudoConsoleHandle);

    constexpr DWORD_PTR kProcThreadAttributePseudoConsole = 0x00020016;
    constexpr DWORD kReadBufferSize = 16384;
    constexpr qsizetype kMaxWriteChunk = 65536;
    constexpr DWORD kStopTimeoutMs = 1000;
    constexpr DWORD kCancelSliceMs = 50;
    constexpr int kCancelAttempts = 20;

    struct ConPtyApi
    {
        CreatePseudoConsoleFunction create{nullptr};
        ResizePseudoConsoleFunction resize{nullptr};
        ClosePseudoConsoleFunction close{nullptr};

        bool isLoaded() const
        {
            return create != nullptr && resize != nullptr && close != nullptr;
        }
    };

    template <typename Function>
    Function resolveFunction(HMODULE module, const char* name)
    {
        return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(module, name)));
    }

    const ConPtyApi& conPtyApi()
    {
        static const ConPtyApi api = []()
        {
            ConPtyApi result;
            const HMODULE module = GetModuleHandleW(L"kernel32.dll");
            if (module == nullptr)
            {
                return result;
            }
            result.create = resolveFunction<CreatePseudoConsoleFunction>(module, "CreatePseudoConsole");
            result.resize = resolveFunction<ResizePseudoConsoleFunction>(module, "ResizePseudoConsole");
            result.close = resolveFunction<ClosePseudoConsoleFunction>(module, "ClosePseudoConsole");
            return result;
        }();
        return api;
    }

    COORD consoleSize(int columns, int rows)
    {
        COORD size;
        size.X = static_cast<SHORT>(qBound(1, columns, 0x7FFF));
        size.Y = static_cast<SHORT>(qBound(1, rows, 0x7FFF));
        return size;
    }

    // 按 CommandLineToArgvW 的规则加引号
    QString quoteArgument(const QString& argument)
    {
        bool needsQuotes = argument.isEmpty();
        for (const QChar character : argument)
        {
            if (character == u' ' || character == u'\t' || character == u'\n' || character == u'\v' || character == u'"')
            {
                needsQuotes = true;
                break;
            }
        }
        if (!needsQuotes)
        {
            return argument;
        }
        QString quoted(1, u'"');
        int backslashCount = 0;
        for (const QChar character : argument)
        {
            if (character == u'\\')
            {
                ++backslashCount;
                continue;
            }
            if (character == u'"')
            {
                quoted.append(QString(backslashCount * 2 + 1, u'\\'));
            }
            else
            {
                quoted.append(QString(backslashCount, u'\\'));
            }
            backslashCount = 0;
            quoted.append(character);
        }
        quoted.append(QString(backslashCount * 2, u'\\'));
        quoted.append(u'"');
        return quoted;
    }

    class ShadTerminalBackendWin : public ShadTerminalBackend
    {
        public:
            explicit ShadTerminalBackendWin(QObject* parent);
            ~ShadTerminalBackendWin() override;

            bool start(const QString& program, const QStringList& arguments, const QString& workingDirectory, int columns, int rows) override;
            void write(const QByteArray& data) override;
            void resize(int columns, int rows) override;
            void stop() override;
            bool isRunning() const override;

        private:
            static DWORD WINAPI readerThreadProc(LPVOID parameter);
            void readLoop();
            void finish();
            int shutdown();
            void joinReader();
            void closeHandles();

            QWinEventNotifier* _exitNotifier{nullptr};
            PseudoConsoleHandle _console{nullptr};
            HANDLE _inputWrite{nullptr};
            HANDLE _outputRead{nullptr};
            HANDLE _process{nullptr};
            HANDLE _readerThread{nullptr};
            std::atomic<bool> _isCancelling{false};
            bool _isRunning{false};
    };

    ShadTerminalBackendWin::ShadTerminalBackendWin(QObject* parent)
        : ShadTerminalBackend(parent)
    {
    }

    ShadTerminalBackendWin::~ShadTerminalBackendWin()
    {
        _isRunning = false;
        shutdown();
    }

    bool ShadTerminalBackendWin::start(const QString& program, const QStringList& arguments, const QString& workingDirectory, int columns, int rows)
    {
        if (_isRunning || _console != nullptr)
        {
            qWarning("终端子进程已在运行");
            return false;
        }
        const ConPtyApi& api = conPtyApi();
        if (!api.isLoaded())
        {
            qWarning("当前系统不支持 ConPTY 伪控制台，需要 Windows 10 1809 及以上版本");
            return false;
        }

        HANDLE inputRead = nullptr;
        HANDLE inputWrite = nullptr;
        if (!CreatePipe(&inputRead, &inputWrite, nullptr, 0))
        {
            qWarning("创建伪控制台输入管道失败: %lu", GetLastError());
            return false;
        }
        HANDLE outputRead = nullptr;
        HANDLE outputWrite = nullptr;
        if (!CreatePipe(&outputRead, &outputWrite, nullptr, 0))
        {
            qWarning("创建伪控制台输出管道失败: %lu", GetLastError());
            CloseHandle(inputRead);
            CloseHandle(inputWrite);
            return false;
        }
        PseudoConsoleHandle console = nullptr;
        const HRESULT createResult = api.create(consoleSize(columns, rows), inputRead, outputWrite, 0, &console);
        CloseHandle(inputRead);
        CloseHandle(outputWrite);
        if (FAILED(createResult))
        {
            qWarning("创建伪控制台失败: 0x%08lx", static_cast<unsigned long>(createResult));
            CloseHandle(inputWrite);
            CloseHandle(outputRead);
            return false;
        }
        _console = console;
        _inputWrite = inputWrite;
        _outputRead = outputRead;

        // 读线程须在创建子进程之前启动
        _isCancelling.store(false);
        _readerThread = CreateThread(nullptr, 0, &ShadTerminalBackendWin::readerThreadProc, this, 0, nullptr);
        if (_readerThread == nullptr)
        {
            qWarning("创建伪控制台读取线程失败: %lu", GetLastError());
            shutdown();
            return false;
        }

        SIZE_T attributeListSize = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeListSize);
        std::vector<unsigned char> attributeBuffer(attributeListSize);
        const LPPROC_THREAD_ATTRIBUTE_LIST attributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeBuffer.data());
        if (attributeListSize == 0 || !InitializeProcThreadAttributeList(attributeList, 1, 0, &attributeListSize))
        {
            qWarning("初始化进程属性列表失败: %lu", GetLastError());
            shutdown();
            return false;
        }
        if (!UpdateProcThreadAttribute(attributeList, 0, kProcThreadAttributePseudoConsole, _console, sizeof(PseudoConsoleHandle), nullptr, nullptr))
        {
            qWarning("设置伪控制台进程属性失败: %lu", GetLastError());
            DeleteProcThreadAttributeList(attributeList);
            shutdown();
            return false;
        }

        STARTUPINFOEXW startupInfo{};
        startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEXW);
        // 标准句柄留空，防止子进程继承本进程被重定向的标准输入输出而绕过伪控制台
        startupInfo.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startupInfo.lpAttributeList = attributeList;
        QString commandText = quoteArgument(QDir::toNativeSeparators(program));
        for (const QString& argument : arguments)
        {
            commandText.append(u' ');
            commandText.append(quoteArgument(argument));
        }
        std::wstring commandLine = commandText.toStdWString();
        const std::wstring directory = QDir::toNativeSeparators(workingDirectory).toStdWString();
        PROCESS_INFORMATION processInfo{};
        const BOOL isCreated = CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, FALSE, EXTENDED_STARTUPINFO_PRESENT, nullptr, directory.empty() ? nullptr : directory.c_str(), &startupInfo.StartupInfo, &processInfo);
        const DWORD createError = GetLastError();
        DeleteProcThreadAttributeList(attributeList);
        if (!isCreated)
        {
            qWarning("启动终端程序失败: %s，错误码 %lu", qUtf8Printable(program), createError);
            shutdown();
            return false;
        }
        CloseHandle(processInfo.hThread);
        _process = processInfo.hProcess;
        _isRunning = true;
        _exitNotifier = new QWinEventNotifier(_process, this);
        connect(_exitNotifier, &QWinEventNotifier::activated, this, [this]() { finish(); });
        return true;
    }

    void ShadTerminalBackendWin::write(const QByteArray& data)
    {
        if (_inputWrite == nullptr || data.isEmpty())
        {
            return;
        }
        const char* pointer = data.constData();
        qsizetype remaining = data.size();
        while (remaining > 0)
        {
            DWORD written = 0;
            if (!WriteFile(_inputWrite, pointer, static_cast<DWORD>(qMin(remaining, kMaxWriteChunk)), &written, nullptr))
            {
                qWarning("写入伪控制台失败: %lu", GetLastError());
                return;
            }
            pointer += written;
            remaining -= qsizetype(written);
        }
    }

    void ShadTerminalBackendWin::resize(int columns, int rows)
    {
        if (_console == nullptr)
        {
            return;
        }
        const HRESULT result = conPtyApi().resize(_console, consoleSize(columns, rows));
        if (FAILED(result))
        {
            qWarning("调整伪控制台大小失败: 0x%08lx", static_cast<unsigned long>(result));
        }
    }

    void ShadTerminalBackendWin::stop()
    {
        finish();
    }

    bool ShadTerminalBackendWin::isRunning() const
    {
        return _isRunning;
    }

    DWORD WINAPI ShadTerminalBackendWin::readerThreadProc(LPVOID parameter)
    {
        static_cast<ShadTerminalBackendWin*>(parameter)->readLoop();
        return 0;
    }

    void ShadTerminalBackendWin::readLoop()
    {
        std::vector<char> buffer(kReadBufferSize);
        while (!_isCancelling.load())
        {
            DWORD count = 0;
            if (!ReadFile(_outputRead, buffer.data(), kReadBufferSize, &count, nullptr))
            {
                break;
            }
            if (count == 0)
            {
                continue;
            }
            const QByteArray data(buffer.data(), qsizetype(count));
            QMetaObject::invokeMethod(this, [this, data]() { Q_EMIT dataReceived(data); }, Qt::QueuedConnection);
        }
    }

    void ShadTerminalBackendWin::finish()
    {
        if (!_isRunning)
        {
            return;
        }
        _isRunning = false;
        const int exitCode = shutdown();
        // 与读线程投递的输出保持先后顺序
        QMetaObject::invokeMethod(this, [this, exitCode]() { Q_EMIT finished(exitCode); }, Qt::QueuedConnection);
    }

    int ShadTerminalBackendWin::shutdown()
    {
        if (_exitNotifier != nullptr)
        {
            _exitNotifier->setEnabled(false);
        }
        // 读线程须仍在读取输出，否则 ClosePseudoConsole 可能阻塞
        if (_console != nullptr)
        {
            conPtyApi().close(_console);
            _console = nullptr;
        }
        int exitCode = -1;
        if (_process != nullptr)
        {
            if (WaitForSingleObject(_process, kStopTimeoutMs) == WAIT_TIMEOUT)
            {
                TerminateProcess(_process, 1);
                WaitForSingleObject(_process, kStopTimeoutMs);
            }
            DWORD processExitCode = 0;
            if (GetExitCodeProcess(_process, &processExitCode) && processExitCode != STILL_ACTIVE)
            {
                exitCode = static_cast<int>(processExitCode);
            }
            CloseHandle(_process);
            _process = nullptr;
        }
        joinReader();
        closeHandles();
        return exitCode;
    }

    void ShadTerminalBackendWin::joinReader()
    {
        if (_readerThread == nullptr)
        {
            return;
        }
        if (WaitForSingleObject(_readerThread, kStopTimeoutMs) == WAIT_TIMEOUT)
        {
            _isCancelling.store(true);
            int attempt = 0;
            while (attempt < kCancelAttempts && WaitForSingleObject(_readerThread, kCancelSliceMs) == WAIT_TIMEOUT)
            {
                CancelSynchronousIo(_readerThread);
                ++attempt;
            }
            if (WaitForSingleObject(_readerThread, 0) == WAIT_TIMEOUT)
            {
                qWarning("伪控制台读取线程未能及时退出，继续等待");
                WaitForSingleObject(_readerThread, INFINITE);
            }
        }
        CloseHandle(_readerThread);
        _readerThread = nullptr;
    }

    void ShadTerminalBackendWin::closeHandles()
    {
        if (_inputWrite != nullptr)
        {
            CloseHandle(_inputWrite);
            _inputWrite = nullptr;
        }
        if (_outputRead != nullptr)
        {
            CloseHandle(_outputRead);
            _outputRead = nullptr;
        }
    }
} // namespace

ShadTerminalBackend* ShadTerminalBackend::create(QObject* parent)
{
    return new ShadTerminalBackendWin(parent);
}

bool ShadTerminalBackend::isSupported()
{
    return conPtyApi().isLoaded();
}

QString ShadTerminalBackend::defaultProgram()
{
    const QString comspec = qEnvironmentVariable("COMSPEC");
    return comspec.isEmpty() ? QStringLiteral("cmd.exe") : comspec;
}
