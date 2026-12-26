// SPDX-License-Identifier: GPL-3.0-only
#include "PdfOutline.h"

#include <pdfaction.h>
#include <pdfcatalog.h>
#include <pdfdocument.h>
#include <pdfdocumentbuilder.h>
#include <pdfencoding.h>
#include <pdfobject.h>
#include <pdfpage.h>

#include <map>
#include <set>
#include <stdexcept>
#include <utility>

namespace propernotes {
namespace {

using Object = pdf::PDFObject;
using Reference = pdf::PDFObjectReference;
using Dictionary = pdf::PDFDictionary;
using DictBuilder = pdf::PDFDictionaryBuilder;
using PageIndices = std::map<Reference, int>;

constexpr int MaxDepth = 64;
constexpr qsizetype MaxEntries = 10000;

[[noreturn]] void outlineError()
{
    throw std::runtime_error(QStringLiteral("此 PDF 的目录结构无法安全编辑。原有目录保留。").toUtf8().constData());
}

void put(DictBuilder& dictionary, const char* name, Object value)
{
    dictionary.setEntry(pdf::PDFInplaceOrMemoryString(name), std::move(value));
}

const Dictionary* readCatalog(const pdf::PDFDocument& document)
{
    const auto* trailer = document.getTrailerDictionary();
    return trailer ? document.getDictionaryFromObject(trailer->get("Root")) : nullptr;
}

Object localDestination(const pdf::PDFDocument& document, const Dictionary& item)
{
    if (!item.get("A").isNull()) {
        const auto* action = document.getDictionaryFromObject(item.get("A"));
        if (!action) return {};
        const auto& type = document.getObject(action->get("S"));
        if (type.isName() && type.getString() == "GoTo") return action->get("D");
        return {};
    }
    return item.get("Dest");
}

std::optional<qreal> finiteNumber(qreal value)
{
    return std::isfinite(value) ? std::optional<qreal>(value) : std::nullopt;
}

constexpr qint64 CoordinateScale = 1000000000;

std::optional<OutlineViewport> readViewport(const pdf::PDFDocument& document, const Dictionary& item,
                                            const pdf::PDFDestination& target)
{
    const auto* view = document.getDictionaryFromObject(item.get("ProperNotesView"));
    if (!view) return {};
    const auto integer = [&](const char* key) -> qint64 {
        const auto& value = document.getObject(view->get(key));
        return value.isInt() ? value.getInteger() : -1;
    };
    if (integer("Version") != 1) return {};
    // An external PDF editor can retarget a bookmark without understanding
    // our extra settings. In that case follow the new standard destination.
    const auto binding = pdf::PDFDestination::parse(&document.getStorage(), view->get("Target"));
    if (binding.getDestinationType() != pdf::DestinationType::XYZ ||
        binding.getPageReference() != target.getPageReference() || binding.getLeft() != target.getLeft() ||
        binding.getTop() != target.getTop() || binding.getZoom() != target.getZoom()) return {};
    const qint64 layout = integer("Layout"), mode = integer("ZoomMode"), zoom = integer("Scale");
    const qint64 x = integer("AnchorX"), y = integer("AnchorY");
    if (layout < 0 || layout > 3 || mode < 0 || mode > 3 || zoom < 1000 || zoom > 4 * CoordinateScale ||
        x < 0 || x > CoordinateScale || y < 0 || y > CoordinateScale) return {};
    return OutlineViewport{{qreal(x) / CoordinateScale, qreal(y) / CoordinateScale},
                           qreal(zoom) / CoordinateScale, int(layout), int(mode)};
}

int targetPage(const pdf::PDFDocument& document, const PageIndices* pages, const Dictionary& item,
               std::optional<OutlineDestination>& position)
{
    auto destination = pdf::PDFDestination::parse(&document.getStorage(), localDestination(document, item));
    // Named destinations can refer to a name tree or the legacy /Dests
    // dictionary. PDF4QT resolves both into the same catalog lookup.
    for (int hop = 0; destination.isNamedDestination() && hop < 16; ++hop) {
        const auto& name = destination.getName();
        const auto* target = document.getCatalog()->getNamedDestination(name);
        if (target && (target->isNamedDestination() || target->isValid())) {
            destination = *target;
        } else {
            // The pinned loader unwraps a /D dictionary in a name tree, but
            // only parses bare arrays in the older catalog /Dests dictionary.
            const auto* catalog = readCatalog(document);
            const auto* legacy = catalog ? document.getDictionaryFromObject(catalog->get("Dests")) : nullptr;
            const auto* entry = legacy ? document.getDictionaryFromObject(legacy->get(name)) : nullptr;
            if (!entry) return -1;
            destination = pdf::PDFDestination::parse(&document.getStorage(), entry->get("D"));
        }
    }
    if (!destination.isValid() || destination.isNamedDestination()) return -1;
    const auto ref = destination.getPageReference();
    int page = -1;
    if (pages) {
        const auto found = pages->find(ref);
        if (found != pages->end()) page = found->second;
    } else {
        const auto* catalog = document.getCatalog();
        const auto index = catalog->getPageIndexFromPageReference(ref);
        if (index < catalog->getPageCount()) page = int(index);
    }
    if (page < 0) return -1;
    using Type = pdf::DestinationType;
    using Kind = OutlineDestination::Kind;
    OutlineDestination target;
    switch (destination.getDestinationType()) {
    case Type::XYZ:
        target.left = finiteNumber(destination.getLeft());
        target.top = finiteNumber(destination.getTop());
        target.zoom = finiteNumber(destination.getZoom());
        target.viewport = readViewport(document, item, destination);
        break;
    case Type::Fit: target.kind = Kind::Fit; break;
    case Type::FitB: target.kind = Kind::FitB; break;
    case Type::FitH: case Type::FitBH:
        target.kind = destination.getDestinationType() == Type::FitH ? Kind::FitH : Kind::FitBH;
        target.top = finiteNumber(destination.getTop());
        break;
    case Type::FitV: case Type::FitBV:
        target.kind = destination.getDestinationType() == Type::FitV ? Kind::FitV : Kind::FitBV;
        target.left = finiteNumber(destination.getLeft());
        break;
    case Type::FitR:
        target.kind = Kind::FitR;
        target.left = finiteNumber(destination.getLeft());
        target.top = finiteNumber(destination.getTop());
        target.right = finiteNumber(destination.getRight());
        target.bottom = finiteNumber(destination.getBottom());
        break;
    default: return -1;
    }
    position = target;
    return page;
}

OutlineTargetKind classifyTarget(const pdf::PDFDocument& document, const Dictionary& item,
                                 const std::optional<OutlineDestination>& position)
{
    // /A may be an external action, a local GoTo, or an action chain.
    // Never run an action or modify the shared dictionary while inspecting it.
    if (!item.get("A").isNull()) return OutlineTargetKind::Action;
    const auto& dest = document.getObject(item.get("Dest"));
    if (dest.isName() || dest.isString()) return OutlineTargetKind::Named;
    if (!position) {
        return item.get("Dest").isNull() && item.get("ProperNotesView").isNull()
            ? OutlineTargetKind::Unset : OutlineTargetKind::Unknown;
    }
    if (position->kind == OutlineDestination::Kind::Fit && dest.isArray() &&
        dest.getArray()->getCount() == 2 && item.get("ProperNotesView").isNull())
        return OutlineTargetKind::WholePage;
    return OutlineTargetKind::View;
}

Object wholePageDestination(const pdf::PDFDocument& document, int page)
{
    const auto* catalog = document.getCatalog();
    if (page < 0 || size_t(page) >= catalog->getPageCount()) outlineError();
    pdf::PDFArrayBuilder destination;
    destination.appendItem(Object::createReference(catalog->getPage(size_t(page))->getPageReference()));
    destination.appendItem(Object::createName(QByteArray("Fit")));
    return Object::createArray(std::move(destination));
}

struct ExistingEntry {
    Reference reference;
    Object data;
    QString title;
    int page;
    std::optional<OutlineDestination> destination;
};

struct ParsedOutline {
    Object root;
    OutlineTree tree;
    std::map<quint64, ExistingEntry> entries;
    bool editable = true;
};

OutlineTree parseSiblings(const pdf::PDFDocument& document, const PageIndices& pages,
                         ParsedOutline& parsed, const Dictionary& parent, const Object& parentRef, int depth)
{
    OutlineTree result;
    Object previous;
    Object current = parent.get("First");
    if (!current.isNull() && depth > MaxDepth) outlineError();
    while (!current.isNull()) {
        if (!current.isReference() || parsed.entries.size() >= size_t(MaxEntries)) outlineError();
        const auto reference = current.getReference();
        if (reference.objectNumber <= 0 || current == parsed.root) outlineError();
        const quint64 id = quint64(reference.objectNumber);
        const Object& value = document.getObject(current);
        if (!value.isDictionary()) outlineError();
        const auto& dictionary = *value.getDictionary();
        const auto& titleObject = document.getObject(dictionary.get("Title"));
        const QString title = titleObject.isString() ? pdf::PDFEncoding::convertTextString(titleObject.getString()) : QString();
        std::optional<OutlineDestination> position;
        const int page = targetPage(document, &pages, dictionary, position);
        if (!parsed.entries.emplace(id, ExistingEntry{reference, value, title, page, position}).second) outlineError();
        if (dictionary.get("Prev") != previous || (parentRef.isReference() && dictionary.get("Parent") != parentRef))
            parsed.editable = false;
        result.append({id, title, page, parseSiblings(document, pages, parsed, dictionary, current, depth + 1),
                       position, classifyTarget(document, dictionary, position)});
        previous = current;
        current = dictionary.get("Next");
    }
    if (parent.get("Last") != previous) parsed.editable = false;
    return result;
}

ParsedOutline parseOutline(const pdf::PDFDocument& document)
{
    const auto* catalog = readCatalog(document);
    if (!catalog) outlineError();
    ParsedOutline parsed;
    parsed.root = catalog->get("Outlines");
    if (parsed.root.isNull()) return parsed;
    const auto* root = document.getDictionaryFromObject(parsed.root);
    if (!root) outlineError();
    // The outline root must be indirect when there are children pointing to it.
    if (!parsed.root.isReference()) parsed.editable = false;
    PageIndices pages;
    const auto* pdfCatalog = document.getCatalog();
    for (size_t page = 0; page < pdfCatalog->getPageCount(); ++page)
        pages.emplace(pdfCatalog->getPage(page)->getPageReference(), int(page));
    parsed.tree = parseSiblings(document, pages, parsed, *root, parsed.root, 1);
    return parsed;
}

void validateTree(const OutlineTree& tree, const ParsedOutline& source, int pageCount,
                  std::set<quint64>& used, qsizetype& count, int depth)
{
    if (!tree.isEmpty() && depth > MaxDepth) outlineError();
    for (const auto& item : tree) {
        if (++count > MaxEntries) outlineError();
        const auto old = source.entries.find(item.id);
        if (item.id == 0) {
            if (item.page < 0 || item.page >= pageCount) outlineError();
            if (item.destination) {
                const auto& target = *item.destination;
                if (target.kind != OutlineDestination::Kind::XYZ || !target.left || !target.top || !target.zoom || !target.viewport ||
                    !std::isfinite(*target.left) || !std::isfinite(*target.top) ||
                    !std::isfinite(*target.zoom) || *target.zoom <= 0 || *target.zoom > 4) outlineError();
                const auto& view = *target.viewport;
                if (view.layout < 0 || view.layout > 3 || view.zoomMode < 0 || view.zoomMode > 3 ||
                    !std::isfinite(view.zoom) || view.zoom < 0.000001 || view.zoom > 4 ||
                    !std::isfinite(view.anchor.x()) || !std::isfinite(view.anchor.y()) ||
                    view.anchor.x() < 0 || view.anchor.x() > 1 || view.anchor.y() < 0 || view.anchor.y() > 1)
                    outlineError();
            }
        } else if (old == source.entries.end() || old->second.page != item.page ||
                   old->second.destination != item.destination || !used.insert(item.id).second) {
            outlineError();
        }
        if (old == source.entries.end() || old->second.title != item.title) {
            if (item.title.isEmpty() || item.title != item.title.trimmed() || item.title.size() > MaxOutlineTitleLength)
                outlineError();
            for (const QChar c : item.title) {
                if (c.category() == QChar::Other_Control || c.category() == QChar::Separator_Line ||
                    c.category() == QChar::Separator_Paragraph) outlineError();
            }
        }
        validateTree(item.children, source, pageCount, used, count, depth + 1);
    }
}

struct Siblings {
    Reference first;
    Reference last;
    int visible = 0;
};

void putChildren(DictBuilder& parent, const Siblings& children, bool expanded)
{
    parent.removeEntry("First");
    parent.removeEntry("Last");
    parent.removeEntry("Count");
    if (children.visible == 0) return;
    put(parent, "First", Object::createReference(children.first));
    put(parent, "Last", Object::createReference(children.last));
    put(parent, "Count", Object::createInteger(expanded ? children.visible : -children.visible));
}

Siblings writeSiblings(pdf::PDFDocumentBuilder& builder, const pdf::PDFDocument& document,
                       const ParsedOutline& source, const OutlineTree& tree, Reference parent)
{
    if (tree.isEmpty()) return {};
    QVector<Reference> refs;
    refs.reserve(tree.size());
    for (const auto& item : tree) {
        refs.append(item.id == 0 ? builder.addObject(Object()) : source.entries.at(item.id).reference);
    }
    int visible = 0;
    for (qsizetype row = 0; row < tree.size(); ++row) {
        const auto& item = tree[row];
        const auto old = source.entries.find(item.id);
        DictBuilder updated;
        bool expanded = true;
        if (old != source.entries.end()) {
            const auto& data = *old->second.data.getDictionary();
            updated = DictBuilder(data);
            const auto& count = document.getObject(data.get("Count"));
            expanded = !count.isInt() || count.getInteger() >= 0;
        }
        if (old == source.entries.end() || old->second.title != item.title) {
            pdf::PDFObjectFactory text;
            text << item.title;
            put(updated, "Title", text.takeObject());
        }
        if (item.id == 0) {
            if (item.destination) {
                const auto& target = *item.destination;
                pdf::PDFArrayBuilder destination;
                destination.appendItem(Object::createReference(document.getCatalog()->getPage(size_t(item.page))->getPageReference()));
                destination.appendItem(Object::createName(QByteArray("XYZ")));
                destination.appendItem(Object::createReal(*target.left));
                destination.appendItem(Object::createReal(*target.top));
                destination.appendItem(Object::createReal(*target.zoom));
                const Object xyz = Object::createArray(std::move(destination));
                put(updated, "Dest", xyz);
                const auto& view = *target.viewport;
                DictBuilder metadata;
                put(metadata, "Version", Object::createInteger(1));
                put(metadata, "Target", xyz);
                put(metadata, "Layout", Object::createInteger(view.layout));
                put(metadata, "ZoomMode", Object::createInteger(view.zoomMode));
                put(metadata, "Scale", Object::createInteger(std::llround(view.zoom * CoordinateScale)));
                put(metadata, "AnchorX", Object::createInteger(std::llround(view.anchor.x() * CoordinateScale)));
                put(metadata, "AnchorY", Object::createInteger(std::llround(view.anchor.y() * CoordinateScale)));
                put(updated, "ProperNotesView", Object::createDictionary(std::move(metadata)));
            } else {
                put(updated, "Dest", wholePageDestination(document, item.page));
            }
        }
        put(updated, "Parent", Object::createReference(parent));
        updated.removeEntry("Prev");
        updated.removeEntry("Next");
        if (row > 0) put(updated, "Prev", Object::createReference(refs[row - 1]));
        if (row + 1 < refs.size()) put(updated, "Next", Object::createReference(refs[row + 1]));
        const auto children = writeSiblings(builder, document, source, item.children, refs[row]);
        putChildren(updated, children, expanded);
        builder.setObject(refs[row], Object::createDictionary(std::move(updated)));
        visible += 1 + (expanded ? children.visible : 0);
    }
    return {refs.front(), refs.back(), visible};
}

pdf::PDFDocument writeOutline(const pdf::PDFDocument& document, const ParsedOutline& source, const OutlineTree& tree)
{
    if (!source.editable) outlineError();
    std::set<quint64> used;
    qsizetype count = 0;
    validateTree(tree, source, int(document.getCatalog()->getPageCount()), used, count, 1);
    if (tree == source.tree) return document;

    pdf::PDFDocumentBuilder builder(&document);
    const auto reference = source.root.isNull() ? builder.addObject(Object()) : source.root.getReference();
    DictBuilder root;
    if (!source.root.isNull()) root = DictBuilder(*document.getDictionaryFromObject(source.root));
    else put(root, "Type", Object::createName(QByteArray("Outlines")));
    putChildren(root, writeSiblings(builder, document, source, tree, reference), true);
    builder.setObject(reference, Object::createDictionary(std::move(root)));
    if (source.root.isNull()) {
        DictBuilder catalog(*readCatalog(document));
        put(catalog, "Outlines", Object::createReference(reference));
        builder.setObject(builder.getCatalogReference(), Object::createDictionary(std::move(catalog)));
    }
    auto candidate = builder.build();
    const auto roundtrip = parseOutline(candidate);
    if (!roundtrip.editable || !equivalentOutline(tree, roundtrip.tree)) outlineError();
    return candidate;
}

OutlineTree withoutPage(const OutlineTree& tree, int page)
{
    OutlineTree result;
    for (const auto& entry : tree) {
        auto children = withoutPage(entry.children, page);
        if (entry.page == page) result.append(children);
        else result.append({entry.id, entry.title, entry.page, std::move(children), entry.destination, entry.targetKind});
    }
    return result;
}

OutlineEntry* findEntry(OutlineTree& tree, quint64 id)
{
    for (auto& entry : tree) {
        if (entry.id == id) return &entry;
        if (auto* nested = findEntry(entry.children, id)) return nested;
    }
    return nullptr;
}

} // namespace

int readLocalPdfDestination(const pdf::PDFDocument& document, const pdf::PDFDictionary& item,
                            std::optional<OutlineDestination>& position)
{
    return targetPage(document, nullptr, item, position);
}

OutlineTree readPdfOutline(const pdf::PDFDocument& document, bool* editable)
{
    if (editable) *editable = false;
    try {
        auto parsed = parseOutline(document);
        if (editable) *editable = parsed.editable;
        return std::move(parsed.tree);
    } catch (const std::runtime_error&) {
        return {};
    }
}

pdf::PDFDocument replacePdfOutline(const pdf::PDFDocument& document, const OutlineTree& tree)
{
    return writeOutline(document, parseOutline(document), tree);
}

pdf::PDFDocument retargetPdfOutlineEntry(const pdf::PDFDocument& document, const OutlineEntry& expected, int page)
{
    auto source = parseOutline(document);
    if (!source.editable || !expected.id) outlineError();
    auto* entry = findEntry(source.tree, expected.id);
    if (!entry || *entry != expected) outlineError();
    const auto& old = source.entries.at(expected.id);

    // Keep the original indirect reference, raw title, styling, siblings and
    // children. Detach only this item from a named destination or shared action.
    DictBuilder updated(*old.data.getDictionary());
    updated.removeEntry("A");
    updated.removeEntry("ProperNotesView");
    put(updated, "Dest", wholePageDestination(document, page));
    pdf::PDFDocumentBuilder builder(&document);
    builder.setObject(old.reference, Object::createDictionary(std::move(updated)));
    auto candidate = builder.build();

    // The in-memory builder does not compact object numbers. Verify the entire
    // tree including IDs here, before the edit can enter the undo history.
    entry->page = page;
    entry->destination = OutlineDestination{};
    entry->destination->kind = OutlineDestination::Kind::Fit;
    entry->targetKind = OutlineTargetKind::WholePage;
    const auto checked = parseOutline(candidate);
    if (!checked.editable || source.tree != checked.tree) outlineError();
    return candidate;
}

pdf::PDFDocument removePdfOutlineDestinations(const pdf::PDFDocument& document, int page)
{
    const auto parsed = parseOutline(document);
    auto retained = withoutPage(parsed.tree, page);
    if (retained == parsed.tree) return document;
    return writeOutline(document, parsed, retained);
}

} // namespace propernotes
