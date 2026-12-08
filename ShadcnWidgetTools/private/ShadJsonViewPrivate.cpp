#include "ShadJsonViewPrivate.h"

#include <QAction>
#include <QByteArray>
#include <QChar>
#include <QColor>
#include <QCursor>
#include <QFont>
#include <QFontMetricsF>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QKeySequence>
#include <QLineEdit>
#include <QList>
#include <QLocale>
#include <QObject>
#include <QPainter>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QScrollBar>
#include <QSet>
#include <QSize>
#include <QStringList>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtMath>

#include <limits>

#include "ShadButton.h"
#include "ShadCodeHighlighter.h"
#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadIcon.h"
#include "ShadIconType.h"
#include "ShadJsonEditor.h"
#include "ShadJsonView.h"
#include "ShadKbd.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadTooltip.h"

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

    QString literalText(const QJsonValue& value)
    {
        const QByteArray wrapped = QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
        return QString::fromUtf8(wrapped.mid(1, wrapped.size() - 2));
    }

    QJsonValue parseLiteral(const QString& text)
    {
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(QByteArray("[") + text.toUtf8() + QByteArray("]"), &error);
        if (error.error == QJsonParseError::NoError && document.isArray() && document.array().size() == 1)
        {
            return document.array().at(0);
        }
        return QJsonValue(text);
    }

    QString stepKey(const QString& key, bool hasKey, int index)
    {
        if (hasKey)
        {
            return QStringLiteral("/") + QString::number(key.size()) + QStringLiteral(":") + key;
        }
        return QStringLiteral("[") + QString::number(index) + QStringLiteral("]");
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
    if (_editNode >= 0 && _editor != nullptr && !_editor->isHidden())
    {
        const QRectF editorRect(_editor->geometry());
        fillRoundedRect(painter, editorRect, kRowRadius, shadTheme->getColor(ShadThemeType::Background));
        strokeRoundedRect(painter, editorRect, kRowRadius, shadTheme->getColor(_isEditError ? ShadThemeType::Destructive : ShadThemeType::Ring));
    }
}

void ShadJsonViewPrivate::load(const QJsonValue& value)
{
    Q_Q(ShadJsonView);
    closeEditor();
    _undoStack.clear();
    _redoStack.clear();
    _sourceText.clear();
    _sourceValue = QJsonValue(QJsonValue::Undefined);
    const bool hadCurrent = _currentNode >= 0;
    _nodes.clear();
    _currentNode = -1;
    if (!value.isUndefined())
    {
        appendNode(value, -1, 0, QString(), false, 0, true);
        applyExpandDepth(_initialExpandDepth);
    }
    refresh();
    updateCopyButton();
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
    relayout();
    if (previous != _currentNode)
    {
        Q_EMIT q->currentPathChanged(pathOf(_currentNode));
    }
}

void ShadJsonViewPrivate::relayout()
{
    Q_Q(ShadJsonView);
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
    updateEditorGeometry();
}

QString ShadJsonViewPrivate::pathKey(int node) const
{
    QString key;
    if (node < 0 || node >= _nodes.size())
    {
        return key;
    }
    for (int index = node; _nodes.at(index).parent >= 0; index = _nodes.at(index).parent)
    {
        const Node& current = _nodes.at(index);
        key.prepend(stepKey(current.key, current.hasKey, current.indexInParent));
    }
    return key;
}

QStringList ShadJsonViewPrivate::pathKeys() const
{
    QStringList keys;
    keys.reserve(_nodes.size());
    for (const Node& node : _nodes)
    {
        if (node.parent < 0)
        {
            keys.append(QString());
        }
        else
        {
            keys.append(keys.at(node.parent) + stepKey(node.key, node.hasKey, node.indexInParent));
        }
    }
    return keys;
}

ShadJsonViewPrivate::ViewState ShadJsonViewPrivate::captureState(int skipNode) const
{
    Q_Q(const ShadJsonView);
    ViewState state;
    const QStringList keys = pathKeys();
    const int skipEnd = skipNode >= 0 ? skipNode + _nodes.at(skipNode).subtreeSize : -1;
    for (int index = 0; index < int(_nodes.size()); ++index)
    {
        if (_nodes.at(index).isExpanded && (index < skipNode || index > skipEnd))
        {
            state.expandedKeys.insert(keys.at(index));
        }
    }
    state.hasCurrent = _currentNode >= 0;
    if (state.hasCurrent)
    {
        state.currentKey = keys.at(_currentNode);
    }
    state.currentPath = pathOf(_currentNode);
    state.scrollX = q->horizontalScrollBar()->value();
    state.scrollY = q->verticalScrollBar()->value();
    return state;
}

