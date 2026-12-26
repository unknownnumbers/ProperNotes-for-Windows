// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>
#include <QVector>
#include <QPointF>
#include <cmath>
#include <optional>

namespace propernotes {

inline constexpr qsizetype MaxOutlineTitleLength = 512;

// An XYZ destination can omit any coordinate. ProperNotes also records where
// its page point lay within the viewport and the active layout/zoom modes.
struct OutlineViewport {
    QPointF anchor;
    qreal zoom = 1;
    int layout = 0;
    int zoomMode = 0;
    bool operator==(const OutlineViewport&) const = default;
};

struct OutlineDestination {
    // The page-bounding variants remain distinct from ordinary /Fit. Some
    // early ProperNotes versions used the latter for a page-only bookmark.
    enum class Kind { XYZ, Fit, FitH, FitV, FitR, FitB, FitBH, FitBV };
    std::optional<qreal> left, top, zoom;
    std::optional<OutlineViewport> viewport;
    Kind kind = Kind::XYZ;
    std::optional<qreal> right, bottom;
    bool operator==(const OutlineDestination&) const = default;
};

// Resolved page/position alone cannot tell a named destination or an action
// from a plain page jump. Only an explicit target edit may replace either.
enum class OutlineTargetKind { WholePage, View, Named, Action, Unset, Unknown };

struct OutlineEntry {
    quint64 id = 0; // Zero requests a new entry. Existing IDs are document-local.
    QString title;
    int page = -1;
    QVector<OutlineEntry> children;
    std::optional<OutlineDestination> destination;
    OutlineTargetKind targetKind = OutlineTargetKind::Unknown;
    bool operator==(const OutlineEntry& other) const;
};

using OutlineTree = QVector<OutlineEntry>;

inline bool OutlineEntry::operator==(const OutlineEntry& other) const
{
    return id == other.id && title == other.title && page == other.page &&
           destination == other.destination && targetKind == other.targetKind && children == other.children;
}

// PDF4QT writes PDF real numbers to five fractional digits. Compaction may
// also renumber indirect references, so compare the resolved destination.
inline bool equivalentDestination(const std::optional<OutlineDestination>& a,
                                  const std::optional<OutlineDestination>& b)
{
    if (!a || !b) {
        // New entries passed to the outline writer without an explicit view
        // are serialized as the standard page-wide /Fit destination.
        const auto& present = a ? a : b;
        return !present || present->kind == OutlineDestination::Kind::Fit;
    }
    const auto same = [](const std::optional<qreal>& x, const std::optional<qreal>& y) {
        return x && y ? std::abs(*x - *y) <= 0.0000051 : bool(x) == bool(y);
    };
    if (a->kind != b->kind || !same(a->left, b->left) || !same(a->top, b->top) ||
        !same(a->right, b->right) || !same(a->bottom, b->bottom) || !same(a->zoom, b->zoom)) return false;
    const auto& x = a->viewport;
    const auto& y = b->viewport;
    if (!x || !y) return bool(x) == bool(y);
    return x->layout == y->layout && x->zoomMode == y->zoomMode &&
           std::abs(x->zoom - y->zoom) <= 1e-9 &&
           same(x->anchor.x(), y->anchor.x()) && same(x->anchor.y(), y->anchor.y());
}

inline bool equivalentOutline(const OutlineTree& lhs, const OutlineTree& rhs)
{
    if (lhs.size() != rhs.size()) return false;
    for (qsizetype i = 0; i < lhs.size(); ++i) {
        if (lhs[i].title != rhs[i].title || lhs[i].page != rhs[i].page ||
            (lhs[i].id != 0 && lhs[i].targetKind != rhs[i].targetKind) ||
            !equivalentDestination(lhs[i].destination, rhs[i].destination) ||
            !equivalentOutline(lhs[i].children, rhs[i].children)) return false;
    }
    return true;
}

} // namespace propernotes
