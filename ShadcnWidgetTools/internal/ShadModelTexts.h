#ifndef SHADMODELTEXTS_H
#define SHADMODELTEXTS_H

#include <QString>
#include <QStringList>

class QAbstractItemModel;

// 按行列读写模型文字，ShadTable 与 ShadDataTable 共用；model 为 nullptr 时不处理
namespace ShadModelTexts
{
    // 列数调整为 labels 的个数
    void setHeaderLabels(QAbstractItemModel* model, const QStringList& labels);
    // texts 多于列数时补列，row 超出范围时加到末尾；返回行号，失败时返回 -1
    int insertRow(QAbstractItemModel* model, int row, const QStringList& texts);
    void removeRow(QAbstractItemModel* model, int row);
    void clearRows(QAbstractItemModel* model);
    int rowCount(const QAbstractItemModel* model);
    int columnCount(const QAbstractItemModel* model);
    void setItemText(QAbstractItemModel* model, int row, int column, const QString& text);
    QString itemText(const QAbstractItemModel* model, int row, int column);
    void setRowTexts(QAbstractItemModel* model, int row, const QStringList& texts);
    QStringList rowTexts(const QAbstractItemModel* model, int row);
} // namespace ShadModelTexts

#endif // SHADMODELTEXTS_H
