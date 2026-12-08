#include "ShadHexFindBar.h"

#include <QAbstractButton>
#include <QApplication>
#include <QContextMenuEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QRectF>
#include <QSizePolicy>
#include <QWheelEvent>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadButton.h"
#include "ShadDef.h"
#include "ShadInput.h"
#include "ShadSegmented.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

namespace
{
    constexpr int kCardPadding = 1;
    constexpr int kItemGap = 2;
    constexpr int kInputMinWidth = 96;
    constexpr int kHexModeIndex = 0;
    constexpr int kTextModeIndex = 1;
} // namespace

ShadHexFindBar::ShadHexFindBar(QWidget* parent)
    : QWidget(parent)
{
    setFont(QApplication::font(this));
    setCursor(Qt::ArrowCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(kShadowMarginX + kCardPadding, kShadowMarginTop + kCardPadding, kShadowMarginX + kCardPadding, kShadowMarginBottom + kCardPadding);
    layout->setSpacing(0);

    _input = new ShadInput(this);
    _input->setLeadingIcon(ShadIconType::Search);
    _input->setMinimumWidth(kInputMinWidth);
    _input->installEventFilter(this);
    layout->addWidget(_input, 1, Qt::AlignVCenter);
    layout->addSpacing(kItemGap);

    _modeSegmented = new ShadSegmented(this);
    _modeSegmented->setSegmentedSize(ShadSegmentedType::Small);
    _modeSegmented->setFocusPolicy(Qt::NoFocus);
    _modeSegmented->addItem(QString());
    _modeSegmented->addItem(QString());
    _modeSegmented->setCurrentIndex(kHexModeIndex);
    layout->addWidget(_modeSegmented, 0, Qt::AlignVCenter);
    layout->addSpacing(kItemGap);

    _previousButton = createButton(ShadIconType::ChevronUp);
    _nextButton = createButton(ShadIconType::ChevronDown);
    _closeButton = createButton(ShadIconType::X);
    layout->addWidget(_previousButton, 0, Qt::AlignVCenter);
    layout->addWidget(_nextButton, 0, Qt::AlignVCenter);
    layout->addWidget(_closeButton, 0, Qt::AlignVCenter);

    connect(_input, &QLineEdit::textChanged, this, [this]()
    {
        _isNotFound = false;
        updateInvalid();
    });
    connect(_modeSegmented, &ShadSegmented::currentIndexChanged, this, [this]()
    {
        _isNotFound = false;
        retranslate();
        updateInvalid();
    });
    connect(_previousButton, &QAbstractButton::clicked, this, [this]() { Q_EMIT findRequested(true); });
    connect(_nextButton, &QAbstractButton::clicked, this, [this]() { Q_EMIT findRequested(false); });
    connect(_closeButton, &QAbstractButton::clicked, this, &ShadHexFindBar::closeRequested);
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
    retranslate();
}

ShadHexFindBar::~ShadHexFindBar()
{
}

int ShadHexFindBar::hexValue(QChar character)
{
    const char16_t code = character.unicode();
    if (code >= u'0' && code <= u'9')
    {
        return code - u'0';
    }
    if (code >= u'a' && code <= u'f')
    {
        return code - u'a' + 10;
    }
    if (code >= u'A' && code <= u'F')
    {
        return code - u'A' + 10;
    }
    return -1;
}

bool ShadHexFindBar::parseHex(const QString& text, QByteArray* bytes)
{
    QByteArray result;
    result.reserve(text.size() / 2);
    int high = -1;
    bool isTokenStart = true;
    for (qsizetype index = 0; index < text.size(); ++index)
    {
        const QChar character = text.at(index);
        if (character.isSpace() || character == QLatin1Char(','))
        {
            isTokenStart = true;
            continue;
        }
        if (isTokenStart && character == QLatin1Char('0') && index + 1 < text.size() && (text.at(index + 1) == QLatin1Char('x') || text.at(index + 1) == QLatin1Char('X')))
        {
            ++index;
            isTokenStart = false;
            continue;
        }
        isTokenStart = false;
        const int value = hexValue(character);
        if (value < 0)
        {
            return false;
        }
        if (high < 0)
        {
            high = value;
        }
        else
        {
            result.append(char((high << 4) | value));
            high = -1;
        }
    }
    if (high >= 0)
    {
        return false;
    }
    *bytes = result;
    return true;
}

bool ShadHexFindBar::pattern(QByteArray* bytes) const
{
    if (isTextMode())
    {
        *bytes = _input->text().toUtf8();
        return true;
    }
    return parseHex(_input->text(), bytes);
}

void ShadHexFindBar::setPattern(const QByteArray& bytes)
{
    if (isTextMode())
    {
        const QString text = QString::fromUtf8(bytes);
        bool isPlainText = text.toUtf8() == bytes;
        for (const char byte : bytes)
        {
            const uchar value = uchar(byte);
            if (value < 0x20 || value == 0x7F)
            {
                isPlainText = false;
            }
        }
        if (isPlainText)
        {
            _input->setText(text);
            return;
        }
        _modeSegmented->setCurrentIndex(kHexModeIndex);
    }
    _input->setText(QString::fromLatin1(bytes.toHex(' ').toUpper()));
}

void ShadHexFindBar::setNotFound(bool notFound)
{
    _isNotFound = notFound;
    updateInvalid();
}

void ShadHexFindBar::focusInput()
{
    _input->setFocus(Qt::OtherFocusReason);
    _input->selectAll();
}

bool ShadHexFindBar::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != _input || (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride))
    {
        return QWidget::eventFilter(watched, event);
    }
    QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
    const bool isEnter = keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter;
    const bool isEscape = keyEvent->key() == Qt::Key_Escape;
    const bool isFindNext = keyEvent->matches(QKeySequence::FindNext);
    const bool isFindPrevious = keyEvent->matches(QKeySequence::FindPrevious);
    const bool isFind = keyEvent->matches(QKeySequence::Find);
    if (!isEnter && !isEscape && !isFindNext && !isFindPrevious && !isFind)
    {
        return QWidget::eventFilter(watched, event);
    }
    keyEvent->accept();
    if (event->type() == QEvent::ShortcutOverride)
    {
        return true;
    }
    if (isEscape)
    {
        Q_EMIT closeRequested();
    }
    else if (isEnter)
    {
        Q_EMIT findRequested(keyEvent->modifiers().testFlag(Qt::ShiftModifier));
    }
    else if (isFind)
    {
        _input->selectAll();
    }
    else
    {
        Q_EMIT findRequested(isFindPrevious);
    }
    return true;
}

