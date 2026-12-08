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

int targetPage(const pdf::PDFDocument& document, const PageIndices& pages, const Dictionary& item)
{
    auto destination = pdf::PDFDestination::parse(&document.getStorage(), localDestination(document, item));
    // Named destinations can refer to a name tree or the legacy /Dests
    // dictionary. PDF4QT resolves both into the same catalog lookup.
    for (int hop = 0; destination.isNamedDestination() && hop < 16; ++hop) {
        const auto* target = document.getCatalog()->getNamedDestination(destination.getName());
        if (!target) return -1;
        destination = *target;
    }
    if (!destination.isValid() || destination.isNamedDestination()) return -1;
    const auto found = pages.find(destination.getPageReference());
    return found == pages.end() ? -1 : found->second;
}

struct ExistingEntry {
    Reference reference;
    Object data;
    QString title;
    int page;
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
        const int page = targetPage(document, pages, dictionary);
        if (!parsed.entries.emplace(id, ExistingEntry{reference, value, title, page}).second) outlineError();
        if (dictionary.get("Prev") != previous || (parentRef.isReference() && dictionary.get("Parent") != parentRef))
            parsed.editable = false;
        result.append({id, title, page, parseSiblings(document, pages, parsed, dictionary, current, depth + 1)});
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
        } else if (old == source.entries.end() || old->second.page != item.page || !used.insert(item.id).second) {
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
            pdf::PDFArrayBuilder destination;
            destination.appendItem(Object::createReference(document.getCatalog()->getPage(size_t(item.page))->getPageReference()));
            destination.appendItem(Object::createName(QByteArray("Fit")));
            put(updated, "Dest", Object::createArray(std::move(destination)));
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
        else result.append({entry.id, entry.title, entry.page, std::move(children)});
    }
    return result;
}

} // namespace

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

pdf::PDFDocument removePdfOutlineDestinations(const pdf::PDFDocument& document, int page)
{
    const auto parsed = parseOutline(document);
    auto retained = withoutPage(parsed.tree, page);
    if (retained == parsed.tree) return document;
    return writeOutline(document, parsed, retained);
}

} // namespace propernotes
