#ifndef CORE_BRIDGE_CORE_INTERNAL_H
#define CORE_BRIDGE_CORE_INTERNAL_H

#include "core_api.h"
#include "simulation.h"
#include "types.h"
#include "ui_panels.h"

#include <algorithm>
#include <cstring>
#include <string>

struct CoreContext {
    GameState gs;
    UIState ui;
    SimulationTimers timers;
    Snowflake snowflakes[MAX_SNOWFLAKES]{};
    std::string workDir;
    float elapsedSimTime = 0.0f;
};

inline int32_t CoreCopyStr(const std::string& src, char* outBuf, int32_t bufSize) {
    if (!outBuf || bufSize <= 0) return static_cast<int32_t>(src.size());
    int32_t copyLen = std::min<int32_t>(static_cast<int32_t>(src.size()), bufSize - 1);
    if (copyLen > 0) std::memcpy(outBuf, src.data(), static_cast<size_t>(copyLen));
    outBuf[copyLen] = '\0';
    return copyLen;
}

inline std::string CoreJsonEsc(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char ch : s) {
        switch (ch) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (static_cast<unsigned char>(ch) >= 0x20) out.push_back(ch);
                break;
        }
    }
    return out;
}

#endif // CORE_BRIDGE_CORE_INTERNAL_H
