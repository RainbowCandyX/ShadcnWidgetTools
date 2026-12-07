#include "ShadJsonViewPrivate.h"

#include <QAction>
#include <QChar>
#include <QColor>
#include <QCursor>
#include <QFont>
#include <QFontMetricsF>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLocale>
#include <QObject>
#include <QPainter>
#include <QPointF>
#include <QRectF>
#include <QScrollBar>
#include <QSize>
#include <QStringList>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtMath>

#include <limits>

#include "ShadCodeHighlighter.h"
#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadIcon.h"
#include "ShadIconType.h"
#include "ShadJsonView.h"
#include "ShadKbd.h"
#include "ShadTheme.h"

namespace
{
    constexpr int kMaxTextLength = 1000;
    constexpr int kWideCharStart = 0x2E80;
    constexpr int kContainerUnits = 3;

    int displayUnits(const QString& text)
    {
        int units = 0;
        for (const QChar ch : text)
        {
            units += ch.unicode() >= kWideCharStart ? 2 : 1;
        }
        return units;
    }

    int digitCount(int value)
    {
        int count = 1;
        while (value >= 10)
        {
            value /= 10;
            ++count;
        }
        return count;
    }

    QString quoted(const QString& text)
    {
        const qsizetype length = qMin<qsizetype>(text.size(), kMaxTextLength);
        QString result;
        result.reserve(length + 3);
        result += QLatin1Char('"');
        for (qsizetype index = 0; index < length; ++index)
        {
            const QChar ch = text.at(index);
            switch (ch.unicode())
            {
                case '"':
                    result += QStringLiteral("\\\"");
                    break;
                case '\\':
                    result += QStringLiteral("\\\\");
                    break;
                case '\n':
                    result += QStringLiteral("\\n");
                    break;
                case '\r':
                    result += QStringLiteral("\\r");
                    break;
                case '\t':
                    result += QStringLiteral("\\t");
                    break;
                default:
                    if (ch.unicode() < 0x20)
                    {
                        result += QStringLiteral("\\u%1").arg(int(ch.unicode()), 4, 16, QLatin1Char('0'));
                    }
                    else
                    {
                        result += ch;
                    }
                    break;
            }
        }
        if (text.size() > length)
        {
            result += QChar(0x2026);
        }
        result += QLatin1Char('"');
        return result;
    }

    QString scalarText(const QJsonValue& value)
    {
        switch (value.type())
        {
            case QJsonValue::String:
                return quoted(value.toString());
            case QJsonValue::Double:
            {
                const qint64 invalid = std::numeric_limits<qint64>::min();
                const qint64 integer = value.toInteger(invalid);
                return integer != invalid ? QString::number(integer) : QString::number(value.toDouble(), 'g', QLocale::FloatingPointShortest);
            }
            case QJsonValue::Bool:
                return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
            default:
                break;
        }
        return QStringLiteral("null");
    }

    bool isIdentifier(const QString& key)
    {
        if (key.isEmpty() || key.at(0).isDigit())
        {
            return false;
        }
        for (const QChar ch : key)
        {
            if (!ch.isLetterOrNumber() && ch != QLatin1Char('_') && ch != QLatin1Char('$'))
            {
                return false;
            }
        }
        return true;
    }
} // namespace

ShadJsonViewPrivate::ShadJsonViewPrivate()
{
}

ShadJsonViewPrivate::~ShadJsonViewPrivate()
{
}

void ShadJsonViewPrivate::applyFont()
{
    Q_Q(ShadJsonView);
    QFont font = q->font();
    font.setFamilies(ShadStyleHelper::monospaceFontFamilies());
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    font.setPixelSize(kFontPixelSize);
    font.setWeight(QFont::Normal);
    q->setFont(font);
}

void ShadJsonViewPrivate::updateMetrics()
{
    Q_Q(ShadJsonView);
    const QFontMetricsF metrics(q->font());
    _charWidth = metrics.horizontalAdvance(QLatin1Char('0'));
    _rowHeight = qCeil(metrics.height()) + 2 * kRowPaddingY;
}

