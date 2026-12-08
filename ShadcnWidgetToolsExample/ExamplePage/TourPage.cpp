#include "TourPage.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>

#include <memory>

#include "ExampleI18n.h"
#include "ExampleLayout.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadDef.h"
#include "ShadDialog.h"
#include "ShadIconType.h"
#include "ShadInput.h"
#include "ShadLabel.h"
#include "ShadSwitch.h"
#include "ShadTour.h"

namespace
{
    constexpr int kMaxEventCount = 3;
    // 跨窗口引导中位于对话框里的步骤
    constexpr int kCrossDialogFirstStep = 1;
    constexpr int kCrossDialogLastStep = 2;

    ShadButton* createOutlineButton(ShadIconType::IconName icon, QWidget* parent)
    {
        ShadButton* button = new ShadButton(parent);
        button->setVariant(ShadButtonType::Outline);
        button->setShadIcon(icon);
        return button;
    }
} // namespace

TourPage::TourPage(QWidget* parent)
    : ExampleBasePage([] { return tr("分步引导"); }, [] { return tr("ShadTour：用遮罩突出页面中的组件，配合卡片逐步介绍功能，可用键盘切换步骤。"); }, parent)
{
    ShadCard* basicCard = addSection([] { return tr("基础用法"); }, [] { return tr("addStep 依次添加步骤，每一步指向一个组件并指定卡片方位；Esc 关闭，左右方向键切换步骤，Enter 进入下一步"); });
    ShadButton* uploadButton = createOutlineButton(ShadIconType::Upload, this);
    ExampleI18n::bind(uploadButton, [uploadButton]() { uploadButton->setText(tr("上传")); });
    ShadButton* saveButton = createOutlineButton(ShadIconType::Save, this);
    ExampleI18n::bind(saveButton, [saveButton]() { saveButton->setText(tr("保存")); });
    ShadButton* moreButton = createOutlineButton(ShadIconType::Ellipsis, this);
    ExampleI18n::bind(moreButton, [moreButton]() { moreButton->setText(tr("更多")); });
    ShadButton* basicStartButton = new ShadButton(this);
    ExampleI18n::bind(basicStartButton, [basicStartButton]() { basicStartButton->setText(tr("开始引导")); });
    ShadTour* basicTour = new ShadTour(this);
    basicTour->addStep(uploadButton, QString(), QString(), ShadPlacementType::Bottom, ShadPlacementType::Start);
    basicTour->addStep(saveButton, QString(), QString(), ShadPlacementType::Top);
    basicTour->addStep(moreButton, QString(), QString(), ShadPlacementType::Right);
    ExampleI18n::bind(basicTour, [basicTour]()
    {
        basicTour->setStepText(0, tr("上传文件"), tr("从这里选择本地文件上传，可以一次选择多个文件。"));
        basicTour->setStepText(1, tr("保存修改"), tr("编辑完成后点击保存，修改会立即生效。"));
        basicTour->setStepText(2, tr("更多操作"), tr("导出、分享、删除等不常用的操作都收在这里。"));
    });
    connect(basicStartButton, &QAbstractButton::clicked, basicTour, [basicTour]() { basicTour->start(); });
    addRow(basicCard, {uploadButton, saveButton, moreButton, basicStartButton});

    ShadCard* optionCard = addSection([] { return tr("无目标与遮罩选项"); }, [] { return tr("target 为 nullptr 时卡片显示在窗口中央；maskVisible 控制是否绘制遮罩底色，maskClosable 控制点击遮罩是否关闭引导"); });
    ShadSwitch* maskVisibleSwitch = new ShadSwitch(this);
    maskVisibleSwitch->setChecked(true);
    ExampleI18n::bind(maskVisibleSwitch, [maskVisibleSwitch]() { maskVisibleSwitch->setText(tr("显示遮罩")); });
    ShadSwitch* maskClosableSwitch = new ShadSwitch(this);
    ExampleI18n::bind(maskClosableSwitch, [maskClosableSwitch]() { maskClosableSwitch->setText(tr("点击遮罩关闭")); });
    ShadButton* optionStartButton = new ShadButton(this);
    ExampleI18n::bind(optionStartButton, [optionStartButton]() { optionStartButton->setText(tr("开始引导")); });
    ShadLabel* eventLabel = new ShadLabel(this);
    eventLabel->setColorRole(ShadThemeType::MutedForeground);
    ShadTour* optionTour = new ShadTour(this);
    optionTour->addStep(nullptr, QString(), QString());
    optionTour->addStep(maskVisibleSwitch, QString(), QString(), ShadPlacementType::Bottom, ShadPlacementType::Start);
    optionTour->addStep(maskClosableSwitch, QString(), QString(), ShadPlacementType::Bottom, ShadPlacementType::Start);
    optionTour->addStep(eventLabel, QString(), QString(), ShadPlacementType::Top, ShadPlacementType::Start);
    ExampleI18n::bind(optionTour, [optionTour]()
    {
        optionTour->setStepText(0, tr("欢迎使用"), tr("这一步没有指定目标，卡片显示在窗口中央，按右方向键或 Enter 继续。"));
        optionTour->setStepText(1, tr("显示遮罩"), tr("关闭后不再绘制半透明底色，但遮罩仍然拦截鼠标点击。"));
        optionTour->setStepText(2, tr("点击遮罩关闭"), tr("开启后点击卡片以外的区域会直接结束引导。"));
        optionTour->setStepText(3, tr("事件记录"), tr("这里显示 currentStepChanged、finished 与 closed 最近几次的触发情况。"));
    });
    connect(maskVisibleSwitch, &QAbstractButton::toggled, optionTour, &ShadTour::setMaskVisible);
    connect(maskClosableSwitch, &QAbstractButton::toggled, optionTour, &ShadTour::setMaskClosable);
    connect(optionStartButton, &QAbstractButton::clicked, optionTour, [optionTour]() { optionTour->start(); });

    const std::shared_ptr<QStringList> events = std::make_shared<QStringList>();
    const auto updateEventLabel = [eventLabel, events]() { eventLabel->setText(events->isEmpty() ? tr("最近事件：无") : tr("最近事件：%1").arg(events->join(QStringLiteral(", ")))); };
    ExampleI18n::bind(eventLabel, updateEventLabel);
    const auto recordEvent = [events, updateEventLabel](const QString& event)
    {
        events->append(event);
        while (events->size() > kMaxEventCount)
        {
            events->removeFirst();
        }
        updateEventLabel();
    };
    connect(optionTour, &ShadTour::currentStepChanged, eventLabel, [recordEvent](int index) { recordEvent(QStringLiteral("currentStepChanged(%1)").arg(index)); });
    connect(optionTour, &ShadTour::finished, eventLabel, [recordEvent]() { recordEvent(QStringLiteral("finished()")); });
    connect(optionTour, &ShadTour::closed, eventLabel, [recordEvent]() { recordEvent(QStringLiteral("closed()")); });
    addRow(optionCard, {maskVisibleSwitch, maskClosableSwitch, optionStartButton});
    addItem(optionCard, eventLabel);

    ShadCard* crossCard = addSection([] { return tr("跨窗口引导"); }, [] { return tr("步骤目标可以在其他窗口里，在 stepAboutToShow 中打开窗口；引导期间相关窗口都盖上遮罩，卡片跟随当前步骤所在的窗口"); });
    ShadButton* profileButton = createOutlineButton(ShadIconType::UserPen, this);
    ExampleI18n::bind(profileButton, [profileButton]() { profileButton->setText(tr("编辑资料")); });
    ShadButton* shareButton = createOutlineButton(ShadIconType::Share, this);
    ExampleI18n::bind(shareButton, [shareButton]() { shareButton->setText(tr("分享")); });
    ShadButton* crossStartButton = new ShadButton(this);
    ExampleI18n::bind(crossStartButton, [crossStartButton]() { crossStartButton->setText(tr("开始引导")); });
    ShadTour* crossTour = new ShadTour(this);

    _crossDialog = new ShadDialog(this);
    ShadDialog* crossDialog = _crossDialog;
    ExampleI18n::bind(crossDialog, [crossDialog]()
    {
        crossDialog->setTitle(tr("编辑资料"));
        crossDialog->setDescription(tr("这个对话框是独立窗口，由页面在 stepAboutToShow 中打开。"));
    });
    ExampleLayout::addStayOnTopButton(crossDialog);
    ShadInput* nameInput = new ShadInput(crossDialog);
    ExampleI18n::bind(nameInput, [nameInput]() { nameInput->setPlaceholderText(tr("输入昵称")); });
    crossDialog->contentLayout()->addWidget(nameInput);
    ShadButton* confirmButton = new ShadButton(QString(), ShadButtonType::Default, crossDialog);
    ExampleI18n::bind(confirmButton, [confirmButton]() { confirmButton->setText(tr("确认")); });
    crossDialog->footerLayout()->addWidget(confirmButton);
    connect(confirmButton, &QAbstractButton::clicked, crossDialog, &ShadDialog::accept);

    crossTour->addStep(profileButton, QString(), QString(), ShadPlacementType::Bottom, ShadPlacementType::Start);
    crossTour->addStep(nameInput, QString(), QString(), ShadPlacementType::Bottom);
    crossTour->addStep(confirmButton, QString(), QString(), ShadPlacementType::Top, ShadPlacementType::End);
    crossTour->addStep(shareButton, QString(), QString(), ShadPlacementType::Bottom, ShadPlacementType::Start);
    ExampleI18n::bind(crossTour, [crossTour]()
    {
        crossTour->setStepText(0, tr("编辑资料"), tr("点击这里打开编辑资料对话框，下一步引导会跟随到对话框里。"));
        crossTour->setStepText(1, tr("填写昵称"), tr("对话框是独立的窗口，卡片与镂空随步骤切换到这个窗口上。"));
        crossTour->setStepText(2, tr("确认修改"), tr("填写完成后点击确认，对话框随之关闭。"));
        crossTour->setStepText(3, tr("分享资料"), tr("回到页面，把资料分享给其他人。"));
    });
    connect(crossTour, &ShadTour::stepAboutToShow, crossDialog, [crossDialog](int index)
    {
        const bool isDialogStep = index >= kCrossDialogFirstStep && index <= kCrossDialogLastStep;
        if (isDialogStep && !crossDialog->isVisible())
        {
            crossDialog->setVisible(true);
        }
        else if (!isDialogStep && crossDialog->isVisible())
        {
            crossDialog->setVisible(false);
        }
    });
    connect(crossTour, &ShadTour::closed, crossDialog, [crossDialog]() { crossDialog->setVisible(false); });
    connect(crossStartButton, &QAbstractButton::clicked, crossTour, [crossTour]() { crossTour->start(); });
    addRow(crossCard, {profileButton, shareButton, crossStartButton});
}

TourPage::~TourPage()
{
}
