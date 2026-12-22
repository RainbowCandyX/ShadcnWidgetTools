#include "ShadCodeFindBar.h"

#include <QAbstractButton>
#include <QApplication>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QRectF>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <initializer_list>

#include "ShadButton.h"
#include "ShadInput.h"
#include "ShadLabel.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadToggle.h"

namespace
{
    constexpr int kCardPadding = 1;
    constexpr int kItemGap = 2;
    constexpr int kInputMinWidth = 96;
    constexpr int kResultMinWidth = 56;
} // namespace

ShadCodeFindBar::ShadCodeFindBar(QWidget* parent)
    : QWidget(parent)
{
    setFont(QApplication::font(this));
    setCursor(Qt::ArrowCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(kShadowMarginX + kCardPadding, kShadowMarginTop + kCardPadding, kShadowMarginX + kCardPadding, kShadowMarginBottom + kCardPadding);
    layout->setSpacing(0);

    QHBoxLayout* findLayout = new QHBoxLayout();
    findLayout->setContentsMargins(0, 0, 0, 0);
    findLayout->setSpacing(0);
    _expandButton = createButton(ShadIconType::ChevronRight);
    _findInput = new ShadInput(this);
    _findInput->setLeadingIcon(ShadIconType::Search);
    _findInput->setMinimumWidth(kInputMinWidth);
    _findInput->installEventFilter(this);
    _resultLabel = new ShadLabel(this);
    _resultLabel->setColorRole(ShadThemeType::MutedForeground);
    _resultLabel->setAlignment(Qt::AlignCenter);
    _resultLabel->setMinimumWidth(kResultMinWidth);
    ShadStyleHelper::applyFont(_resultLabel, 12, QFont::Normal);
    _caseToggle = createToggle(ShadIconType::CaseSensitive);
    _wordToggle = createToggle(ShadIconType::WholeWord);
    _regexToggle = createToggle(ShadIconType::Regex);
    _previousButton = createButton(ShadIconType::ChevronUp);
    _nextButton = createButton(ShadIconType::ChevronDown);
    _closeButton = createButton(ShadIconType::X);
    findLayout->addWidget(_expandButton, 0, Qt::AlignVCenter);
    findLayout->addWidget(_findInput, 1, Qt::AlignVCenter);
    findLayout->addSpacing(kItemGap);
    findLayout->addWidget(_resultLabel, 0, Qt::AlignVCenter);
    findLayout->addSpacing(kItemGap);
    findLayout->addWidget(_caseToggle, 0, Qt::AlignVCenter);
    findLayout->addWidget(_wordToggle, 0, Qt::AlignVCenter);
    findLayout->addWidget(_regexToggle, 0, Qt::AlignVCenter);
    findLayout->addWidget(_previousButton, 0, Qt::AlignVCenter);
    findLayout->addWidget(_nextButton, 0, Qt::AlignVCenter);
    findLayout->addWidget(_closeButton, 0, Qt::AlignVCenter);
    layout->addLayout(findLayout);

    _replaceRow = new QWidget(this);
    QHBoxLayout* replaceLayout = new QHBoxLayout(_replaceRow);
    replaceLayout->setContentsMargins(_expandButton->sizeHint().width(), 0, 0, 0);
    replaceLayout->setSpacing(0);
    _replaceInput = new ShadInput(_replaceRow);
    _replaceInput->setLeadingIcon(ShadIconType::Replace);
    _replaceInput->setMinimumWidth(kInputMinWidth);
    _replaceInput->installEventFilter(this);
    _replaceButton = createButton(ShadIconType::Replace);
    _replaceAllButton = createButton(ShadIconType::ReplaceAll);
    replaceLayout->addWidget(_replaceInput, 1, Qt::AlignVCenter);
    replaceLayout->addSpacing(kItemGap);
    replaceLayout->addWidget(_replaceButton, 0, Qt::AlignVCenter);
    replaceLayout->addWidget(_replaceAllButton, 0, Qt::AlignVCenter);
    layout->addWidget(_replaceRow);

    connect(_findInput, &QLineEdit::textChanged, this, &ShadCodeFindBar::findTextChanged);
    connect(_replaceInput, &QLineEdit::textChanged, this, &ShadCodeFindBar::replaceTextChanged);
    connect(_expandButton, &QAbstractButton::clicked, this, [this]()
    {
        setReplaceVisible(!_isReplaceVisible);
        Q_EMIT replaceVisibleChanged(_isReplaceVisible);
    });
    for (ShadToggle* toggle : {_caseToggle, _wordToggle, _regexToggle})
    {
        connect(toggle, &QAbstractButton::toggled, this, [this]() { Q_EMIT findOptionsChanged(findOptions()); });
    }
    connect(_previousButton, &QAbstractButton::clicked, this, [this]() { Q_EMIT findRequested(true); });
    connect(_nextButton, &QAbstractButton::clicked, this, [this]() { Q_EMIT findRequested(false); });
    connect(_replaceButton, &QAbstractButton::clicked, this, &ShadCodeFindBar::replaceRequested);
    connect(_replaceAllButton, &QAbstractButton::clicked, this, &ShadCodeFindBar::replaceAllRequested);
    connect(_closeButton, &QAbstractButton::clicked, this, &ShadCodeFindBar::closeRequested);
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
    updateReplaceRow();
    retranslate();
}

ShadCodeFindBar::~ShadCodeFindBar()
{
}

void ShadCodeFindBar::setFindText(const QString& text)
{
    if (_findInput->text() != text)
    {
        const QSignalBlocker blocker(this);
        _findInput->setText(text);
    }
}

void ShadCodeFindBar::setReplaceText(const QString& text)
{
    if (_replaceInput->text() != text)
    {
        const QSignalBlocker blocker(this);
        _replaceInput->setText(text);
    }
}

void ShadCodeFindBar::setFindOptions(ShadCodeEditorType::FindOptions options)
{
    const QSignalBlocker blocker(this);
    _caseToggle->setChecked(options.testFlag(ShadCodeEditorType::FindCaseSensitive));
    _wordToggle->setChecked(options.testFlag(ShadCodeEditorType::FindWholeWord));
    _regexToggle->setChecked(options.testFlag(ShadCodeEditorType::FindRegularExpression));
}

void ShadCodeFindBar::setReplaceVisible(bool visible)
{
    _isReplaceVisible = visible;
    updateReplaceRow();
}

void ShadCodeFindBar::setReplaceAllowed(bool allowed)
{
    _isReplaceAllowed = allowed;
    updateReplaceRow();
}

void ShadCodeFindBar::setResult(int current, int count, bool isValid)
{
    _currentMatch = current;
    _matchCount = count;
    _isValid = isValid;
    updateResultText();
}

void ShadCodeFindBar::focusFindInput()
{
    _findInput->setFocus(Qt::OtherFocusReason);
    _findInput->selectAll();
}

bool ShadCodeFindBar::eventFilter(QObject* watched, QEvent* event)
{
    if ((watched != _findInput && watched != _replaceInput) || (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride))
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
    else if (isEnter && watched == _replaceInput)
    {
        Q_EMIT replaceRequested();
    }
    else if (isEnter)
    {
        Q_EMIT findRequested(keyEvent->modifiers().testFlag(Qt::ShiftModifier));
    }
    else if (isFind)
    {
        focusFindInput();
    }
    else
    {
        Q_EMIT findRequested(isFindPrevious);
    }
    return true;
}

void ShadCodeFindBar::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
    {
        retranslate();
    }
    QWidget::changeEvent(event);
}

