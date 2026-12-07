#include "HexViewPage.h"

#include <QAbstractButton>
#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QLineEdit>
#include <QString>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ExampleI18n.h"
#include "ExampleLayout.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadDef.h"
#include "ShadHexView.h"
#include "ShadInput.h"
#include "ShadLabel.h"
#include "ShadSegmented.h"
#include "ShadSwitch.h"

namespace
{
    constexpr int kViewHeight = 320;
    constexpr int kSampleSize = 1024;
    constexpr int kByteValueCount = 256;
    constexpr int kDefaultBytesPerRowIndex = 1;
    constexpr int kBytesPerRowOptionCount = 3;
    constexpr int kBytesPerRowOptions[kBytesPerRowOptionCount] = {8, 16, 32};

    QByteArray createSampleData()
    {
        QByteArray data = QByteArrayLiteral("ShadHexView sample data\n");
        data.reserve(data.size() + kSampleSize);
        for (int index = 0; index < kSampleSize; ++index)
        {
            data.append(char(index % kByteValueCount));
        }
        return data;
    }

    ShadHexView* createHexView(QWidget* parent)
    {
        ShadHexView* hexView = new ShadHexView(parent);
        hexView->setFixedHeight(kViewHeight);
        return hexView;
    }
} // namespace

HexViewPage::HexViewPage(QWidget* parent)
    : ExampleBasePage([] { return tr("Hex 查看器"); }, [] { return tr("ShadHexView：以偏移、十六进制和 ASCII 三栏显示二进制数据，两栏选区联动，可复制为十六进制或文本。"); }, parent)
{
    ShadCard* basicCard = addSection([] { return tr("基础用法"); }, [] { return tr("setData 载入数据；拖动或按住 Shift 配合方向键选择，右键复制"); });
    ShadHexView* basicView = createHexView(this);
    basicView->setData(createSampleData());
    ShadLabel* selectionLabel = new ShadLabel(this);
    selectionLabel->setColorRole(ShadThemeType::MutedForeground);
    const auto updateSelectionLabel = [basicView, selectionLabel]()
    {
        if (!basicView->hasSelection())
        {
            selectionLabel->setText(tr("未选中"));
            return;
        }
        selectionLabel->setText(tr("偏移 0x%1，已选 %2 字节").arg(QString::number(basicView->selectionStart(), 16).toUpper()).arg(basicView->selectionLength()));
    };
    ExampleI18n::bind(selectionLabel, updateSelectionLabel);
    connect(basicView, &ShadHexView::selectionChanged, selectionLabel, updateSelectionLabel);
    addStretchItem(basicCard, basicView);
    addItem(basicCard, selectionLabel);

    ShadCard* optionCard = addSection([] { return tr("选项与跳转"); }, [] { return tr("setBytesPerRow 设置每行字节数，也可以拖动十六进制栏右侧的分隔线调节；setAsciiVisible 显示或隐藏 ASCII 栏，goTo 跳转到指定偏移"); });
    ShadHexView* optionView = createHexView(this);
    optionView->setData(createSampleData());
    ShadSegmented* bytesSegmented = new ShadSegmented(this);
    bytesSegmented->addItem(QStringLiteral("8"));
    bytesSegmented->addItem(QStringLiteral("16"));
    bytesSegmented->addItem(QStringLiteral("32"));
    bytesSegmented->setCurrentIndex(kDefaultBytesPerRowIndex);
    connect(bytesSegmented, &ShadSegmented::currentIndexChanged, optionView, [optionView](int index)
    {
        if (index >= 0 && index < kBytesPerRowOptionCount)
        {
            optionView->setBytesPerRow(kBytesPerRowOptions[index]);
        }
    });
    connect(optionView, &ShadHexView::bytesPerRowChanged, bytesSegmented, [bytesSegmented](int count)
    {
        int index = -1;
        for (int option = 0; option < kBytesPerRowOptionCount; ++option)
        {
            if (kBytesPerRowOptions[option] == count)
            {
                index = option;
            }
        }
        bytesSegmented->setCurrentIndex(index);
    });
    ShadSwitch* asciiSwitch = new ShadSwitch(this);
    asciiSwitch->setChecked(true);
    ExampleI18n::bind(asciiSwitch, [asciiSwitch]() { asciiSwitch->setText(tr("ASCII 栏")); });
    connect(asciiSwitch, &ShadSwitch::toggled, optionView, &ShadHexView::setAsciiVisible);
    ShadInput* offsetInput = new ShadInput(this);
    offsetInput->setFixedWidth(ExampleLayout::kFieldWidth);
    ExampleI18n::bind(offsetInput, [offsetInput]() { offsetInput->setPlaceholderText(tr("偏移，例如 0x100")); });
    ShadButton* goToButton = new ShadButton(this);
    ExampleI18n::bind(goToButton, [goToButton]() { goToButton->setText(tr("跳转")); });
    const auto goToOffset = [optionView, offsetInput]()
    {
        bool isValid = false;
        const qint64 offset = offsetInput->text().trimmed().toLongLong(&isValid, 0);
        if (isValid && offset >= 0)
        {
            optionView->goTo(offset);
            optionView->setFocus(Qt::OtherFocusReason);
        }
    };
    connect(goToButton, &QAbstractButton::clicked, optionView, goToOffset);
    connect(offsetInput, &QLineEdit::returnPressed, optionView, goToOffset);
    addRow(optionCard, {bytesSegmented, asciiSwitch});
    addRow(optionCard, {offsetInput, goToButton});
    addStretchItem(optionCard, optionView);

    ShadCard* deviceCard = addSection([] { return tr("读取文件"); }, [] { return tr("setDevice 以 QIODevice 为数据源，只读取可见区域，这里打开的是示例程序自身"); });
    ShadHexView* deviceView = createHexView(this);
    const QString filePath = QCoreApplication::applicationFilePath();
    QFile* file = new QFile(filePath, deviceView);
    const bool isLoaded = file->open(QIODevice::ReadOnly) && deviceView->setDevice(file);
    ExampleI18n::bind(deviceView, [deviceView]() { deviceView->setPlaceholderText(tr("无法打开文件")); });
    ShadLabel* fileLabel = new ShadLabel(this);
    fileLabel->setColorRole(ShadThemeType::MutedForeground);
    const QString fileName = QFileInfo(filePath).fileName();
    ExampleI18n::bind(fileLabel, [deviceView, fileLabel, fileName, isLoaded]() { fileLabel->setText(isLoaded ? tr("%1，共 %2 字节").arg(fileName).arg(deviceView->size()) : tr("无法打开文件")); });
    addStretchItem(deviceCard, deviceView);
    addItem(deviceCard, fileLabel);
}

HexViewPage::~HexViewPage()
{
}