void ShadJsonViewPrivate::applyRoot(const QJsonValue& root, const ViewState& state)
{
    Q_Q(ShadJsonView);
    closeEditor();
    _nodes.clear();
    _currentNode = -1;
    appendNode(root, -1, 0, QString(), false, 0, true);
    const QStringList keys = pathKeys();
    for (int index = 0; index < int(_nodes.size()); ++index)
    {
        _nodes[index].isExpanded = state.expandedKeys.contains(keys.at(index));
        if (state.hasCurrent && keys.at(index) == state.currentKey)
        {
            _currentNode = index;
        }
    }
    relayout();
    q->horizontalScrollBar()->setValue(state.scrollX);
    q->verticalScrollBar()->setValue(state.scrollY);
    if (_currentRow >= 0)
    {
        ensureRowVisible(_currentRow);
    }
    const QString path = pathOf(_currentNode);
    if (path != state.currentPath)
    {
        Q_EMIT q->currentPathChanged(path);
    }
}

QJsonValue ShadJsonViewPrivate::replaceNode(int node, const QJsonValue& value) const
{
    QJsonValue result = value;
    for (int index = node; _nodes.at(index).parent >= 0; index = _nodes.at(index).parent)
    {
        const Node& child = _nodes.at(index);
        const QJsonValue& parentValue = _nodes.at(child.parent).value;
        if (parentValue.isObject())
        {
            QJsonObject object = parentValue.toObject();
            object.insert(child.key, result);
            result = object;
        }
        else
        {
            QJsonArray array = parentValue.toArray();
            array.replace(child.indexInParent, result);
            result = array;
        }
    }
    return result;
}

void ShadJsonViewPrivate::pushUndo()
{
    if (_nodes.isEmpty())
    {
        return;
    }
    _undoStack.append(_nodes.first().value);
    while (_undoStack.size() > kMaxUndoSteps)
    {
        _undoStack.removeFirst();
    }
    _redoStack.clear();
}

void ShadJsonViewPrivate::setNodeValue(int node, const QJsonValue& value)
{
    Q_Q(ShadJsonView);
    if (node < 0 || node >= _nodes.size() || _nodes.at(node).value == value)
    {
        return;
    }
    const QString path = pathOf(node);
    const QJsonValue root = replaceNode(node, value);
    const ViewState state = captureState(-1);
    pushUndo();
    applyRoot(root, state);
    Q_EMIT q->valueEdited(path);
}

void ShadJsonViewPrivate::renameNode(int node, const QString& key)
{
    Q_Q(ShadJsonView);
    if (node < 0 || node >= _nodes.size() || !_nodes.at(node).hasKey)
    {
        return;
    }
    const QString oldKey = _nodes.at(node).key;
    const int parent = _nodes.at(node).parent;
    QJsonObject object = _nodes.at(parent).value.toObject();
    if (oldKey == key || object.contains(key))
    {
        return;
    }
    const QJsonValue value = object.take(oldKey);
    object.insert(key, value);
    const QJsonValue root = replaceNode(parent, object);
    const QString previousPath = pathOf(_currentNode);
    _nodes[node].key = key;
    const QString path = pathOf(node);
    ViewState state = captureState(-1);
    state.currentPath = previousPath;
    pushUndo();
    applyRoot(root, state);
    Q_EMIT q->valueEdited(path);
}

void ShadJsonViewPrivate::removeNode(int node)
{
    Q_Q(ShadJsonView);
    if (node < 0 || node >= _nodes.size() || _nodes.at(node).parent < 0)
    {
        return;
    }
    const int parent = _nodes.at(node).parent;
    const int subtreeEnd = node + _nodes.at(node).subtreeSize;
    const int parentEnd = parent + _nodes.at(parent).subtreeSize;
    const bool isArray = _nodes.at(parent).kind == Kind::Array;
    QJsonValue container;
    if (isArray)
    {
        QJsonArray array = _nodes.at(parent).value.toArray();
        array.removeAt(_nodes.at(node).indexInParent);
        container = array;
    }
    else
    {
        QJsonObject object = _nodes.at(parent).value.toObject();
        object.remove(_nodes.at(node).key);
        container = object;
    }
    const QJsonValue root = replaceNode(parent, container);
    const QString previousPath = pathOf(_currentNode);
    const QString parentPath = pathOf(parent);
    int replacement = parent;
    if (subtreeEnd < parentEnd)
    {
        replacement = subtreeEnd + 1;
    }
    else
    {
        for (int child = parent + 1; child < node; child += _nodes.at(child).subtreeSize + 1)
        {
            replacement = child;
        }
    }
    if (_currentNode >= node && _currentNode <= subtreeEnd)
    {
        _currentNode = replacement;
    }
    if (isArray)
    {
        for (int child = subtreeEnd + 1; child <= parentEnd; child += _nodes.at(child).subtreeSize + 1)
        {
            --_nodes[child].indexInParent;
        }
    }
    ViewState state = captureState(node);
    state.currentPath = previousPath;
    pushUndo();
    applyRoot(root, state);
    Q_EMIT q->valueEdited(parentPath);
}

