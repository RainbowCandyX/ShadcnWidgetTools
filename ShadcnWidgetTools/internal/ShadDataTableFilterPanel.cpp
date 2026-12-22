#include "ShadDataTableFilterPanel.h"

#include <QAbstractButton>
#include <QDate>
#include <QDoubleValidator>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLocale>
#include <QString>
#include <QVBoxLayout>
#include <QVariant>
#include <QtGlobal>

#include "ShadButton.h"
#include "ShadCheckbox.h"
#include "ShadDatePicker.h"
#include "ShadDef.h"
#include "ShadInput.h"
#include "ShadScrollArea.h"

namespace
{
    constexpr int kSpacing = 8;
    constexpr int kOptionSpacing = 4;
    constexpr int kMaxListHeight = 240;
    // double 可以无损往返的十进制位数
    constexpr int kNumberPrecision = 15;
} // namespace

ShadDataTableFilterPanel::ShadDataTableFilterPanel(const ShadDataTableFilter& filter, const QStringList& options, QWidget* parent)
    : QWidget(parent), _filter(filter)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(kSpacing);
    switch (_filter.type)
    {
        case ShadTableType::NoFilter:
            break;
        case ShadTableType::TextFilter:
            addTextInput(layout);
            break;
        case ShadTableType::SelectFilter:
            addOptionList(layout, options);
            break;
        case ShadTableType::NumberFilter:
            addNumberRange(layout);
            break;
        case ShadTableType::DateFilter:
            addDateRange(layout);
            break;
    }
    ShadButton* clearButton = new ShadButton(tr("清除"), ShadButtonType::Outline, this);
    clearButton->setButtonSize(ShadButtonType::Small);
    connect(clearButton, &QAbstractButton::clicked, this, &ShadDataTableFilterPanel::clearRequested);
    layout->addWidget(clearButton);
}

ShadDataTableFilterPanel::~ShadDataTableFilterPanel()
{
}

void ShadDataTableFilterPanel::addTextInput(QVBoxLayout* layout)
{
    ShadInput* input = new ShadInput(this);
    input->setText(_filter.text);
    input->setPlaceholderText(tr("包含文字"));
    connect(input, &QLineEdit::textChanged, this, [this](const QString& text)
    {
        _filter.text = text;
        Q_EMIT filterEdited(_filter);
    });
    layout->addWidget(input);
}

void ShadDataTableFilterPanel::addOptionList(QVBoxLayout* layout, const QStringList& options)
{
    ShadScrollArea* scrollArea = new ShadScrollArea(this);
    QWidget* list = new QWidget();
    QVBoxLayout* listLayout = new QVBoxLayout(list);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(kOptionSpacing);
    for (const QString& option : options)
    {
        ShadCheckbox* checkbox = new ShadCheckbox(option.isEmpty() ? tr("（空）") : option, list);
        checkbox->setChecked(_filter.values.contains(option));
        connect(checkbox, &QAbstractButton::toggled, this, [this, option](bool checked)
        {
            _filter.values.removeAll(option);
            if (checked)
            {
                _filter.values.append(option);
            }
            Q_EMIT filterEdited(_filter);
        });
        listLayout->addWidget(checkbox);
    }
    listLayout->addStretch(1);
    scrollArea->setWidgetResizable(true);
    scrollArea->setWidget(list);
    scrollArea->setFixedHeight(qMin(list->sizeHint().height(), kMaxListHeight));
    layout->addWidget(scrollArea);
}

void ShadDataTableFilterPanel::addNumberRange(QVBoxLayout* layout)
{
    QHBoxLayout* rangeLayout = new QHBoxLayout();
    rangeLayout->setContentsMargins(0, 0, 0, 0);
    rangeLayout->setSpacing(kSpacing);
    const auto addInput = [this, rangeLayout](const QString& placeholder, QVariant ShadDataTableFilter::* bound)
    {
        ShadInput* input = new ShadInput(this);
        QDoubleValidator* validator = new QDoubleValidator(input);
        validator->setLocale(QLocale::c());
        validator->setNotation(QDoubleValidator::StandardNotation);
        input->setValidator(validator);
        input->setPlaceholderText(placeholder);
        if ((_filter.*bound).isValid())
        {
            input->setText(QLocale::c().toString((_filter.*bound).toDouble(), 'g', kNumberPrecision));
        }
        connect(input, &QLineEdit::textChanged, this, [this, bound](const QString& text)
        {
            bool isNumber = false;
            const double number = QLocale::c().toDouble(text, &isNumber);
            _filter.*bound = isNumber ? QVariant(number) : QVariant();
            Q_EMIT filterEdited(_filter);
        });
        rangeLayout->addWidget(input, 1);
    };
    addInput(tr("最小值"), &ShadDataTableFilter::minimum);
    addInput(tr("最大值"), &ShadDataTableFilter::maximum);
    layout->addLayout(rangeLayout);
}

void ShadDataTableFilterPanel::addDateRange(QVBoxLayout* layout)
{
    const auto addPicker = [this, layout](const QString& placeholder, QVariant ShadDataTableFilter::* bound)
    {
        ShadDatePicker* picker = new ShadDatePicker(this);
        picker->setPlaceholderText(placeholder);
        picker->setEditable(true);
        if ((_filter.*bound).isValid())
        {
            picker->setDate(ShadDataTableFilterModel::toDate(_filter.*bound));
        }
        connect(picker, &ShadDatePicker::dateChanged, this, [this, bound](const QDate& date)
        {
            _filter.*bound = date.isValid() ? QVariant(date) : QVariant();
            Q_EMIT filterEdited(_filter);
        });
        layout->addWidget(picker);
    };
    addPicker(tr("开始日期"), &ShadDataTableFilter::minimum);
    addPicker(tr("结束日期"), &ShadDataTableFilter::maximum);
}
