#include "ShadGraphNode.h"

ShadGraphNode::ShadGraphNode(const QString& id, QObject* parent)
    : QObject(parent), _id(id)
{
}

ShadGraphNode::~ShadGraphNode()
{
}

QString ShadGraphNode::getId() const
{
    return _id;
}

void ShadGraphNode::setLabel(const QString& label)
{
    if (_label == label)
    {
        return;
    }
    _label = label;
    Q_EMIT changed();
}

QString ShadGraphNode::getLabel() const
{
    return _label;
}

void ShadGraphNode::setDescription(const QString& description)
{
    if (_description == description)
    {
        return;
    }
    _description = description;
    Q_EMIT changed();
}

QString ShadGraphNode::getDescription() const
{
    return _description;
}

void ShadGraphNode::setIcon(ShadIconType::IconName icon)
{
    if (_icon == icon)
    {
        return;
    }
    _icon = icon;
    Q_EMIT changed();
}

ShadIconType::IconName ShadGraphNode::getIcon() const
{
    return _icon;
}

void ShadGraphNode::setColor(ShadThemeType::ThemeColor color)
{
    if (_color == color)
    {
        return;
    }
    _color = color;
    Q_EMIT changed();
}

ShadThemeType::ThemeColor ShadGraphNode::getColor() const
{
    return _color;
}

void ShadGraphNode::setBadgeText(const QString& text)
{
    if (_badgeText == text)
    {
        return;
    }
    _badgeText = text;
    Q_EMIT changed();
}

QString ShadGraphNode::getBadgeText() const
{
    return _badgeText;
}

void ShadGraphNode::setBorderStyle(ShadGraphType::EdgeStyle style)
{
    if (_borderStyle == style)
    {
        return;
    }
    _borderStyle = style;
    Q_EMIT changed();
}

ShadGraphType::EdgeStyle ShadGraphNode::getBorderStyle() const
{
    return _borderStyle;
}

void ShadGraphNode::setToolTip(const QString& toolTip)
{
    _toolTip = toolTip;
}

QString ShadGraphNode::getToolTip() const
{
    return _toolTip;
}

void ShadGraphNode::setData(const QVariant& data)
{
    _data = data;
}

QVariant ShadGraphNode::getData() const
{
    return _data;
}

void ShadGraphNode::setPosition(const QPointF& position)
{
    if (_position == position && _isPinned && _isPlaced)
    {
        return;
    }
    _position = position;
    _isPinned = true;
    _isPlaced = true;
    Q_EMIT changed();
}

QPointF ShadGraphNode::getPosition() const
{
    return _position;
}

void ShadGraphNode::setPinned(bool pinned)
{
    if (_isPinned == pinned)
    {
        return;
    }
    _isPinned = pinned;
    Q_EMIT changed();
}

bool ShadGraphNode::isPinned() const
{
    return _isPinned;
}
