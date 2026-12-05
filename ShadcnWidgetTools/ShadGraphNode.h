#ifndef SHADGRAPHNODE_H
#define SHADGRAPHNODE_H

#include <QObject>
#include <QPointF>
#include <QString>
#include <QVariant>

#include "ShadDef.h"
#include "ShadIconType.h"
#include "ShadProperty.h"

class ShadGraphView;
class ShadGraphViewPrivate;

// 由 ShadGraphView::addNode 创建并持有
class SHADCN_EXPORT ShadGraphNode : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString id READ getId CONSTANT)
    Q_PROPERTY(QString label READ getLabel WRITE setLabel)
    Q_PROPERTY(QString description READ getDescription WRITE setDescription)
    Q_PROPERTY(ShadThemeType::ThemeColor color READ getColor WRITE setColor)
    Q_PROPERTY(QString badgeText READ getBadgeText WRITE setBadgeText)
    Q_PROPERTY(ShadGraphType::EdgeStyle borderStyle READ getBorderStyle WRITE setBorderStyle)
    Q_PROPERTY(QString toolTip READ getToolTip WRITE setToolTip)
    Q_PROPERTY(QVariant data READ getData WRITE setData)
    Q_PROPERTY(QPointF position READ getPosition WRITE setPosition)
    Q_PROPERTY(bool pinned READ isPinned WRITE setPinned)

    public:
        ~ShadGraphNode() override;

        QString getId() const;

        void setLabel(const QString& label);
        QString getLabel() const;

        void setDescription(const QString& description);
        QString getDescription() const;

        // None 时显示 label 的首字符
        void setIcon(ShadIconType::IconName icon);
        ShadIconType::IconName getIcon() const;

        void setColor(ShadThemeType::ThemeColor color);
        ShadThemeType::ThemeColor getColor() const;

        void setBadgeText(const QString& text);
        QString getBadgeText() const;

        // Solid 不画描边
        void setBorderStyle(ShadGraphType::EdgeStyle style);
        ShadGraphType::EdgeStyle getBorderStyle() const;

        void setToolTip(const QString& toolTip);
        QString getToolTip() const;

        void setData(const QVariant& data);
        QVariant getData() const;

        // 同时固定节点
        void setPosition(const QPointF& position);
        QPointF getPosition() const;

        // 固定的节点在自动布局时不移动
        void setPinned(bool pinned);
        bool isPinned() const;

    Q_SIGNALS:
        void changed();

    private:
        ShadGraphNode(const QString& id, QObject* parent);

        friend class ShadGraphView;
        friend class ShadGraphViewPrivate;

        QString _id;
        QString _label;
        QString _description;
        QString _badgeText;
        QString _toolTip;
        QVariant _data;
        QPointF _position;
        ShadIconType::IconName _icon{ShadIconType::None};
        ShadThemeType::ThemeColor _color{ShadThemeType::Primary};
        ShadGraphType::EdgeStyle _borderStyle{ShadGraphType::Solid};
        bool _isPinned{false};
        bool _isPlaced{false};
};

#endif // SHADGRAPHNODE_H
