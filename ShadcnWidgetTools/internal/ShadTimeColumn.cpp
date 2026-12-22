#include "ShadTimeColumn.h"

#include <QAbstractAnimation>
#include <QChar>
#include <QColor>
#include <QEasingCurve>
#include <QEvent>
#include <QFocusEvent>
#include <QFont>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QRect>
#include <QRectF>
#include <QScrollBar>
#include <QString>
#include <QVariant>
#include <QVariantAnimation>
#include <QWidget>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadMotion.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

namespace
{
    // 选中后滚动到列顶的动画时长
    constexpr int kScrollDurationMs = 200;
    // 格子左右留出内边距，圆角背景不贴边
    constexpr int kCellInset = 4;
} // namespace

// 列的内容：按行绘制各格的文字，处理悬停与点击
class ShadTimeColumnContent : public QWidget
{
    public:
        explicit ShadTimeColumnContent(ShadTimeColumn* column)
            : QWidget(column), _column(column)
        {
            setMouseTracking(true);
            setFocusPolicy(Qt::NoFocus);
        }

        void resetHover()
        {
            setHoverIndex(-1);
        }

    protected:
        void mouseMoveEvent(QMouseEvent* event) override
        {
            setHoverIndex(indexAt(event->position().toPoint().y()));
            QWidget::mouseMoveEvent(event);
        }

        void leaveEvent(QEvent* event) override
        {
            setHoverIndex(-1);
            QWidget::leaveEvent(event);
        }

        void mousePressEvent(QMouseEvent* event) override
        {
            const int index = indexAt(event->position().toPoint().y());
            if (event->button() != Qt::LeftButton || index < 0)
            {
                QWidget::mousePressEvent(event);
                return;
            }
            _column->_isFocusVisible = false;
            _column->setFocus(Qt::MouseFocusReason);
            _column->selectIndexByUser(index);
            event->accept();
        }

        void paintEvent(QPaintEvent* event) override
        {
            using namespace ShadStyleHelper;
            const qreal radius = shadTheme->getRadius(ShadThemeType::Medium);
            const int cellHeight = ShadTimeColumn::kCellHeight;
            const int first = qMax(0, event->rect().top() / cellHeight);
            const int last = qMin(_column->count() - 1, event->rect().bottom() / cellHeight);
            QPainter painter(this);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            painter.setFont(font());
            for (int index = first; index <= last; ++index)
            {
                const QRectF cell(kCellInset, index * cellHeight, width() - 2 * kCellInset, cellHeight);
                const bool isSelected = _column->_values.at(index) == _column->_selectedValue;
                const bool isEnabled = _column->isIndexEnabled(index);
                QColor textColor = shadTheme->getColor(ShadThemeType::Foreground);
                painter.setOpacity(isEnabled ? 1.0 : kDisabledOpacity);
                if (isSelected)
                {
                    fillRoundedRect(&painter, cell, radius, shadTheme->getColor(ShadThemeType::Primary));
                    textColor = shadTheme->getColor(ShadThemeType::PrimaryForeground);
                }
                else if (index == _hoverIndex)
                {
                    fillRoundedRect(&painter, cell, radius, shadTheme->getColor(ShadThemeType::Accent));
                    textColor = shadTheme->getColor(ShadThemeType::AccentForeground);
                }
                painter.setPen(textColor);
                painter.drawText(cell, Qt::AlignCenter, _column->textAt(index));
                painter.setOpacity(1.0);
                // 键盘聚焦时选中格显示 ring 色边框与 3px ring，向内收缩以免被列边缘裁剪
                if (isSelected && _column->hasFocus() && _column->_isFocusVisible)
                {
                    const QRectF ringRect = cell.adjusted(kFocusRingWidth, kFocusRingWidth, -kFocusRingWidth, -kFocusRingWidth);
                    strokeRoundedRect(&painter, ringRect, radius, shadTheme->getColor(ShadThemeType::Ring));
                    drawFocusRing(&painter, ringRect, radius, focusRingColor(false));
                }
            }
        }

    private:
        int indexAt(int y) const
        {
            const int index = y / ShadTimeColumn::kCellHeight;
            return (y >= 0 && index < _column->count() && _column->isIndexEnabled(index)) ? index : -1;
        }

        void setHoverIndex(int index)
        {
            if (_hoverIndex == index)
            {
                return;
            }
            _hoverIndex = index;
            setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
            update();
        }

        ShadTimeColumn* _column{nullptr};
        int _hoverIndex{-1};
};

ShadTimeColumn::ShadTimeColumn(int count, QWidget* parent)
    : ShadScrollArea(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setFixedSize(kColumnWidth, kVisibleRows * kCellHeight);
    ShadStyleHelper::applyFont(this, 14, QFont::Normal);
    _content = new ShadTimeColumnContent(this);
    setWidget(_content);
    QList<int> values;
    for (int value = 0; value < qMax(1, count); ++value)
    {
        values.append(value);
    }
    setValues(values);
    // 滚轮一格滚动一行
    verticalScrollBar()->setSingleStep(kCellHeight);
    _scrollAnimation = new QVariantAnimation(this);
    _scrollAnimation->setDuration(kScrollDurationMs);
    _scrollAnimation->setEasingCurve(QEasingCurve::OutCubic);
    connect(_scrollAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) { verticalScrollBar()->setValue(value.toInt()); });
    connect(shadTheme, &ShadTheme::themeChanged, _content, [this]() { _content->update(); });
}

