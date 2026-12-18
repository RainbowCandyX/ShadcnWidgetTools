#include "ShadFieldSet.h"

#include <QBoxLayout>
#include <QCheckBox>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QObject>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QVBoxLayout>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include "ShadCheckbox.h"
#include "ShadFieldSetPrivate.h"
#include "ShadLabel.h"
#include "ShadMaxWidthBoxLayout.h"
#include "ShadStyleHelper.h"

ShadFieldSet::ShadFieldSet(QWidget* parent)
    : QWidget(parent), d_ptr(new ShadFieldSetPrivate())
{
    Q_D(ShadFieldSet);
    d->q_ptr = this;
    // 设置最大宽度后，自动换行的说明文字按实际宽度计算高度
    d->_layout = new ShadMaxWidthBoxLayout(QBoxLayout::TopToBottom, this);
    d->_layout->setContentsMargins(0, 0, 0, 0);
    d->_layout->setSpacing(0);

    d->_checkbox = new ShadCheckbox(this);
    d->_checkbox->setChecked(true);
    d->_checkbox->hide();
    connect(d->_checkbox, &QCheckBox::toggled, this, [this, d](bool checked)
    {
        d->_content->setEnabled(!d->_isCheckable || checked);
        Q_EMIT toggled(checked);
    });
    d->_legendLabel = new ShadLabel(this);
    d->_legendLabel->setWordWrap(true);
    d->_legendLabel->installEventFilter(this);
    d->applyLegendFont();
    d->_descriptionLabel = new ShadLabel(this);
    d->_descriptionLabel->setColorRole(ShadThemeType::MutedForeground);
    d->_descriptionLabel->setWordWrap(true);
    ShadStyleHelper::applyFont(d->_descriptionLabel, 14, QFont::Normal);
    d->_content = new QWidget(this);
    d->_contentLayout = new QVBoxLayout(d->_content);
    d->_contentLayout->setContentsMargins(0, 0, 0, 0);
    d->_contentLayout->setSpacing(ShadFieldSetPrivate::kContentGap);

    d->_legendSpacer = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    d->_descriptionSpacer = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    QHBoxLayout* legendRow = new QHBoxLayout();
    legendRow->setContentsMargins(0, 0, 0, 0);
    legendRow->setSpacing(ShadFieldSetPrivate::kCheckboxGap);
    legendRow->addWidget(d->_checkbox, 0, Qt::AlignTop);
    legendRow->addWidget(d->_legendLabel, 1);
    d->_layout->addLayout(legendRow);
    d->_layout->addItem(d->_legendSpacer);
    d->_layout->addWidget(d->_descriptionLabel);
    d->_layout->addItem(d->_descriptionSpacer);
    d->_layout->addWidget(d->_content);
    d->updateHeader();
}

ShadFieldSet::ShadFieldSet(const QString& legend, const QString& description, QWidget* parent)
    : ShadFieldSet(parent)
{
    setLegend(legend);
    setDescription(description);
}

ShadFieldSet::~ShadFieldSet()
{
}

void ShadFieldSet::setLegend(const QString& legend)
{
    Q_D(ShadFieldSet);
    d->_legendLabel->setText(legend);
    d->updateHeader();
}

QString ShadFieldSet::getLegend() const
{
    Q_D(const ShadFieldSet);
    return d->_legendLabel->text();
}

void ShadFieldSet::setLegendVariant(ShadFieldType::LegendVariant variant)
{
    Q_D(ShadFieldSet);
    d->_legendVariant = variant;
    d->applyLegendFont();
}

ShadFieldType::LegendVariant ShadFieldSet::getLegendVariant() const
{
    Q_D(const ShadFieldSet);
    return d->_legendVariant;
}

void ShadFieldSet::setDescription(const QString& description)
{
    Q_D(ShadFieldSet);
    d->_descriptionLabel->setText(description);
    d->updateHeader();
}

QString ShadFieldSet::getDescription() const
{
    Q_D(const ShadFieldSet);
    return d->_descriptionLabel->text();
}

void ShadFieldSet::addWidget(QWidget* widget)
{
    Q_D(ShadFieldSet);
    if (widget != nullptr)
    {
        d->_contentLayout->addWidget(widget);
    }
}

QVBoxLayout* ShadFieldSet::contentLayout() const
{
    Q_D(const ShadFieldSet);
    return d->_contentLayout;
}

void ShadFieldSet::setCheckable(bool checkable)
{
    Q_D(ShadFieldSet);
    if (d->_isCheckable == checkable)
    {
        return;
    }
    d->_isCheckable = checkable;
    d->_content->setEnabled(!checkable || d->_checkbox->isChecked());
    d->updateHeader();
}

bool ShadFieldSet::isCheckable() const
{
    Q_D(const ShadFieldSet);
    return d->_isCheckable;
}

void ShadFieldSet::setChecked(bool checked)
{
    Q_D(ShadFieldSet);
    d->_checkbox->setChecked(checked);
}

bool ShadFieldSet::isChecked() const
{
    Q_D(const ShadFieldSet);
    return d->_checkbox->isChecked();
}

bool ShadFieldSet::eventFilter(QObject* watched, QEvent* event)
{
    Q_D(ShadFieldSet);
    if (watched == d->_legendLabel && d->_isCheckable && event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton)
    {
        d->_checkbox->toggle();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}
