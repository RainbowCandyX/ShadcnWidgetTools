#include "ShadButtonPrivate.h"

#include <QIcon>

#include "ShadButton.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

ShadButtonPrivate::ShadButtonPrivate()
{
}

ShadButtonPrivate::~ShadButtonPrivate()
{
}

ShadButtonPrivate::SizeMetrics ShadButtonPrivate::sizeMetrics(ShadButtonType::Size size)
{
    switch (size)
    {
        case ShadButtonType::Small:
            return {32, 12, 10, 6, false, 16, 0};
        case ShadButtonType::Large:
            return {40, 24, 16, 8, false, 16, 0};
        case ShadButtonType::Icon:
            return {36, 0, 0, 8, true, 16, 0};
        case ShadButtonType::IconSmall:
            return {32, 0, 0, 6, true, 16, 0};
        case ShadButtonType::IconLarge:
            return {40, 0, 0, 8, true, 16, 0};
        case ShadButtonType::IconExtraSmall:
            return {24, 0, 0, 4, true, 12, 0};
        case ShadButtonType::ExtraSmall:
            return {24, 8, 6, 4, false, 12, 12};
        case ShadButtonType::Medium:
            break;
    }
    return {36, 16, 12, 8, false, 16, 0};
}

QFont ShadButtonPrivate::contentFont() const
{
    Q_Q(const ShadButton);
    QFont font = q->font();
    const int pixelSize = sizeMetrics(_size).fontPixelSize;
    if (pixelSize > 0)
    {
        font.setPixelSize(pixelSize);
    }
    return font;
}

ShadButtonPrivate::VariantColors ShadButtonPrivate::variantColors(ShadButtonType::Variant variant)
{
    using namespace ShadThemeType;
    using ShadStyleHelper::withAlpha;
    const bool isDark = shadTheme->isDark();
    const QColor transparent(0, 0, 0, 0);
    switch (variant)
    {
        case ShadButtonType::Destructive:
            {
                const QColor destructive = shadTheme->getColor(Destructive);
                const QColor text = shadTheme->getColor(DestructiveForeground);
                return {isDark ? withAlpha(destructive, 0.6) : destructive, isDark ? withAlpha(destructive, 0.5) : withAlpha(destructive, 0.9), text, text, transparent, false, false};
            }
        case ShadButtonType::Outline:
            {
                const QColor input = shadTheme->getColor(Input);
                const QColor background = isDark ? withAlpha(input, 0.3) : shadTheme->getColor(Background);
                const QColor hoverBackground = isDark ? withAlpha(input, 0.5) : shadTheme->getColor(Accent);
                const QColor border = isDark ? input : shadTheme->getColor(Border);
                return {background, hoverBackground, shadTheme->getColor(Foreground), shadTheme->getColor(AccentForeground), border, true, false};
            }
        case ShadButtonType::Secondary:
            {
                const QColor secondary = shadTheme->getColor(Secondary);
                const QColor text = shadTheme->getColor(SecondaryForeground);
                return {secondary, withAlpha(secondary, 0.8), text, text, transparent, false, false};
            }
        case ShadButtonType::Ghost:
            {
                const QColor accent = shadTheme->getColor(Accent);
                return {transparent, isDark ? withAlpha(accent, 0.5) : accent, shadTheme->getColor(Foreground), shadTheme->getColor(AccentForeground), transparent, false, false};
            }
        case ShadButtonType::Link:
            {
                const QColor primary = shadTheme->getColor(Primary);
                return {transparent, transparent, primary, primary, transparent, false, true};
            }
        case ShadButtonType::Default:
            break;
    }
    const QColor primary = shadTheme->getColor(Primary);
    const QColor text = shadTheme->getColor(PrimaryForeground);
    return {primary, withAlpha(primary, 0.9), text, text, transparent, false, false};
}

ShadButtonPrivate::VariantColors ShadButtonPrivate::displayColors() const
{
    VariantColors colors = variantColors(_variant);
    if (_textColor.isValid())
    {
        colors.text = _textColor;
        colors.hoverText = _textColor;
    }
    if (_backgroundColor.isValid())
    {
        colors.background = _backgroundColor;
        colors.hoverBackground = ShadStyleHelper::withAlpha(_backgroundColor, 0.9);
    }
    return colors;
}

bool ShadButtonPrivate::hasIcon() const
{
    Q_Q(const ShadButton);
    return _isLoading || _shadIcon != ShadIconType::None || !q->icon().isNull();
}

ShadIconType::IconName ShadButtonPrivate::displayIcon() const
{
    return _isLoading ? ShadIconType::LoaderCircle : _shadIcon;
}

bool ShadButtonPrivate::isActivationKey(int key)
{
    return key == Qt::Key_Space || key == Qt::Key_Enter || key == Qt::Key_Return || key == Qt::Key_Select;
}

bool ShadButtonPrivate::hasMenuIndicator() const
{
    return !_menu.isNull() && _isMenuIndicatorVisible && !sizeMetrics(_size).iconOnly;
}

int ShadButtonPrivate::menuIndicatorExtent() const
{
    if (!hasMenuIndicator())
    {
        return 0;
    }
    const SizeMetrics metrics = sizeMetrics(_size);
    return metrics.gap + metrics.iconSize;
}