void ShadHexFindBar::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
    {
        retranslate();
    }
    QWidget::changeEvent(event);
}

void ShadHexFindBar::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape)
    {
        Q_EMIT closeRequested();
    }
    event->accept();
}

void ShadHexFindBar::mousePressEvent(QMouseEvent* event)
{
    event->accept();
}

void ShadHexFindBar::wheelEvent(QWheelEvent* event)
{
    event->accept();
}

void ShadHexFindBar::contextMenuEvent(QContextMenuEvent* event)
{
    event->accept();
}

void ShadHexFindBar::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    using namespace ShadStyleHelper;
    // 对应 bg-popover border rounded-md shadow-md
    const QRectF card = QRectF(rect()).adjusted(kShadowMarginX, kShadowMarginTop, -kShadowMarginX, -kShadowMarginBottom);
    const qreal radius = shadTheme->getRadius(ShadThemeType::Medium);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    drawShadowMd(&painter, card, radius);
    fillRoundedRect(&painter, card, radius, shadTheme->getColor(ShadThemeType::Popover));
    strokeRoundedRect(&painter, card, radius, shadTheme->getColor(ShadThemeType::Border));
}

ShadButton* ShadHexFindBar::createButton(ShadIconType::IconName icon)
{
    ShadButton* button = new ShadButton(this);
    button->setVariant(ShadButtonType::Ghost);
    button->setButtonSize(ShadButtonType::IconSmall);
    button->setShadIcon(icon);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

bool ShadHexFindBar::isTextMode() const
{
    return _modeSegmented->getCurrentIndex() == kTextModeIndex;
}

void ShadHexFindBar::updateInvalid()
{
    QByteArray bytes;
    const bool isValid = pattern(&bytes);
    _input->setInvalid(!_input->text().isEmpty() && (!isValid || _isNotFound));
}

void ShadHexFindBar::retranslate()
{
    _modeSegmented->setItemText(kHexModeIndex, tr("十六进制"));
    _modeSegmented->setItemText(kTextModeIndex, tr("文本"));
    _input->setPlaceholderText(isTextMode() ? tr("查找文本") : tr("十六进制，例如 4D 5A"));
    _previousButton->setToolTip(tr("上一个"));
    _nextButton->setToolTip(tr("下一个"));
    _closeButton->setToolTip(tr("关闭"));
}
