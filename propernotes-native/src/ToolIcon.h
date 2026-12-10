// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "FavoriteTools.h"
#include <QIcon>
#include <QPalette>

class QToolButton;
class QWidget;

namespace propernotes {
inline constexpr int ReaderGlyphSize=24;
inline constexpr int ReaderButtonSize=44;
// SVG geometry is rendered at the requested size and screen pixel ratio.
QIcon uiIcon(const QString& name, const QPalette& palette, const QColor& color = {});
QIcon favoriteIcon(const FavoriteTool& favorite, const QPalette& palette);
void configureReaderIconButton(QToolButton* button);
QToolButton* createFavoriteButton(const FavoriteTool& favorite, QWidget* parent);
}
