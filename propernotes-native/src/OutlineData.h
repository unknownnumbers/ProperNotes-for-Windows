// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>
#include <QVector>

namespace propernotes {

inline constexpr qsizetype MaxOutlineTitleLength = 512;

struct OutlineEntry {
    quint64 id = 0; // Zero requests a new entry. Existing IDs are document-local.
    QString title;
    int page = -1;
    QVector<OutlineEntry> children;
    bool operator==(const OutlineEntry& other) const;
};

using OutlineTree = QVector<OutlineEntry>;

inline bool OutlineEntry::operator==(const OutlineEntry& other) const
{
    return id == other.id && title == other.title && page == other.page && children == other.children;
}

// Compaction during save may renumber indirect PDF references.
inline bool equivalentOutline(const OutlineTree& lhs, const OutlineTree& rhs)
{
    if (lhs.size() != rhs.size()) return false;
    for (qsizetype i = 0; i < lhs.size(); ++i) {
        if (lhs[i].title != rhs[i].title || lhs[i].page != rhs[i].page ||
            !equivalentOutline(lhs[i].children, rhs[i].children)) return false;
    }
    return true;
}

} // namespace propernotes