int ShadJsonViewPrivate::insertTarget() const
{
    if (_nodes.isEmpty())
    {
        return -1;
    }
    const int node = _currentNode >= 0 ? _currentNode : 0;
    return isContainerNode(node) ? node : _nodes.at(node).parent;
}

void ShadJsonViewPrivate::addChild(const QJsonValue& initial)
{
    Q_Q(ShadJsonView);
    const int container = insertTarget();
    if (_isReadOnly || container < 0)
    {
        return;
    }
    const bool isObject = _nodes.at(container).kind == Kind::Object;
    QJsonValue value;
    QString step;
    if (isObject)
    {
        QJsonObject object = _nodes.at(container).value.toObject();
        QString key = QStringLiteral("key");
        for (int suffix = 1; object.contains(key); ++suffix)
        {
            key = QStringLiteral("key%1").arg(suffix);
        }
        object.insert(key, initial);
        step = stepKey(key, true, 0);
        value = object;
    }
    else
    {
        QJsonArray array = _nodes.at(container).value.toArray();
        step = stepKey(QString(), false, int(array.size()));
        array.append(initial);
        value = array;
    }
    const QJsonValue root = replaceNode(container, value);
    const QString containerKey = pathKey(container);
    ViewState state = captureState(-1);
    state.expandedKeys.insert(containerKey);
    state.currentKey = containerKey + step;
    state.hasCurrent = true;
    pushUndo();
    applyRoot(root, state);
    Q_EMIT q->valueEdited(pathOf(_currentNode));
    beginEdit(_currentNode, isObject ? EditField::Key : EditField::Value);
}

void ShadJsonViewPrivate::restoreHistory(bool isUndo)
{
    Q_Q(ShadJsonView);
    QList<QJsonValue>& source = isUndo ? _undoStack : _redoStack;
    QList<QJsonValue>& target = isUndo ? _redoStack : _undoStack;
    if (_isReadOnly || source.isEmpty() || _nodes.isEmpty())
    {
        return;
    }
    closeEditor();
    target.append(_nodes.first().value);
    while (target.size() > kMaxUndoSteps)
    {
        target.removeFirst();
    }
    const QJsonValue root = source.takeLast();
    applyRoot(root, captureState(-1));
    Q_EMIT q->valueEdited(QStringLiteral("$"));
}

ShadJsonViewPrivate::EditField ShadJsonViewPrivate::editFieldAt(int row, const QPoint& viewportPos) const
{
    Q_Q(const ShadJsonView);
    if (row < 0 || row >= _rows.size() || _rows.at(row).isClosing)
    {
        return EditField::None;
    }
    const int node = _rows.at(row).node;
    const qreal x = viewportPos.x() + q->horizontalScrollBar()->value();
    const qreal keyX = segmentX(node, EditField::Key);
    const qreal valueX = segmentX(node, EditField::Value);
    if (_nodes.at(node).hasKey && x >= keyX && x < valueX)
    {
        return EditField::Key;
    }
    if (!isContainerNode(node) && x >= valueX)
    {
        return EditField::Value;
    }
    return EditField::None;
}

qreal ShadJsonViewPrivate::segmentX(int node, EditField field) const
{
    Q_Q(const ShadJsonView);
    const Node& target = _nodes.at(node);
    qreal x = indentOf(target) + kChevronWidth;
    if (field == EditField::Value && target.hasKey)
    {
        x += QFontMetricsF(q->font()).horizontalAdvance(quoted(target.key) + QStringLiteral(": "));
    }
    return x;
}

int ShadJsonViewPrivate::rowOfNode(int node) const
{
    for (int row = 0; row < int(_rows.size()); ++row)
    {
        if (_rows.at(row).node == node && !_rows.at(row).isClosing)
        {
            return row;
        }
    }
    return -1;
}

