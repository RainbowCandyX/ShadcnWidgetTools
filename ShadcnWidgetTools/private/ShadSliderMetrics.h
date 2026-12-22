#ifndef SHADSLIDERMETRICS_H
#define SHADSLIDERMETRICS_H

// 滑块尺寸常量，悬停或键盘焦点时显示外圈
namespace ShadSliderMetrics
{
    constexpr int kThumbSize = 16;
    constexpr int kTrackThickness = 6;
    constexpr int kRingWidth = 4;
    constexpr int kDefaultLength = 160;
    // 刻度线与滑块外圈的间距、刻度线长度
    constexpr int kTickGap = 2;
    constexpr int kTickLength = 4;
} // namespace ShadSliderMetrics

#endif // SHADSLIDERMETRICS_H
