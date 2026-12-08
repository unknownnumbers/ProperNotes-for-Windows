// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <array>

namespace propernotes {

enum class PaperStyle { Blank, Ruled, Grid, Dots, RuledMargin, Vertical };

struct PaperStyleChoice {
    PaperStyle style;
    const char* label;
};

inline constexpr std::array PaperStyleChoices {
    PaperStyleChoice{PaperStyle::Blank, "空白"},
    PaperStyleChoice{PaperStyle::Ruled, "横线"},
    PaperStyleChoice{PaperStyle::RuledMargin, "横线＋红色页边线"},
    PaperStyleChoice{PaperStyle::Vertical, "竖线"},
    PaperStyleChoice{PaperStyle::Grid, "方格"},
    PaperStyleChoice{PaperStyle::Dots, "点阵"},
};

} // namespace propernotes
