#ifndef SHADDATATABLEFILTERPANEL_H
#define SHADDATATABLEFILTERPANEL_H

#include <QStringList>
#include <QWidget>

#include "ShadDataTableFilterModel.h"

class QVBoxLayout;

// ShadDataTable 表头漏斗按钮弹出的筛选面板，不对外导出
class ShadDataTableFilterPanel : public QWidget
{
    Q_OBJECT

    public:
        // options 为 SelectFilter 的候选值
        ShadDataTableFilterPanel(const ShadDataTableFilter& filter, const QStringList& options, QWidget* parent = nullptr);
        ~ShadDataTableFilterPanel() override;

    Q_SIGNALS:
        void filterEdited(const ShadDataTableFilter& filter);
        void clearRequested();

    private:
        void addTextInput(QVBoxLayout* layout);
        void addOptionList(QVBoxLayout* layout, const QStringList& options);
        void addNumberRange(QVBoxLayout* layout);
        void addDateRange(QVBoxLayout* layout);

        ShadDataTableFilter _filter;
};

#endif // SHADDATATABLEFILTERPANEL_H
