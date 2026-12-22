#include "ShadDataTableFilterModel.h"

#include <QAbstractItemModel>
#include <QDateTime>
#include <QMetaType>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

bool ShadDataTableFilter::isActive() const
{
    switch (type)
    {
        case ShadTableType::NoFilter:
            return false;
        case ShadTableType::TextFilter:
            return !text.isEmpty();
        case ShadTableType::SelectFilter:
            return !values.isEmpty();
        case ShadTableType::NumberFilter:
        case ShadTableType::DateFilter:
            return minimum.isValid() || maximum.isValid();
    }
    return false;
}

ShadDataTableFilterModel::ShadDataTableFilterModel(QObject* parent)
    : QSortFilterProxyModel(parent)
{
}

ShadDataTableFilterModel::~ShadDataTableFilterModel()
{
}

void ShadDataTableFilterModel::setColumnFilters(const QHash<int, ShadDataTableFilter>& filters)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    _filters = filters;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    _filters = filters;
    invalidateFilter();
#endif
}

void ShadDataTableFilterModel::setFilteringEnabled(bool enabled)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    _isFilteringEnabled = enabled;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    _isFilteringEnabled = enabled;
    invalidateFilter();
#endif
}

QDate ShadDataTableFilterModel::toDate(const QVariant& value)
{
    return value.userType() == QMetaType::QDateTime ? value.toDateTime().toLocalTime().date() : value.toDate();
}

bool ShadDataTableFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const
{
    if (!_isFilteringEnabled)
    {
        return true;
    }
    if (!QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent))
    {
        return false;
    }
    for (auto iterator = _filters.cbegin(); iterator != _filters.cend(); ++iterator)
    {
        if (iterator.value().isActive() && !acceptsCell(sourceModel()->index(sourceRow, iterator.key(), sourceParent), iterator.value()))
        {
            return false;
        }
    }
    return true;
}

bool ShadDataTableFilterModel::acceptsCell(const QModelIndex& index, const ShadDataTableFilter& filter) const
{
    const QVariant displayValue = index.data(Qt::DisplayRole);
    switch (filter.type)
    {
        case ShadTableType::NoFilter:
            return true;
        case ShadTableType::TextFilter:
            return displayValue.toString().contains(filter.text, Qt::CaseInsensitive);
        case ShadTableType::SelectFilter:
            return filter.values.contains(displayValue.toString());
        case ShadTableType::NumberFilter:
        {
            // 优先使用排序角色中的原始数值
            bool isNumber = false;
            double number = index.data(sortRole()).toDouble(&isNumber);
            if (!isNumber)
            {
                number = displayValue.toDouble(&isNumber);
            }
            return isNumber && (!filter.minimum.isValid() || number >= filter.minimum.toDouble()) && (!filter.maximum.isValid() || number <= filter.maximum.toDouble());
        }
        case ShadTableType::DateFilter:
        {
            QDate date = toDate(index.data(sortRole()));
            if (!date.isValid())
            {
                date = toDate(displayValue);
            }
            return date.isValid() && (!filter.minimum.isValid() || date >= toDate(filter.minimum)) && (!filter.maximum.isValid() || date <= toDate(filter.maximum));
        }
    }
    return true;
}