ShadTimeColumn::~ShadTimeColumn()
{
}

void ShadTimeColumn::setValues(const QList<int>& values, const QStringList& texts)
{
    _values = values;
    _texts = texts;
    _content->resetHover();
    // 底部留出 kVisibleRows - 1 格的空白，最后一格也能滚动到列顶
    _content->setFixedHeight((count() + kVisibleRows - 1) * kCellHeight);
    if (indexOfValue(_selectedValue) < 0)
    {
        _selectedValue = -1;
    }
    _content->update();
}

QList<int> ShadTimeColumn::values() const
{
    return _values;
}

void ShadTimeColumn::setDisabledValues(const QSet<int>& values)
{
    if (_disabledValues == values)
    {
        return;
    }
    _disabledValues = values;
    _content->resetHover();
    _content->update();
}

int ShadTimeColumn::firstEnabledValue() const
{
    const int index = nextEnabledIndex(-1, 1);
    return _values.at(qMax(0, index));
}

void ShadTimeColumn::setSelectedValue(int value)
{
    const int selected = indexOfValue(value) >= 0 ? value : -1;
    if (_selectedValue == selected)
    {
        return;
    }
    _selectedValue = selected;
    _content->update();
}

int ShadTimeColumn::selectedValue() const
{
    return _selectedValue;
}

void ShadTimeColumn::scrollToValue(int value, bool animated)
{
    const int target = qBound(verticalScrollBar()->minimum(), qMax(0, indexOfValue(value)) * kCellHeight, verticalScrollBar()->maximum());
    _scrollAnimation->stop();
    if (!animated || !isVisible())
    {
        verticalScrollBar()->setValue(target);
        return;
    }
    _scrollAnimation->setStartValue(verticalScrollBar()->value());
    _scrollAnimation->setEndValue(target);
    ShadMotion::start(_scrollAnimation);
}

bool ShadTimeColumn::isFocusVisible() const
{
    return _isFocusVisible;
}

void ShadTimeColumn::keyPressEvent(QKeyEvent* event)
{
    const int current = indexOfValue(_selectedValue);
    switch (event->key())
    {
        case Qt::Key_Up:
            selectIndexByUser(current < 0 ? nextEnabledIndex(-1, 1) : nextEnabledIndex(current, -1));
            break;
        case Qt::Key_Down:
            selectIndexByUser(current < 0 ? nextEnabledIndex(-1, 1) : nextEnabledIndex(current, 1));
            break;
        case Qt::Key_Home:
            selectIndexByUser(nextEnabledIndex(-1, 1));
            break;
        case Qt::Key_End:
            selectIndexByUser(nextEnabledIndex(count(), -1));
            break;
        case Qt::Key_Left:
            Q_EMIT moveFocusRequested(-1);
            break;
        case Qt::Key_Right:
            Q_EMIT moveFocusRequested(1);
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            Q_EMIT confirmRequested();
            break;
        default:
            // 其余按键（包括 Esc）交给父组件，浮层可以按 Esc 关闭
            event->ignore();
            return;
    }
    _isFocusVisible = true;
    _content->update();
    event->accept();
}

void ShadTimeColumn::focusInEvent(QFocusEvent* event)
{
    _isFocusVisible = ShadStyleHelper::resolveFocusVisible(_isFocusVisible, event);
    _content->update();
    ShadScrollArea::focusInEvent(event);
}

void ShadTimeColumn::focusOutEvent(QFocusEvent* event)
{
    _content->update();
    ShadScrollArea::focusOutEvent(event);
}

int ShadTimeColumn::count() const
{
    return int(_values.size());
}

int ShadTimeColumn::indexOfValue(int value) const
{
    return value < 0 ? -1 : int(_values.indexOf(value));
}

QString ShadTimeColumn::textAt(int index) const
{
    if (index < _texts.size())
    {
        return _texts.at(index);
    }
    return QStringLiteral("%1").arg(_values.at(index), 2, 10, QLatin1Char('0'));
}

bool ShadTimeColumn::isIndexEnabled(int index) const
{
    return !_disabledValues.contains(_values.at(index));
}

int ShadTimeColumn::nextEnabledIndex(int from, int step) const
{
    const int total = count();
    int index = from;
    for (int attempt = 0; attempt < total; ++attempt)
    {
        index = ((index + step) % total + total) % total;
        if (isIndexEnabled(index))
        {
            return index;
        }
    }
    return -1;
}

void ShadTimeColumn::selectIndexByUser(int index)
{
    if (index < 0 || index >= count() || !isIndexEnabled(index))
    {
        return;
    }
    const int value = _values.at(index);
    setSelectedValue(value);
    scrollToValue(value, true);
    Q_EMIT valueSelected(value);
}
