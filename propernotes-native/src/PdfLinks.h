// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "OutlineData.h"
#include "PdfTextLayer.h"
#include <QPainterPath>
#include <QUuid>

namespace pdf { class PDFDocument; }

namespace propernotes {

bool isValidWebLink(const QString& address);

struct PdfLink {
    QString uri;
    int page = -1;
    std::optional<OutlineDestination> destination;
    bool editable = false;
    QString visibleText(const PdfTextPage& textPage) const;

private:
    friend class PdfDocument;
    friend std::optional<PdfLink> readPdfLinkAt(const pdf::PDFDocument&, int, const QPointF&);
    QRectF bounds;
    QPainterPath quads;
    qint64 objectNumber = 0, generation = 0;
    int sourcePage = -1;
    QUuid documentId, structureRevision;
    QByteArray fileDigest;
    bool contains(QPointF point) const;
};

std::optional<PdfLink> readPdfLinkAt(const pdf::PDFDocument& document, int page, const QPointF& point);

} // namespace propernotes
