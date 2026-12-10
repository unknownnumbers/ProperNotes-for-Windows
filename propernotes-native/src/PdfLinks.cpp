// SPDX-License-Identifier: GPL-3.0-only
#include "PdfLinks.h"
#include "PdfOutline.h"

#include <pdfannotation.h>
#include <pdfcatalog.h>
#include <pdfdocument.h>
#include <pdfmeshqualitysettings.h>
#include <pdfoptionalcontent.h>
#include <pdfpage.h>
#include <pdfpagecontentprocessor.h>

#include <QUrl>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace propernotes {
namespace {
QPainterPath activationQuads(const pdf::PDFDocument& document, const pdf::PDFObject& value, const QRectF& rect)
{
    const auto& object = document.getObject(value);
    if (!object.isArray()) return {};
    const auto* array = object.getArray();
    if (array->getCount() % 8 != 0) return {};
    pdf::PDFDocumentDataLoaderDecorator loader(&document);
    QPainterPath result;
    result.setFillRule(Qt::WindingFill);
    for (size_t i = 0; i < array->getCount(); i += 8) {
        std::array<QPointF, 4> points;
        QPointF center;
        for (size_t j = 0; j < points.size(); ++j) {
            const auto invalid = std::numeric_limits<qreal>::quiet_NaN();
            auto& point = points[j];
            point = {loader.readNumber(array->getItem(i + 2*j), invalid),
                     loader.readNumber(array->getItem(i + 2*j + 1), invalid)};
            if (!std::isfinite(point.x()) || !std::isfinite(point.y()) || !rect.contains(point)) return {};
            center += point / 4;
        }
        // PDF writers use both perimeter and text-markup (Z) corner orders.
        std::sort(points.begin(), points.end(), [center](const auto& a, const auto& b) {
            return std::atan2(a.y()-center.y(), a.x()-center.x()) < std::atan2(b.y()-center.y(), b.x()-center.x());
        });
        for (size_t j = 0; j < points.size(); ++j) {
            const auto a = points[(j+1)%4] - points[j];
            const auto b = points[(j+2)%4] - points[(j+1)%4];
            if (a.x()*b.y() - a.y()*b.x() <= 0) return {};
        }
        result.moveTo(points[0]);
        for (size_t j = 1; j < points.size(); ++j) result.lineTo(points[j]);
        result.closeSubpath();
    }
    return result;
}

QString uriTarget(const pdf::PDFDocument& document, const pdf::PDFDictionary& action)
{
    const auto& value = document.getObject(action.get("URI"));
    if (!value.isString()) return {};
    const QString raw = QString::fromUtf8(value.getString());
    const QUrl uri(raw, QUrl::StrictMode);
    if (!raw.isEmpty() && uri.isValid() && uri.isRelative()) {
        const auto base = QUrl::fromEncoded(document.getCatalog()->getBaseURI(), QUrl::StrictMode);
        if (base.isValid() && !base.isRelative()) return base.resolved(uri).toString(QUrl::FullyEncoded);
    }
    return raw;
}
} // namespace

bool isValidWebLink(const QString& address)
{
    for (const auto character : address) {
        if (character.isSpace() || character.category() == QChar::Other_Control || character == QLatin1Char('\\')) return false;
    }
    const QUrl url(address, QUrl::StrictMode);
    return url.isValid() && !url.host().isEmpty() && url.userInfo().isEmpty() &&
           (url.scheme() == QStringLiteral("https") || url.scheme() == QStringLiteral("http"));
}

bool PdfLink::contains(QPointF point) const
{
    return bounds.contains(point) && (quads.isEmpty() || quads.contains(point));
}

QString PdfLink::visibleText(const PdfTextPage& textPage) const
{
    if (!textPage.error.isEmpty()) return {};
    QString result;
    int previous = -1;
    for (int i = 0; i < textPage.glyphs.size(); ++i) {
        const auto& glyph = textPage.glyphs[i];
        const auto& quad = glyph.quad;
        if (!contains((quad.topLeft + quad.topRight + quad.bottomLeft + quad.bottomRight) / 4)) continue;
        if (previous >= 0) {
            const auto& last = textPage.glyphs[previous];
            const int end = last.offset + last.length;
            if (previous + 1 == i) result += QStringView(textPage.text).mid(end, glyph.offset - end);
            else result += last.line == glyph.line ? QLatin1Char(' ') : QLatin1Char('\n');
        }
        result += QStringView(textPage.text).mid(glyph.offset, glyph.length);
        previous = i;
    }
    return result;
}

std::optional<PdfLink> readPdfLinkAt(const pdf::PDFDocument& document, int index, const QPointF& point)
{
    const auto* page = document.getCatalog()->getPage(size_t(index));
    if (!page->getCropBox().contains(point)) return {};
    const auto& annotations = page->getAnnotations();
    pdf::PDFDocumentDataLoaderDecorator loader(&document);
    // The last annotation in page order is painted on top.
    for (auto it = annotations.crbegin(); it != annotations.crend(); ++it) {
        const auto* annotation = document.getDictionaryFromObject(pdf::PDFObject::createReference(*it));
        if (!annotation || loader.readNameFromDictionary(annotation, "Subtype") != "Link") continue;
        const auto flags = loader.readInteger(annotation->get("F"), 0);
        if (flags & (int(pdf::PDFAnnotation::Hidden) | int(pdf::PDFAnnotation::NoView))) continue;
        PdfLink link;
        link.bounds = loader.readRectangle(annotation->get("Rect"), {});
        if (!link.bounds.contains(point)) continue;
        link.quads = activationQuads(document, annotation->get("QuadPoints"), link.bounds);
        if (!link.contains(point)) continue;
        const auto& oc = annotation->get("OC");
        if (oc.isReference()) {
            const pdf::PDFOptionalContentActivity optional(&document, pdf::OCUsage::View, nullptr);
            const pdf::PDFMeshQualitySettings mesh;
            // Query the same OCG/OCMD visibility used by the page renderer.
            // No content processing, fonts or raster surface are needed.
            pdf::PDFPageContentProcessor processor(page, &document, nullptr, nullptr, nullptr, &optional, {}, mesh);
            if (processor.isContentSuppressedByOC(oc.getReference())) continue;
        }
        link.objectNumber = it->objectNumber;
        link.generation = it->generation;
        link.sourcePage = index;
        const auto* action = document.getDictionaryFromObject(annotation->get("A"));
        if (action && loader.readNameFromDictionary(action, "S") == "URI") link.uri = uriTarget(document, *action);
        else link.page = readLocalPdfDestination(document, *annotation, link.destination);
        const int lockFlags = int(pdf::PDFAnnotation::ReadOnly) | int(pdf::PDFAnnotation::Locked) |
                              int(pdf::PDFAnnotation::LockedContents);
        link.editable = document.getObjectByReference(*it).isDictionary() && !(flags & lockFlags) &&
                        annotation->get("AA").isNull() && (!action || action->get("Next").isNull());
        return link;
    }
    return {};
}

} // namespace propernotes
