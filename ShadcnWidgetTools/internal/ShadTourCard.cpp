#include "ShadTourCard.h"

#include <QAbstractButton>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QRectF>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <initializer_list>

#include "ShadButton.h"
#include "ShadDef.h"
#include "ShadIconType.h"
#include "ShadLabel.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

namespace
{
    // 1px 边框 + p-4，标题与描述 gap-1，内容与底部操作区 gap-4，按钮间距 gap-2
    constexpr int kBorderWidth = 1;
    constexpr int kPadding = 16;
    constexpr int kHeaderGap = 4;
    constexpr int kSectionGap = 16;
    constexpr int kButtonGap = 8;
} // namespace

ShadTourCard::ShadTourCard(QWidget* parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    ShadStyleHelper::applyFont(this, 14, QFont::Normal);
    // 按按钮的可视边缘对齐
    const int ring = ShadStyleHelper::kFocusRingWidth;
    const int inset = kShadowMargin + kBorderWidth + kPadding - ring;

    QVBoxLayout* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(inset, inset, inset, inset);
    rootLayout->setSpacing(kSectionGap - ring);

    QVBoxLayout* textLayout = new QVBoxLayout();
    textLayout->setContentsMargins(ring, ring, ring, 0);
    textLayout->setSpacing(kHeaderGap);
    _titleLabel = new ShadLabel(this);
    _titleLabel->setColorRole(ShadThemeType::PopoverForeground);
    _titleLabel->setWordWrap(true);
    ShadStyleHelper::applyFont(_titleLabel, 14, QFont::DemiBold);
    _descriptionLabel = new ShadLabel(this);
    _descriptionLabel->setColorRole(ShadThemeType::MutedForeground);
    _descriptionLabel->setWordWrap(true);
    ShadStyleHelper::applyFont(_descriptionLabel, 14, QFont::Normal);
    textLayout->addWidget(_titleLabel);
    textLayout->addWidget(_descriptionLabel);

    _closeButton = new ShadButton(QString(), ShadButtonType::Ghost, this);
    _closeButton->setButtonSize(ShadButtonType::IconExtraSmall);
    _closeButton->setShadIcon(ShadIconType::X);
    _closeButton->setAutoDefault(false);

    QHBoxLayout* headerLayout = new QHBoxLayout();
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(kButtonGap);
    headerLayout->addLayout(textLayout, 1);
    headerLayout->addWidget(_closeButton, 0, Qt::AlignTop);
    rootLayout->addLayout(headerLayout);

    _stepLabel = new ShadLabel(this);
    _stepLabel->setColorRole(ShadThemeType::MutedForeground);
    ShadStyleHelper::applyFont(_stepLabel, 14, QFont::Normal);
    _previousButton = new ShadButton(QString(), ShadButtonType::Outline, this);
    _previousButton->setButtonSize(ShadButtonType::Small);
    _previousButton->setAutoDefault(false);
    _nextButton = new ShadButton(QString(), ShadButtonType::Default, this);
    _nextButton->setButtonSize(ShadButtonType::Small);
    _nextButton->setAutoDefault(false);

    QHBoxLayout* footerLayout = new QHBoxLayout();
    footerLayout->setContentsMargins(0, 0, 0, 0);
    footerLayout->setSpacing(kButtonGap - 2 * ring);
    footerLayout->addSpacing(ring);
    footerLayout->addWidget(_stepLabel);
    footerLayout->addStretch(1);
    footerLayout->addWidget(_previousButton);
    footerLayout->addWidget(_nextButton);
    rootLayout->addLayout(footerLayout);

    for (ShadButton* button : {_closeButton, _previousButton, _nextButton})
    {
        button->installEventFilter(this);
    }
    connect(_closeButton, &QAbstractButton::clicked, this, &ShadTourCard::closeRequested);
    connect(_previousButton, &QAbstractButton::clicked, this, &ShadTourCard::previousRequested);
    connect(_nextButton, &QAbstractButton::clicked, this, &ShadTourCard::nextRequested);
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
    retranslate();
}

ShadTourCard::~ShadTourCard()
{
}

void ShadTourCard::setContent(const QString& title, const QString& description, int index, int count)
{
    _index = index;
    _count = count;
    _titleLabel->setText(title);
    _titleLabel->setVisible(!title.isEmpty());
    _descriptionLabel->setText(description);
    _descriptionLabel->setVisible(!description.isEmpty());
    _stepLabel->setText(QStringLiteral("%1 / %2").arg(index + 1).arg(count));
    const bool hasPrevious = index > 0;
    if (!hasPrevious && _previousButton->hasFocus())
    {
        setFocus(Qt::OtherFocusReason);
    }
    _previousButton->setVisible(hasPrevious);
    retranslate();
}

QSize ShadTourCard::cardSize() const
{
    const int fullWidth = kCardWidth + 2 * kShadowMargin;
    const int fullHeight = hasHeightForWidth() ? heightForWidth(fullWidth) : sizeHint().height();
    return QSize(kCardWidth, qMax(fullHeight, minimumSizeHint().height()) - 2 * kShadowMargin);
}

QRect ShadTourCard::cardRect() const
{
    return rect().adjusted(kShadowMargin, kShadowMargin, -kShadowMargin, -kShadowMargin);
}

bool ShadTourCard::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress && watched->isWidgetType() && isAncestorOf(static_cast<QWidget*>(watched)))
    {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Left || key == Qt::Key_Right)
        {
            handleKey(key);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ShadTourCard::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
    {
        retranslate();
    }
    QWidget::changeEvent(event);
}

void ShadTourCard::keyPressEvent(QKeyEvent* event)
{
    if (handleKey(event->key()))
    {
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void ShadTourCard::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    using namespace ShadStyleHelper;
    const QRectF card = cardRect();
    const qreal radius = shadTheme->getRadius(ShadThemeType::Large);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    drawShadowMd(&painter, card, radius);
    fillRoundedRect(&painter, card, radius, shadTheme->getColor(ShadThemeType::Popover));
    strokeRoundedRect(&painter, card, radius, shadTheme->getColor(ShadThemeType::Border));
}

bool ShadTourCard::handleKey(int key)
{
    switch (key)
    {
        case Qt::Key_Escape:
            Q_EMIT closeRequested();
            return true;
        case Qt::Key_Left:
            Q_EMIT previousRequested();
            return true;
        case Qt::Key_Right:
        case Qt::Key_Return:
        case Qt::Key_Enter:
            Q_EMIT nextRequested();
            return true;
        default:
            break;
    }
    return false;
}

void ShadTourCard::retranslate()
{
    _previousButton->setText(tr("上一步"));
    _nextButton->setText(_index + 1 >= _count ? tr("完成") : tr("下一步"));
    _closeButton->setToolTip(tr("关闭"));
}
