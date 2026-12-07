#ifndef SHADTERMINALPARSER_H
#define SHADTERMINALPARSER_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QtGlobal>

class ShadTerminalScreen;

// UTF-8 解码与 xterm 转义序列解析，结果写入 ShadTerminalScreen
// 应答、响铃与标题在 feed 结束后通过 take* 取出，避免解析中途回调
class ShadTerminalParser
{
    public:
        explicit ShadTerminalParser(ShadTerminalScreen* screen);

        void feed(const QByteArray& data);

        QByteArray takeResponses();
        bool takeBell();
        bool takeTitle(QString* title);

    private:
        enum class State
        {
            Ground,
            Escape,
            EscapeIntermediate,
            CsiParam,
            CsiIgnore,
            OscString,
            StringIgnore,
        };

        static constexpr int kMaxParams = 32;
        static constexpr int kMaxParamValue = 65535;
        static constexpr int kMaxOscLength = 4096;
        static constexpr int kMaxResponseLength = 4096;

        void decodeByte(uchar byte);
        void process(char32_t codePoint);
        void execute(char32_t control);
        void beginSequence();
        void collectIntermediate(char32_t codePoint);
        void pushParam(bool isSubParam);
        void escapeDispatch(char32_t finalChar);
        void csiDispatch(char32_t finalChar);
        void oscDispatch();
        void selectGraphicRendition();
        void setModes(bool enabled);
        void appendResponse(const QByteArray& response);
        int param(int index, int defaultValue) const;
        int rawParam(int index) const;

        ShadTerminalScreen* _screen{nullptr};
        State _state{State::Ground};
        QList<int> _params;
        QList<bool> _subParamFlags;
        QString _oscText;
        QString _title;
        QByteArray _responses;
        char32_t _utf8CodePoint{0};
        char32_t _utf8Minimum{0};
        int _utf8Remaining{0};
        char32_t _privateMarker{0};
        char32_t _intermediate{0};
        bool _isParamOverflow{false};
        bool _hasBell{false};
        bool _hasTitle{false};
};

#endif // SHADTERMINALPARSER_H
