#include "ShadModelTexts.h"

#include <QAbstractItemModel>
#include <QModelIndex>
#include <QVariant>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

namespace ShadModelTexts
{
    void setHeaderLabels(QAbstractItemModel* model, const QStringList& labels)
    {
        if (model == nullptr)
        {
            return;
        }
        const int count = int(labels.size());
        const int current = model->columnCount();
        if (count > current)
        {
            model->insertColumns(current, count - current);
        }
        else if (count < current)
        {
            model->removeColumns(count, current - count);
        }
        const int columns = qMin(count, model->columnCount());
        for (int column = 0; column < columns; ++column)
        {
            model->setHeaderData(column, Qt::Horizontal, labels.at(column));
        }
    }

    int insertRow(QAbstractItemModel* model, int row, const QStringList& texts)
    {
        if (model == nullptr)
        {
            return -1;
        }
        const int columns = model->columnCount();
        if (texts.size() > columns)
        {
            model->insertColumns(columns, int(texts.size()) - columns);
        }
        const int target = row < 0 || row > model->rowCount() ? model->rowCount() : row;
        if (!model->insertRow(target))
        {
            return -1;
        }
        setRowTexts(model, target, texts);
        return target;
    }

    void removeRow(QAbstractItemModel* model, int row)
    {
        if (model != nullptr)
        {
            model->removeRow(row);
        }
    }

    void clearRows(QAbstractItemModel* model)
    {
        if (model != nullptr && model->rowCount() > 0)
        {
            model->removeRows(0, model->rowCount());
        }
    }

    int rowCount(const QAbstractItemModel* model)
    {
        return model != nullptr ? model->rowCount() : 0;
    }

    int columnCount(const QAbstractItemModel* model)
    {
        return model != nullptr ? model->columnCount() : 0;
    }

    void setItemText(QAbstractItemModel* model, int row, int column, const QString& text)
    {
        if (model != nullptr)
        {
            model->setData(model->index(row, column), text);
        }
    }

    QString itemText(const QAbstractItemModel* model, int row, int column)
    {
        return model != nullptr ? model->index(row, column).data().toString() : QString();
    }

    void setRowTexts(QAbstractItemModel* model, int row, const QStringList& texts)
    {
        if (model == nullptr)
        {
            return;
        }
        const int columns = qMin(int(texts.size()), model->columnCount());
        for (int column = 0; column < columns; ++column)
        {
            model->setData(model->index(row, column), texts.at(column));
        }
    }

    QStringList rowTexts(const QAbstractItemModel* model, int row)
    {
        QStringList texts;
        if (model == nullptr || row < 0 || row >= model->rowCount())
        {
            return texts;
        }
        const int columns = model->columnCount();
        for (int column = 0; column < columns; ++column)
        {
            texts.append(model->index(row, column).data().toString());
        }
        return texts;
    }
} // namespace ShadModelTexts
