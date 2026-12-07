#include "TerminalPage.h"

#include <QAbstractButton>
#include <QByteArray>
#include <QColor>
#include <QList>
#include <QString>
#include <QWidget>

#include <memory>

#include "ExampleI18n.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadDef.h"
#include "ShadLabel.h"
#include "ShadSegmented.h"
#include "ShadSwitch.h"
#include "ShadTerminal.h"

namespace
{
    constexpr int kTerminalHeight = 320;
    constexpr int kGradientSteps = 64;
    constexpr int kCubeSize = 36;

    ShadButton* createOutlineButton(QWidget* parent)
    {
        ShadButton* button = new ShadButton(parent);
        button->setVariant(ShadButtonType::Outline);
        return button;
    }

    QByteArray sgr(const QByteArray& parameters)
    {
        return QByteArray("\x1b[") + parameters + 'm';
    }

    QByteArray prompt()
    {
        return sgr("32") + QByteArray("> ") + sgr("0");
    }

    QByteArray heading(const QString& text)
    {
        return sgr("1") + text.toUtf8() + sgr("0") + QByteArray("\r\n");
    }

    QByteArray styled(const QByteArray& parameters, const QString& text)
    {
        return sgr(parameters) + text.toUtf8() + sgr("0") + QByteArray("  ");
    }

    // 演示用的简化宽度判断：CJK、全角与 emoji 占两格
    bool isWideCodePoint(char32_t codePoint)
    {
        return (codePoint >= 0x1100 && codePoint <= 0x115F) || (codePoint >= 0x2E80 && codePoint <= 0xA4CF) || (codePoint >= 0xAC00 && codePoint <= 0xD7A3) || (codePoint >= 0xF900 && codePoint <= 0xFAFF) || (codePoint >= 0xFF00 && codePoint <= 0xFF60) || (codePoint >= 0xFFE0 && codePoint <= 0xFFE6) || codePoint >= 0x1F300;
    }

    QByteArray demoContent()
    {
        const QByteArray reset = sgr("0");
        QByteArray output;
        output += heading(TerminalPage::tr("16 色"));
        for (int index = 0; index < 8; ++index)
        {
            output += sgr(QByteArray::number(40 + index)) + QByteArray("    ");
        }
        output += reset + QByteArray("\r\n");
        for (int index = 0; index < 8; ++index)
        {
            output += sgr(QByteArray::number(100 + index)) + QByteArray("    ");
        }
        output += reset + QByteArray("\r\n");
        for (int index = 0; index < 8; ++index)
        {
            output += sgr(QByteArray::number(30 + index)) + QByteArray(" Aa ");
        }
        output += reset + QByteArray("\r\n");
        for (int index = 0; index < 8; ++index)
        {
            output += sgr(QByteArray::number(90 + index)) + QByteArray(" Aa ");
        }
        output += reset + QByteArray("\r\n\r\n");

        output += heading(TerminalPage::tr("256 色"));
        for (int row = 0; row < 6; ++row)
        {
            for (int column = 0; column < kCubeSize; ++column)
            {
                output += sgr(QByteArray("48;5;") + QByteArray::number(16 + row * kCubeSize + column)) + ' ';
            }
            output += reset + QByteArray("\r\n");
        }
        for (int index = 232; index < 256; ++index)
        {
            output += sgr(QByteArray("48;5;") + QByteArray::number(index)) + QByteArray("  ");
        }
        output += reset + QByteArray("\r\n\r\n");

        output += heading(TerminalPage::tr("真彩色渐变"));
        for (int index = 0; index < kGradientSteps; ++index)
        {
            const QColor color = QColor::fromHsv(index * 359 / (kGradientSteps - 1), 200, 240);
            output += sgr(QByteArray("48;2;") + QByteArray::number(color.red()) + ';' + QByteArray::number(color.green()) + ';' + QByteArray::number(color.blue())) + ' ';
        }
        output += reset + QByteArray("\r\n\r\n");

        output += heading(TerminalPage::tr("文字样式"));
        output += styled("1", TerminalPage::tr("粗体"));
        output += styled("2", TerminalPage::tr("暗淡"));
        output += styled("3", TerminalPage::tr("斜体"));
        output += styled("4", TerminalPage::tr("下划线"));
        output += styled("7", TerminalPage::tr("反显"));
        output += styled("9", TerminalPage::tr("删除线"));
        output += styled("1;3;4;38;5;208", TerminalPage::tr("组合样式"));
        output += QByteArray("\r\n\r\n");

        output += TerminalPage::tr("在下方输入文字，回车换行，退格删除；输入经 dataInput 交给页面回显").toUtf8() + QByteArray("\r\n");
        output += prompt();
        return output;
    }
} // namespace

