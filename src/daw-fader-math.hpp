#pragma once

#include <QString>
#include <cmath>
#include <algorithm>

// Fader mapping:
// 0       -> -inf dB (mul = 0.0)
// 1..750  -> -60 dB to 0 dB
// 750     -> 0.0 dB (mul = 1.0)
// 1000    -> +6.0 dB (mul ~2.0)
inline float dawFaderPosToMul(int pos)
{
    if (pos <= 0) return 0.0f;
    if (pos == 750) return 1.0f;

    if (pos < 750) {
        float norm = static_cast<float>(pos) / 750.0f;
        float db = -60.0f * (1.0f - std::pow(norm, 2.5f));
        return std::pow(10.0f, db / 20.0f);
    } else {
        float norm = static_cast<float>(pos - 750) / 250.0f;
        float db = 6.0f * norm;
        return std::pow(10.0f, db / 20.0f);
    }
}

inline int dawMulToFaderPos(float mul)
{
    if (mul <= 1e-4f) return 0;
    if (std::abs(mul - 1.0f) < 0.01f) return 750;

    float db = 20.0f * std::log10(mul);
    if (db <= -60.0f) return 0;

    if (db < 0.0f) {
        float norm = std::pow(std::clamp((60.0f + db) / 60.0f, 0.0f, 1.0f), 1.0f / 2.5f);
        return static_cast<int>(norm * 750.0f);
    } else {
        float norm = std::clamp(db / 6.0f, 0.0f, 1.0f);
        return 750 + static_cast<int>(norm * 250.0f);
    }
}

inline QString dawMulToDbString(float mul)
{
    if (mul <= 1e-4f) {
        return QString("-inf dB");
    }
    float db = 20.0f * std::log10(mul);
    if (std::abs(db) < 0.05f) {
        return QString("0.0 dB");
    }
    return QString("%1%2 dB").arg(db > 0.0f ? "+" : "").arg(db, 0, 'f', 1);
}
