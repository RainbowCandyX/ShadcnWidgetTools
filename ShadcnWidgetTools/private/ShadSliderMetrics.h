#ifndef SHADSLIDERMETRICS_H
#define SHADSLIDERMETRICS_H

// 滑块尺寸常量：轨道 h-1.5，滑块 size-4，hover / focus-visible 时外圈 ring-4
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