void ShadJsonViewPrivate::paintFrame()
{
    Q_Q(ShadJsonView);
    using namespace ShadStyleHelper;
    const QRectF bodyRect = insetRect(q->rect(), kFocusRingWidth);
    const qreal radius = shadTheme->getRadius(ShadThemeType::Medium);
    QPainter painter(q);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setOpacity(q->isEnabled() ? 1.0 : kDisabledOpacity);
    if (shadTheme->isDark())
    {
        fillRoundedRect(&painter, bodyRect, radius, withAlpha(shadTheme->getColor(ShadThemeType::Input), 0.3));
    }
    strokeRoundedRect(&painter, bodyRect, radius, shadTheme->getColor(_isFocusVisible ? ShadThemeType::Ring : ShadThemeType::Input));
    if (_isFocusVisible)
    {
        drawFocusRing(&painter, bodyRect, radius, focusRingColor(false));
    }
}

void ShadJsonViewPrivate::paintRows(QPainter* painter, const QRect& clipRect)
{
    Q_Q(ShadJsonView);
    using namespace ShadStyleHelper;
    const QWidget* viewport = q->viewport();
    const QColor mutedColor = shadTheme->getColor(ShadThemeType::MutedForeground);
    painter->setFont(q->font());
    painter->setOpacity(q->isEnabled() ? 1.0 : kDisabledOpacity);
    if (_rows.isEmpty())
    {
        painter->setPen(mutedColor);
        painter->drawText(viewport->rect(), Qt::AlignCenter | Qt::TextWordWrap, _placeholderText);
        return;
    }
    const bool isDark = shadTheme->isDark();
    const QColor keyColor = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor accentColor = shadTheme->getColor(ShadThemeType::Accent);
    const QColor stringColor = ShadCodeHighlighter::tokenColor(ShadCodeHighlighter::TokenKind::String, isDark);
    const QColor numberColor = ShadCodeHighlighter::tokenColor(ShadCodeHighlighter::TokenKind::Constant, isDark);
    const QColor literalColor = ShadCodeHighlighter::tokenColor(ShadCodeHighlighter::TokenKind::Keyword, isDark);
    const QFontMetricsF metrics(q->font());
    const QString countTemplate = ShadJsonView::tr("%1 项");
    const int offsetX = q->horizontalScrollBar()->value();
    const int offsetY = q->verticalScrollBar()->value();
    const int firstRow = qMax(0, (clipRect.top() + offsetY) / _rowHeight);
    const int lastRow = qMin(int(_rows.size()) - 1, (clipRect.bottom() + offsetY) / _rowHeight);
    painter->setRenderHint(QPainter::Antialiasing, true);
    for (int rowIndex = firstRow; rowIndex <= lastRow; ++rowIndex)
    {
        const Row& row = _rows.at(rowIndex);
        const Node& node = _nodes.at(row.node);
        const QRectF rowRect(0.0, qreal(rowIndex) * _rowHeight - offsetY, viewport->width(), _rowHeight);
        if (rowIndex == _currentRow)
        {
            fillRoundedRect(painter, rowRect, kRowRadius, accentColor);
        }
        else if (rowIndex == _hoveredRow)
        {
            fillRoundedRect(painter, rowRect, kRowRadius, withAlpha(accentColor, 0.5));
        }
        const bool isObject = node.kind == Kind::Object;
        const bool isContainer = isObject || node.kind == Kind::Array;
        const bool isNodeOpen = isOpen(node);
        qreal x = indentOf(node) - offsetX;
        if (!row.isClosing && isContainer && node.childCount > 0)
        {
            ShadIcon::paint(painter, QRectF(x, rowRect.top(), kChevronWidth, _rowHeight), isNodeOpen ? ShadIconType::ChevronDown : ShadIconType::ChevronRight, mutedColor, kChevronSize);
        }
        x += kChevronWidth;
        const qreal baseline = rowRect.top() + (_rowHeight - metrics.height()) / 2.0 + metrics.ascent();
        const auto drawSegment = [painter, &metrics, &x, baseline](const QString& text, const QColor& color)
        {
            painter->setPen(color);
            painter->drawText(QPointF(x, baseline), text);
            x += metrics.horizontalAdvance(text);
        };
        const QString comma = node.isLast ? QString() : QStringLiteral(",");
        if (row.isClosing)
        {
            drawSegment((isObject ? QStringLiteral("}") : QStringLiteral("]")) + comma, mutedColor);
            continue;
        }
        if (node.hasKey)
        {
            drawSegment(quoted(node.key), keyColor);
            drawSegment(QStringLiteral(": "), mutedColor);
        }
        if (!isContainer)
        {
            drawSegment(scalarText(node.value), node.kind == Kind::String ? stringColor : (node.kind == Kind::Number ? numberColor : literalColor));
            drawSegment(comma, mutedColor);
            continue;
        }
        if (isNodeOpen)
        {
            drawSegment(isObject ? QStringLiteral("{") : QStringLiteral("["), mutedColor);
            continue;
        }
        if (node.childCount == 0)
        {
            drawSegment((isObject ? QStringLiteral("{}") : QStringLiteral("[]")) + comma, mutedColor);
            continue;
        }
        drawSegment((isObject ? QStringLiteral("{…}") : QStringLiteral("[…]")) + comma, mutedColor);
        x += kCountGap;
        drawSegment(countTemplate.arg(node.childCount), mutedColor);
    }
}

