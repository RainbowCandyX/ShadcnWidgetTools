#ifndef SHADALERTDIALOGPRIVATE_H
#define SHADALERTDIALOGPRIVATE_H

#include "ShadDef.h"

class ShadAlertDialogMedia;
class ShadButton;

class ShadAlertDialogPrivate
{
    public:
        ShadAlertDialogPrivate();
        ~ShadAlertDialogPrivate();

        static constexpr int kMediumWidth = 512;
        static constexpr int kSmallWidth = 320;
        static constexpr int kTitlePixelSize = 18;
        static constexpr int kHeaderGap = 6;
        // Medium 有媒体区时媒体区与文字列的间距
        static constexpr int kMediaColumnGap = 24;

        ShadAlertDialogType::Size _size{ShadAlertDialogType::Medium};
        ShadAlertDialogMedia* _media{nullptr};
        ShadButton* _cancelButton{nullptr};
        ShadButton* _actionButton{nullptr};
};

#endif // SHADALERTDIALOGPRIVATE_H