TerminalPage::TerminalPage(QWidget* parent)
    : ExampleBasePage([] { return tr("终端"); }, [] { return tr("ShadTerminal：xterm 兼容的终端模拟器，支持 256 色与真彩色、回滚缓冲、选择复制和输入法，可以启动本地 shell，也可以接入自定义数据源。"); }, parent)
{
    ShadCard* shellCard = addSection([] { return tr("本地 shell"); }, [] { return tr("startShell 在伪终端中启动系统 shell，stopShell 结束进程；macOS 用 Cmd+C / Cmd+V 复制粘贴，其他平台用 Ctrl+Shift+C / Ctrl+Shift+V"); });
    ShadTerminal* shellTerminal = new ShadTerminal(this);
    shellTerminal->setFixedHeight(kTerminalHeight);
    const bool isSupported = ShadTerminal::isShellSupported();
    ShadButton* startButton = new ShadButton(this);
    ExampleI18n::bind(startButton, [startButton]() { startButton->setText(tr("启动")); });
    ShadButton* stopButton = createOutlineButton(this);
    ExampleI18n::bind(stopButton, [stopButton]() { stopButton->setText(tr("停止")); });
    ShadButton* clearButton = createOutlineButton(this);
    ExampleI18n::bind(clearButton, [clearButton]() { clearButton->setText(tr("清空")); });
    const auto updateButtons = [shellTerminal, startButton, stopButton, isSupported]()
    {
        startButton->setEnabled(isSupported && !shellTerminal->isShellRunning());
        stopButton->setEnabled(shellTerminal->isShellRunning());
    };
    updateButtons();
    connect(startButton, &QAbstractButton::clicked, shellTerminal, [shellTerminal, updateButtons]()
    {
        if (shellTerminal->startShell())
        {
            shellTerminal->setFocus();
        }
        else
        {
            shellTerminal->write(sgr("31") + tr("启动 shell 失败").toUtf8() + sgr("0") + QByteArray("\r\n"));
        }
        updateButtons();
    });
    connect(stopButton, &QAbstractButton::clicked, shellTerminal, [shellTerminal, updateButtons]()
    {
        shellTerminal->stopShell();
        updateButtons();
    });
    connect(clearButton, &QAbstractButton::clicked, shellTerminal, &ShadTerminal::clear);
    connect(shellTerminal, &ShadTerminal::shellFinished, shellTerminal, [shellTerminal, updateButtons](int exitCode)
    {
        shellTerminal->write(QByteArray("\r\n") + sgr("2") + tr("进程已退出，退出码 %1").arg(exitCode).toUtf8() + sgr("0") + QByteArray("\r\n"));
        updateButtons();
    });

    ShadLabel* titleLabel = new ShadLabel(this);
    titleLabel->setColorRole(ShadThemeType::MutedForeground);
    const auto updateTitleLabel = [shellTerminal, titleLabel]()
    {
        const QString title = shellTerminal->getTitle();
        titleLabel->setText(tr("标题：%1").arg(title.isEmpty() ? tr("无") : title));
    };
    ExampleI18n::bind(titleLabel, updateTitleLabel);
    connect(shellTerminal, &ShadTerminal::titleChanged, titleLabel, updateTitleLabel);
    ShadLabel* sizeLabel = new ShadLabel(this);
    sizeLabel->setColorRole(ShadThemeType::MutedForeground);
    const auto updateSizeLabel = [shellTerminal, sizeLabel]() { sizeLabel->setText(tr("尺寸：%1 列 x %2 行").arg(shellTerminal->columns()).arg(shellTerminal->rows())); };
    ExampleI18n::bind(sizeLabel, updateSizeLabel);
    connect(shellTerminal, &ShadTerminal::sizeChanged, sizeLabel, updateSizeLabel);

    addRow(shellCard, {startButton, stopButton, clearButton});
    if (!isSupported)
    {
        ShadLabel* unsupportedLabel = new ShadLabel(this);
        unsupportedLabel->setColorRole(ShadThemeType::MutedForeground);
        unsupportedLabel->setWordWrap(true);
        ExampleI18n::bind(unsupportedLabel, [unsupportedLabel]() { unsupportedLabel->setText(tr("当前平台不支持启动本地 shell，可以参考下方示例接入自定义数据源")); });
        addStretchItem(shellCard, unsupportedLabel);
    }
    addStretchItem(shellCard, shellTerminal);
    addRow(shellCard, {titleLabel, sizeLabel});

    ShadCard* sourceCard = addSection([] { return tr("外部数据源"); }, [] { return tr("不启动 shell，用 write() 输出内容，通过 dataInput 接收键盘输入，可以接入串口、SSH 等自定义数据源"); });
    ShadTerminal* demoTerminal = new ShadTerminal(this);
    demoTerminal->setFixedHeight(kTerminalHeight);
    demoTerminal->write(demoContent());
    const std::shared_ptr<QList<char32_t>> lineBuffer = std::make_shared<QList<char32_t>>();
    connect(demoTerminal, &ShadTerminal::dataInput, demoTerminal, [demoTerminal, lineBuffer](const QByteArray& data)
    {
        if (data.startsWith('\x1b'))
        {
            return;
        }
        QByteArray echo;
        for (const uint value : QString::fromUtf8(data).toUcs4())
        {
            const char32_t codePoint = char32_t(value);
            if (codePoint == U'\r')
            {
                echo += QByteArray("\r\n");
                if (!lineBuffer->isEmpty())
                {
                    const QString line = QString::fromUcs4(lineBuffer->constData(), lineBuffer->size());
                    echo += sgr("2") + tr("收到一行：%1").arg(line).toUtf8() + sgr("0") + QByteArray("\r\n");
                    lineBuffer->clear();
                }
                echo += prompt();
            }
            else if (codePoint == 0x7F || codePoint == 0x08)
            {
                if (!lineBuffer->isEmpty())
                {
                    echo += isWideCodePoint(lineBuffer->takeLast()) ? QByteArray("\b\b  \b\b") : QByteArray("\b \b");
                }
            }
            else if (codePoint >= 0x20)
            {
                lineBuffer->append(codePoint);
                echo += QString::fromUcs4(&codePoint, 1).toUtf8();
            }
        }
        if (!echo.isEmpty())
        {
            demoTerminal->write(echo);
        }
    });

    ShadButton* replayButton = createOutlineButton(this);
    ExampleI18n::bind(replayButton, [replayButton]() { replayButton->setText(tr("重新输出")); });
    connect(replayButton, &QAbstractButton::clicked, demoTerminal, [demoTerminal, lineBuffer]()
    {
        lineBuffer->clear();
        demoTerminal->write(QByteArray("\x1b[H\x1b[2J\x1b[3J") + demoContent());
        demoTerminal->setFocus();
    });
    ShadSegmented* cursorSegmented = new ShadSegmented(this);
    cursorSegmented->addItem(QString());
    cursorSegmented->addItem(QString());
    cursorSegmented->addItem(QString());
    ExampleI18n::bind(cursorSegmented, [cursorSegmented]()
    {
        cursorSegmented->setItemText(0, tr("方块"));
        cursorSegmented->setItemText(1, tr("下划线"));
        cursorSegmented->setItemText(2, tr("竖线"));
    });
    connect(cursorSegmented, &ShadSegmented::currentIndexChanged, demoTerminal, [shellTerminal, demoTerminal](int index)
    {
        const ShadTerminalType::CursorShape shapes[] = {ShadTerminalType::Block, ShadTerminalType::Underline, ShadTerminalType::Bar};
        if (index < 0 || index > 2)
        {
            return;
        }
        shellTerminal->setCursorShape(shapes[index]);
        demoTerminal->setCursorShape(shapes[index]);
        demoTerminal->setFocus();
    });
    ShadSwitch* blinkSwitch = new ShadSwitch(this);
    blinkSwitch->setChecked(true);
    ExampleI18n::bind(blinkSwitch, [blinkSwitch]() { blinkSwitch->setText(tr("光标闪烁")); });
    connect(blinkSwitch, &ShadSwitch::toggled, demoTerminal, [shellTerminal, demoTerminal](bool checked)
    {
        shellTerminal->setCursorBlink(checked);
        demoTerminal->setCursorBlink(checked);
        demoTerminal->setFocus();
    });
    addRow(sourceCard, {replayButton, cursorSegmented, blinkSwitch});
    addStretchItem(sourceCard, demoTerminal);
}

TerminalPage::~TerminalPage()
{
}