void ShadJsonViewPrivate::load(const QJsonValue& value)
{
    Q_Q(ShadJsonView);
    const bool hadCurrent = _currentNode >= 0;
    _nodes.clear();
    _currentNode = -1;
    if (!value.isUndefined())
    {
        appendNode(value, -1, 0, QString(), false, 0, true);
        applyExpandDepth(_initialExpandDepth);
    }
    refresh();
    q->horizontalScrollBar()->setValue(0);
    q->verticalScrollBar()->setValue(0);
    if (hadCurrent)
    {
        Q_EMIT q->currentPathChanged(QString());
    }
}

int ShadJsonViewPrivate::appendNode(const QJsonValue& value, int parent, int depth, const QString& key, bool hasKey, int indexInParent, bool isLast)
{
    const int index = int(_nodes.size());
    Node node;
    node.key = key;
    node.value = value;
    node.parent = parent;
    node.indexInParent = indexInParent;
    node.depth = depth;
    node.hasKey = hasKey;
    node.isLast = isLast;
    node.units = hasKey ? displayUnits(quoted(key)) + 2 : 0;
    _nodes.append(node);
    if (value.isObject())
    {
        const QJsonObject object = value.toObject();
        const int count = int(object.size());
        _nodes[index].kind = Kind::Object;
        _nodes[index].childCount = count;
        _nodes[index].units += kContainerUnits;
        int childIndex = 0;
        for (auto it = object.constBegin(); it != object.constEnd(); ++it)
        {
            appendNode(it.value(), index, depth + 1, it.key(), true, childIndex, childIndex == count - 1);
            ++childIndex;
        }
    }
    else if (value.isArray())
    {
        const QJsonArray array = value.toArray();
        const int count = int(array.size());
        _nodes[index].kind = Kind::Array;
        _nodes[index].childCount = count;
        _nodes[index].units += kContainerUnits;
        for (int childIndex = 0; childIndex < count; ++childIndex)
        {
            appendNode(array.at(childIndex), index, depth + 1, QString(), false, childIndex, childIndex == count - 1);
        }
    }
    else
    {
        _nodes[index].kind = value.isString() ? Kind::String : (value.isDouble() ? Kind::Number : (value.isBool() ? Kind::Bool : Kind::Null));
        _nodes[index].units += displayUnits(scalarText(value));
    }
    _nodes[index].subtreeSize = int(_nodes.size()) - index - 1;
    return index;
}

void ShadJsonViewPrivate::applyExpandDepth(int depth)
{
    for (Node& node : _nodes)
    {
        node.isExpanded = depth < 0 || node.depth < depth;
    }
}

void ShadJsonViewPrivate::rebuildRows()
{
    _rows.clear();
    _currentRow = -1;
    const int countUnits = displayUnits(ShadJsonView::tr("%1 项")) - 2;
    const int nodeCount = int(_nodes.size());
    qreal maxWidth = 0.0;
    QList<int> openNodes;
    int index = 0;
    while (index < nodeCount || !openNodes.isEmpty())
    {
        while (!openNodes.isEmpty() && (index >= nodeCount || index > openNodes.last() + _nodes.at(openNodes.last()).subtreeSize))
        {
            const int closing = openNodes.takeLast();
            _rows.append(Row{closing, true});
            maxWidth = qMax(maxWidth, indentOf(_nodes.at(closing)) + kChevronWidth + 2 * _charWidth);
        }
        if (index >= nodeCount)
        {
            break;
        }
        const Node& node = _nodes.at(index);
        if (index == _currentNode)
        {
            _currentRow = int(_rows.size());
        }
        _rows.append(Row{index, false});
        qreal width = indentOf(node) + kChevronWidth + (node.units + 1) * _charWidth;
        if (isOpen(node))
        {
            openNodes.append(index);
            ++index;
        }
        else
        {
            if (node.childCount > 0)
            {
                width += kCountGap + (countUnits + digitCount(node.childCount)) * _charWidth;
            }
            index += node.subtreeSize + 1;
        }
        maxWidth = qMax(maxWidth, width);
    }
    _contentWidth = _rows.isEmpty() ? 0 : qCeil(maxWidth + _charWidth);
}

