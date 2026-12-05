#ifndef SHADGRAPHEDGE_H
#define SHADGRAPHEDGE_H

#include <QObject>
#include <QString>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadProperty.h"

class ShadGraphView;
class ShadGraphViewPrivate;

// 由 ShadGraphView::addEdge 创建并持有
class SHADCN_EXPORT ShadGraphEdge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sourceId READ getSourceId CONSTANT)
    Q_PROPERTY(QString targetId READ getTargetId CONSTANT)
    Q_PROPERTY(QString label READ getLabel WRITE setLabel)
    Q_PROPERTY(ShadThemeType::ThemeColor color READ getColor WRITE setColor)
    Q_PROPERTY(ShadGraphType::EdgeStyle style READ getStyle WRITE setStyle)
    Q_PROPERTY(qreal width READ getWidth WRITE setWidth)
    Q_PROPERTY(bool directed READ isDirected WRITE setDirected)
    Q_PROPERTY(qreal weight READ getWeight WRITE setWeight)
    Q_PROPERTY(QString toolTip READ getToolTip WRITE setToolTip)

    public:
        ~ShadGraphEdge() override;

        QString getSourceId() const;
        QString getTargetId() const;

        // 显示在连线中点
        void setLabel(const QString& label);
        QString getLabel() const;

        void setColor(ShadThemeType::ThemeColor color);
        ShadThemeType::ThemeColor getColor() const;

        void setStyle(ShadGraphType::EdgeStyle style);
        ShadGraphType::EdgeStyle getStyle() const;

        void setWidth(qreal width);
        qreal getWidth() const;

        // 在 target 一端画箭头
        void setDirected(bool directed);
        bool isDirected() const;

        // 力导向布局中理想长度的比例，下一次 relayout 生效
        void setWeight(qreal weight);
        qreal getWeight() const;

        void setToolTip(const QString& toolTip);
        QString getToolTip() const;

    Q_SIGNALS:
        void changed();

    private:
        ShadGraphEdge(const QString& sourceId, const QString& targetId, QObject* parent);

        friend class ShadGraphView;
        friend class ShadGraphViewPrivate;

        QString _sourceId;
        QString _targetId;
        QString _label;
        QString _toolTip;
        ShadThemeType::ThemeColor _color{ShadThemeType::Border};
        ShadGraphType::EdgeStyle _style{ShadGraphType::Solid};
        qreal _width{1.5};
        qreal _weight{1.0};
        bool _isDirected{false};
};

#endif // SHADGRAPHEDGE_H