void ShadJsonViewPrivate::beginEdit(int node, EditField field)
{
    Q_Q(ShadJsonView);
    if (_isReadOnly || node < 0 || node >= _nodes.size())
    {
        return;
    }
    const bool isEditable = field == EditField::Key ? _nodes.at(node).hasKey : (field == EditField::Value && !isContainerNode(node));
    if (!isEditable)
    {
        return;
    }
    closeEditor();
    const int row = rowOfNode(node);
    if (row < 0)
    {
        return;
    }
    ensureRowVisible(row);
    if (_editor == nullptr)
    {
        _editor = new ShadJsonEditor(q->viewport());
        _editor->hide();
        _editor->setFont(q->font());
        applyEditorStyle();
        QObject::connect(_editor, &ShadJsonEditor::submitted, q, [this]() { commitEdit(); });
        QObject::connect(_editor, &ShadJsonEditor::focusLost, q, [this]() { commitEdit(); });
        QObject::connect(_editor, &ShadJsonEditor::cancelled, q, [this]() { closeEditor(); });
        QObject::connect(_editor, &QLineEdit::textEdited, q, [this]() { setEditError(false); });
    }
    QScrollBar* horizontalBar = q->horizontalScrollBar();
    const qreal left = segmentX(node, field) - kEditorInset - horizontalBar->value();
    const qreal overflow = left + kEditorMinChars * _charWidth - q->viewport()->width();
    if (left < 0.0 || overflow > 0.0)
    {
        horizontalBar->setValue(horizontalBar->value() + qFloor(left < 0.0 ? left : qMin(left, overflow)));
    }
    _editNode = node;
    _editField = field;
    _isEditError = false;
    _editor->setText(field == EditField::Key ? _nodes.at(node).key : literalText(_nodes.at(node).value));
    _editor->selectAll();
    updateEditorGeometry();
    _editor->show();
    _editor->setFocus(Qt::OtherFocusReason);
}

void ShadJsonViewPrivate::commitEdit()
{
    if (_editNode < 0 || _editor == nullptr)
    {
        return;
    }
    const int node = _editNode;
    const QString text = _editor->text();
    if (_editField == EditField::Key)
    {
        const Node& target = _nodes.at(node);
        if (text != target.key && _nodes.at(target.parent).value.toObject().contains(text))
        {
            setEditError(true);
            return;
        }
        closeEditor();
        renameNode(node, text);
        return;
    }
    closeEditor();
    setNodeValue(node, parseLiteral(text));
}

void ShadJsonViewPrivate::closeEditor()
{
    Q_Q(ShadJsonView);
    if (_editNode < 0)
    {
        return;
    }
    _editNode = -1;
    _editField = EditField::None;
    _isEditError = false;
    if (_editor != nullptr)
    {
        if (_editor->hasFocus())
        {
            q->setFocus(Qt::OtherFocusReason);
        }
        _editor->hide();
    }
    q->viewport()->update();
}

void ShadJsonViewPrivate::setEditError(bool error)
{
    Q_Q(ShadJsonView);
    if (_isEditError == error)
    {
        return;
    }
    _isEditError = error;
    q->viewport()->update();
}

void ShadJsonViewPrivate::updateEditorGeometry()
{
    Q_Q(ShadJsonView);
    if (_editNode < 0 || _editor == nullptr)
    {
        return;
    }
    const int row = _editNode < _nodes.size() ? rowOfNode(_editNode) : -1;
    if (row < 0)
    {
        closeEditor();
        return;
    }
    const int left = qFloor(segmentX(_editNode, _editField)) - kEditorInset - q->horizontalScrollBar()->value();
    const int top = row * _rowHeight - q->verticalScrollBar()->value();
    const int width = qMax(q->viewport()->width() - left, qCeil(kEditorMinChars * _charWidth));
    _editor->setGeometry(left, top, width, _rowHeight);
    q->viewport()->update();
}

void ShadJsonViewPrivate::applyEditorStyle()
{
    if (_editor == nullptr)
    {
        return;
    }
    const QColor foreground = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor selection = shadTheme->getColor(ShadThemeType::Primary);
    const QColor selectionText = shadTheme->getColor(ShadThemeType::PrimaryForeground);
    const QString styleSheet = QStringLiteral("QLineEdit{background-color:transparent;border:none;padding:0px %1px;color:%2;selection-background-color:%3;selection-color:%4;}").arg(QString::number(kEditorInset - kLineEditMargin), foreground.name(QColor::HexArgb), selection.name(QColor::HexArgb), selectionText.name(QColor::HexArgb));
    _editor->setStyleSheet(styleSheet);
}