void ShadJsonViewPrivate::updateScrollBars()
{
    Q_Q(ShadJsonView);
    const QSize viewportSize = q->viewport()->size();
    const qint64 contentHeight = qint64(_rows.size()) * _rowHeight;
    QScrollBar* verticalBar = q->verticalScrollBar();
    verticalBar->setRange(0, int(qBound(qint64(0), contentHeight - viewportSize.height(), qint64(std::numeric_limits<int>::max()))));
    verticalBar->setPageStep(viewportSize.height());
    verticalBar->setSingleStep(_rowHeight);
    QScrollBar* horizontalBar = q->horizontalScrollBar();
    horizontalBar->setRange(0, qMax(0, _contentWidth - viewportSize.width()));
    horizontalBar->setPageStep(viewportSize.width());
    horizontalBar->setSingleStep(qCeil(4 * _charWidth));
}

void ShadJsonViewPrivate::refresh()
{
    Q_Q(ShadJsonView);
    const int previous = _currentNode;
    if (_currentNode >= 0)
    {
        for (int ancestor = _nodes.at(_currentNode).parent; ancestor >= 0; ancestor = _nodes.at(ancestor).parent)
        {
            if (!isOpen(_nodes.at(ancestor)))
            {
                _currentNode = ancestor;
            }
        }
    }
    rebuildRows();
    updateScrollBars();
    updateHoveredRow();
    q->viewport()->update();
    if (previous != _currentNode)
    {
        Q_EMIT q->currentPathChanged(pathOf(_currentNode));
    }
}

bool ShadJsonViewPrivate::isOpen(const Node& node) const
{
    return node.isExpanded && node.childCount > 0;
}

bool ShadJsonViewPrivate::isExpandable(int node) const
{
    return node >= 0 && node < _nodes.size() && _nodes.at(node).childCount > 0;
}

void ShadJsonViewPrivate::toggle(int node)
{
    if (!isExpandable(node))
    {
        return;
    }
    _nodes[node].isExpanded = !_nodes.at(node).isExpanded;
    refresh();
}

void ShadJsonViewPrivate::setCurrentRow(int row)
{
    Q_Q(ShadJsonView);
    if (row < 0 || row >= _rows.size() || row == _currentRow)
    {
        return;
    }
    _currentRow = row;
    _currentNode = _rows.at(row).node;
    q->viewport()->update();
    Q_EMIT q->currentPathChanged(pathOf(_currentNode));
}

void ShadJsonViewPrivate::moveCurrent(int step)
{
    const int direction = step > 0 ? 1 : -1;
    const int rowCount = int(_rows.size());
    int target = _currentRow;
    int row = _currentRow >= 0 ? _currentRow : (direction > 0 ? -1 : rowCount);
    for (int remaining = qAbs(step); remaining > 0; --remaining)
    {
        row += direction;
        while (row >= 0 && row < rowCount && _rows.at(row).isClosing)
        {
            row += direction;
        }
        if (row < 0 || row >= rowCount)
        {
            break;
        }
        target = row;
    }
    if (target < 0)
    {
        return;
    }
    setCurrentRow(target);
    ensureRowVisible(target);
}

void ShadJsonViewPrivate::ensureRowVisible(int row)
{
    Q_Q(ShadJsonView);
    QScrollBar* verticalBar = q->verticalScrollBar();
    const int top = row * _rowHeight;
    const int viewportHeight = q->viewport()->height();
    if (top < verticalBar->value())
    {
        verticalBar->setValue(top);
    }
    else if (top + _rowHeight > verticalBar->value() + viewportHeight)
    {
        verticalBar->setValue(top + _rowHeight - viewportHeight);
    }
}

