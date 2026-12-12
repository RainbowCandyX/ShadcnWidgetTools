#ifndef SHADTABLEROWHEADER_H
#define SHADTABLEROWHEADER_H

#include <QHeaderView>
#include <QSize>
#include <QString>

class QPaintEvent;

// ShadTable 的行表头，不对外导出：显示模型的纵向表头文字，text-sm text-muted-foreground
class ShadTableRowHeader : public QHeaderView
{
    Q_OBJECT

    public:
        explicit ShadTableRowHeader(QWidget* parent = nullptr);
        ~ShadTableRowHeader() override;

        QSize sizeHint() const override;

    protected:
        void paintEvent(QPaintEvent* event) override;

    private:
        QString rowText(int row) const;
};

#endif // SHADTABLEROWHEADER_H