void ShadCodeFindBar::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape)
    {
        Q_EMIT closeRequested();
    }
    event->accept();
}

void ShadCodeFindBar::mousePressEvent(QMouseEvent* event)
{
    event->accept();
}

void ShadCodeFindBar::wheelEvent(QWheelEvent* event)
{
    event->accept();
}

void ShadCodeFindBar::contextMenuEvent(QContextMenuEvent* event)
{
    event->accept();
}

void ShadCodeFindBar::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    using namespace ShadStyleHelper;
    const QRectF card = QRectF(rect()).adjusted(kShadowMarginX, kShadowMarginTop, -kShadowMarginX, -kShadowMarginBottom);
    const qreal radius = shadTheme->getRadius(ShadThemeType::Medium);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    drawShadowMd(&painter, card, radius);
    fillRoundedRect(&painter, card, radius, shadTheme->getColor(ShadThemeType::Popover));
    strokeRoundedRect(&painter, card, radius, shadTheme->getColor(ShadThemeType::Border));
}

ShadButton* ShadCodeFindBar::createButton(ShadIconType::IconName icon)
{
    ShadButton* button = new ShadButton(this);
    button->setVariant(ShadButtonType::Ghost);
    button->setButtonSize(ShadButtonType::IconSmall);
    button->setShadIcon(icon);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

ShadToggle* ShadCodeFindBar::createToggle(ShadIconType::IconName icon)
{
    ShadToggle* toggle = new ShadToggle(icon, this);
    toggle->setToggleSize(ShadToggleType::Small);
    toggle->setFocusPolicy(Qt::NoFocus);
    return toggle;
}

ShadCodeEditorType::FindOptions ShadCodeFindBar::findOptions() const
{
    ShadCodeEditorType::FindOptions options = ShadCodeEditorType::NoFindOption;
    options.setFlag(ShadCodeEditorType::FindCaseSensitive, _caseToggle->isChecked());
    options.setFlag(ShadCodeEditorType::FindWholeWord, _wordToggle->isChecked());
    options.setFlag(ShadCodeEditorType::FindRegularExpression, _regexToggle->isChecked());
    return options;
}

void ShadCodeFindBar::updateReplaceRow()
{
    _expandButton->setVisible(_isReplaceAllowed);
    _expandButton->setShadIcon(_isReplaceVisible ? ShadIconType::ChevronDown : ShadIconType::ChevronRight);
    _replaceRow->setVisible(_isReplaceAllowed && _isReplaceVisible);
}

void ShadCodeFindBar::updateResultText()
{
    const bool hasText = !_findInput->text().isEmpty();
    const bool hasNoResult = hasText && (!_isValid || _matchCount == 0);
    QString text;
    if (hasNoResult)
    {
        text = _isValid ? tr("无结果") : tr("表达式无效");
    }
    else if (hasText)
    {
        text = QStringLiteral("%1/%2").arg(_currentMatch + 1).arg(_matchCount);
    }
    _resultLabel->setText(text);
    _findInput->setInvalid(hasNoResult);
    _replaceButton->setEnabled(_matchCount > 0);
    _replaceAllButton->setEnabled(_matchCount > 0);
}

void ShadCodeFindBar::retranslate()
{
    _findInput->setPlaceholderText(tr("查找"));
    _replaceInput->setPlaceholderText(tr("替换为"));
    _expandButton->setToolTip(tr("显示或隐藏替换"));
    _caseToggle->setToolTip(tr("区分大小写"));
    _wordToggle->setToolTip(tr("全字匹配"));
    _regexToggle->setToolTip(tr("正则表达式"));
    _previousButton->setToolTip(tr("上一个"));
    _nextButton->setToolTip(tr("下一个"));
    _closeButton->setToolTip(tr("关闭"));
    _replaceButton->setToolTip(tr("替换"));
    _replaceAllButton->setToolTip(tr("全部替换"));
    updateResultText();
}