int ShadJsonViewPrivate::rowAt(const QPoint& viewportPos) const
{
    Q_Q(const ShadJsonView);
    if (_rows.isEmpty() || viewportPos.y() < 0)
    {
        return -1;
    }
    const int row = (viewportPos.y() + q->verticalScrollBar()->value()) / _rowHeight;
    return row < _rows.size() ? row : -1;
}

int ShadJsonViewPrivate::openingRow(int row) const
{
    if (row < 0 || row >= _rows.size())
    {
        return -1;
    }
    if (!_rows.at(row).isClosing)
    {
        return row;
    }
    const int node = _rows.at(row).node;
    int opening = row - 1;
    while (opening > 0 && _rows.at(opening).node != node)
    {
        --opening;
    }
    return opening;
}

bool ShadJsonViewPrivate::isChevronHit(int row, const QPoint& viewportPos) const
{
    Q_Q(const ShadJsonView);
    if (row < 0 || row >= _rows.size() || _rows.at(row).isClosing || !isExpandable(_rows.at(row).node))
    {
        return false;
    }
    const qreal left = indentOf(_nodes.at(_rows.at(row).node)) - q->horizontalScrollBar()->value();
    return viewportPos.x() >= left && viewportPos.x() < left + kChevronWidth;
}

void ShadJsonViewPrivate::updateHoveredRow()
{
    Q_Q(ShadJsonView);
    const QWidget* viewport = q->viewport();
    _hoveredRow = viewport->underMouse() ? rowAt(viewport->mapFromGlobal(QCursor::pos())) : -1;
}

qreal ShadJsonViewPrivate::indentOf(const Node& node) const
{
    return node.depth * _indentWidth * _charWidth;
}

QString ShadJsonViewPrivate::pathOf(int node) const
{
    if (node < 0 || node >= _nodes.size())
    {
        return QString();
    }
    QStringList parts;
    for (int index = node; index >= 0; index = _nodes.at(index).parent)
    {
        const Node& current = _nodes.at(index);
        if (current.parent < 0)
        {
            parts.prepend(QStringLiteral("$"));
        }
        else if (!current.hasKey)
        {
            parts.prepend(QStringLiteral("[%1]").arg(current.indexInParent));
        }
        else if (isIdentifier(current.key))
        {
            parts.prepend(QStringLiteral(".%1").arg(current.key));
        }
        else
        {
            parts.prepend(QStringLiteral("[%1]").arg(quoted(current.key)));
        }
    }
    return parts.join(QString());
}

QString ShadJsonViewPrivate::valueText(int node) const
{
    if (node < 0 || node >= _nodes.size())
    {
        return QString();
    }
    const QJsonValue& value = _nodes.at(node).value;
    if (value.isObject())
    {
        return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Indented)).trimmed();
    }
    if (value.isArray())
    {
        return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Indented)).trimmed();
    }
    return value.isString() ? value.toString() : scalarText(value);
}

void ShadJsonViewPrivate::showContextMenu(const QPoint& globalPos)
{
    Q_Q(ShadJsonView);
    if (_contextMenu == nullptr)
    {
        _contextMenu = new ShadDropdownMenu(q);
        _copyValueAction = _contextMenu->addItem(ShadJsonView::tr("复制值"), ShadIconType::Copy, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Copy)));
        _copyPathAction = _contextMenu->addItem(ShadJsonView::tr("复制路径"), ShadIconType::Route);
        _contextMenu->addSeparator();
        _expandAllAction = _contextMenu->addItem(ShadJsonView::tr("展开全部"), ShadIconType::ListChevronsUpDown);
        _collapseAllAction = _contextMenu->addItem(ShadJsonView::tr("折叠全部"), ShadIconType::ListChevronsDownUp);
        QObject::connect(_copyValueAction, &QAction::triggered, q, &ShadJsonView::copyValue);
        QObject::connect(_copyPathAction, &QAction::triggered, q, &ShadJsonView::copyPath);
        QObject::connect(_expandAllAction, &QAction::triggered, q, &ShadJsonView::expandAll);
        QObject::connect(_collapseAllAction, &QAction::triggered, q, &ShadJsonView::collapseAll);
    }
    _copyValueAction->setEnabled(_currentNode >= 0);
    _copyPathAction->setEnabled(_currentNode >= 0);
    _expandAllAction->setEnabled(!_nodes.isEmpty());
    _collapseAllAction->setEnabled(!_nodes.isEmpty());
    _contextMenu->popupAt(globalPos);
}