void ShadJsonViewPrivate::resetContextMenu()
{
    Q_Q(ShadJsonView);
    if (_contextMenu == nullptr)
    {
        return;
    }
    if (_addAction != nullptr)
    {
        QObject::disconnect(_addAction, nullptr, q, nullptr);
        QObject::disconnect(_addObjectAction, nullptr, q, nullptr);
        QObject::disconnect(_addArrayAction, nullptr, q, nullptr);
        QObject::disconnect(_deleteAction, nullptr, q, nullptr);
    }
    _contextMenu->deleteLater();
    _contextMenu = nullptr;
    _copyValueAction = nullptr;
    _copyPathAction = nullptr;
    _expandAllAction = nullptr;
    _collapseAllAction = nullptr;
    _addAction = nullptr;
    _addObjectAction = nullptr;
    _addArrayAction = nullptr;
    _deleteAction = nullptr;
    _undoAction = nullptr;
    _redoAction = nullptr;
}

void ShadJsonViewPrivate::updateCopyButton()
{
    Q_Q(ShadJsonView);
    const QRect area = q->viewport()->geometry();
    const QSize size = _copyButton->sizeHint();
    const int offset = kCopyButtonOutset + ShadStyleHelper::kFocusRingWidth;
    _copyButton->setGeometry(area.x() + area.width() + offset - size.width(), area.y() - offset, size.width(), size.height());
    _copyButton->setVisible(_isCopyButtonVisible && !_nodes.isEmpty());
    _copyButton->raise();
}

void ShadJsonViewPrivate::setCopyFeedback(bool copied)
{
    const QString text = copied ? ShadJsonView::tr("已复制") : ShadJsonView::tr("复制");
    _copyButton->setShadIcon(copied ? ShadIconType::Check : ShadIconType::Copy);
    _copyButton->setToolTip(text);
    if (_copyButton->underMouse() && _copyButton->isVisible())
    {
        const int margin = ShadStyleHelper::kFocusRingWidth;
        shadTooltip->showText(_copyButton, _copyButton->rect().adjusted(margin, margin, -margin, -margin), text);
    }
}

bool ShadJsonViewPrivate::isContainerNode(int node) const
{
    if (node < 0 || node >= _nodes.size())
    {
        return false;
    }
    const Kind kind = _nodes.at(node).kind;
    return kind == Kind::Object || kind == Kind::Array;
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
        if (!_isReadOnly)
        {
            _contextMenu->addSeparator();
            _addAction = _contextMenu->addItem(ShadJsonView::tr("添加成员"), ShadIconType::Plus);
            _addObjectAction = _contextMenu->addItem(ShadJsonView::tr("添加对象"), ShadIconType::Braces);
            _addArrayAction = _contextMenu->addItem(ShadJsonView::tr("添加数组"), ShadIconType::Brackets);
            _deleteAction = _contextMenu->addItem(ShadJsonView::tr("删除"), ShadIconType::Trash2, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Delete)));
            _contextMenu->setItemDestructive(_deleteAction, true);
            _contextMenu->addSeparator();
            _undoAction = _contextMenu->addItem(ShadJsonView::tr("撤销"), ShadIconType::Undo2, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Undo)));
            _redoAction = _contextMenu->addItem(ShadJsonView::tr("重做"), ShadIconType::Redo2, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Redo)));
            QObject::connect(_addAction, &QAction::triggered, q, [this]() { addChild(QJsonValue(QJsonValue::Null)); });
            QObject::connect(_addObjectAction, &QAction::triggered, q, [this]() { addChild(QJsonObject()); });
            QObject::connect(_addArrayAction, &QAction::triggered, q, [this]() { addChild(QJsonArray()); });
            QObject::connect(_deleteAction, &QAction::triggered, q, [this]() { removeNode(_currentNode); });
            QObject::connect(_undoAction, &QAction::triggered, q, &ShadJsonView::undo);
            QObject::connect(_redoAction, &QAction::triggered, q, &ShadJsonView::redo);
        }
    }
    _copyValueAction->setEnabled(_currentNode >= 0);
    _copyPathAction->setEnabled(_currentNode >= 0);
    _expandAllAction->setEnabled(!_nodes.isEmpty());
    _collapseAllAction->setEnabled(!_nodes.isEmpty());
    if (_addAction != nullptr)
    {
        const int target = insertTarget();
        _addAction->setText(target >= 0 && _nodes.at(target).kind == Kind::Array ? ShadJsonView::tr("添加元素") : ShadJsonView::tr("添加成员"));
        _addAction->setEnabled(target >= 0);
        _addObjectAction->setEnabled(target >= 0);
        _addArrayAction->setEnabled(target >= 0);
        _deleteAction->setEnabled(_currentNode >= 0 && _nodes.at(_currentNode).parent >= 0);
        _undoAction->setEnabled(q->canUndo());
        _redoAction->setEnabled(q->canRedo());
    }
    _contextMenu->popupAt(globalPos);
}
