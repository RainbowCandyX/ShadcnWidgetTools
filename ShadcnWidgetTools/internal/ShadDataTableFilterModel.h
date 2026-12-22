#ifndef SHADDATATABLEFILTERMODEL_H
#define SHADDATATABLEFILTERMODEL_H

#include <QDate>
#include <QHash>
#include <QModelIndex>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QVariant>

#include "ShadDef.h"

// ShadDataTable 一列的筛选条件
struct ShadDataTableFilter
{
    ShadTableType::FilterType type{ShadTableType::NoFilter};
    QString text;
    QStringList values;
    // 无效时不限制，范围包含两端
    QVariant minimum;
    QVariant maximum;

    bool isActive() const;
};

// ShadDataTable 的排序筛选代理，基类的单列筛选与各列条件同时生效，不对外导出
class ShadDataTableFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT

    public:
        explicit ShadDataTableFilterModel(QObject* parent = nullptr);
        ~ShadDataTableFilterModel() override;

        void setColumnFilters(const QHash<int, ShadDataTableFilter>& filters);
        // 服务端分页时关闭
        void setFilteringEnabled(bool enabled);

        static QDate toDate(const QVariant& value);

    protected:
        bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

    private:
        bool acceptsCell(const QModelIndex& index, const ShadDataTableFilter& filter) const;

        QHash<int, ShadDataTableFilter> _filters;
        bool _isFilteringEnabled{true};
};

#endif // SHADDATATABLEFILTERMODEL_H
