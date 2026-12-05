#include "ShadGraphEdge.h"

ShadGraphEdge::ShadGraphEdge(const QString& sourceId, const QString& targetId, QObject* parent)
    : QObject(parent), _sourceId(sourceId), _targetId(targetId)
{
}

ShadGraphEdge::~ShadGraphEdge()
{
}

QString ShadGraphEdge::getSourceId() const
{
    return _sourceId;
}

QString ShadGraphEdge::getTargetId() const
{
    return _targetId;
}

void ShadGraphEdge::setLabel(const QString& label)
{
    if (_label == label)
    {
        return;
    }
    _label = label;
    Q_EMIT changed();
}

QString ShadGraphEdge::getLabel() const
{
    return _label;
}

void ShadGraphEdge::setColor(ShadThemeType::ThemeColor color)
{
    if (_color == color)
    {
        return;
    }
    _color = color;
    Q_EMIT changed();
}

ShadThemeType::ThemeColor ShadGraphEdge::getColor() const
{
    return _color;
}

void ShadGraphEdge::setStyle(ShadGraphType::EdgeStyle style)
{
    if (_style == style)
    {
        return;
    }
    _style = style;
    Q_EMIT changed();
}

ShadGraphType::EdgeStyle ShadGraphEdge::getStyle() const
{
    return _style;
}

void ShadGraphEdge::setWidth(qreal width)
{
    const qreal value = qMax(0.5, width);
    if (qFuzzyCompare(_width, value))
    {
        return;
    }
    _width = value;
    Q_EMIT changed();
}

qreal ShadGraphEdge::getWidth() const
{
    return _width;
}

void ShadGraphEdge::setDirected(bool directed)
{
    if (_isDirected == directed)
    {
        return;
    }
    _isDirected = directed;
    Q_EMIT changed();
}

bool ShadGraphEdge::isDirected() const
{
    return _isDirected;
}

void ShadGraphEdge::setWeight(qreal weight)
{
    _weight = weight;
}

qreal ShadGraphEdge::getWeight() const
{
    return _weight;
}

void ShadGraphEdge::setToolTip(const QString& toolTip)
{
    _toolTip = toolTip;
}

QString ShadGraphEdge::getToolTip() const
{
    return _toolTip;
}
