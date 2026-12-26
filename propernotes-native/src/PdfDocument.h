// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "InkData.h"
#include "OutlineData.h"
#include "PaperStyles.h"
#include "PdfTextLayer.h"
#include "PdfLinks.h"

#include <QRectF>
#include <QByteArray>
#include <QSizeF>
#include <memory>
#include <functional>
#include <atomic>

namespace pdf { class PDFDocument; }

namespace propernotes {

inline constexpr int MaxPaperPagesPerOperation = 100;

// One worker thread must own and call each instance. Returned QImage and ink
// values are detached snapshots suitable for transfer to the GUI thread.
class PdfDocument final {
public:
    class StructureSnapshot;
    using StructureState = std::shared_ptr<const StructureSnapshot>;

    PdfDocument();
    ~PdfDocument();
    PdfDocument(const PdfDocument&) = delete;
    PdfDocument& operator=(const PdfDocument&) = delete;

    // Transactional: an unsuccessful open leaves the current document intact.
    bool open(const QString& path);
    // Creates an unsaved document. The caller must give its first save a path.
    bool createBlank(const QSizeF& size, int count, PaperStyle style);
    // Inserts before index, or appends at pageCount(). The page tree and
    // editable annotations move together. A failure leaves both intact.
    bool insertBlankPages(int index, const QSizeF& size, int count, PaperStyle style);
    bool deletePage(int index);
    // Paper is PDF page content beneath the original content and annotations.
    // Blank removes a paper layer previously added by ProperNotes.
    bool setPaperStyle(int page, PaperStyle style);
    PaperStyle paperStyle(int page) const;
    OutlineTree outline() const;
    bool outlineEditable() const;
    bool setOutline(const OutlineTree& tree);
    bool setOutlineTarget(const OutlineEntry& expected, int page, const QUuid& expectedRevision);
    std::optional<PdfLink> linkAt(int pageIndex, const QPointF& pdfPoint) const;
    bool setLinkTarget(int sourcePage, const PdfLink& expected, const QString& uri, int targetPage = -1);

    // Snapshot includes PDF structure and the worker's editable annotations.
    // Replay keeps this session's current file path and conflict fingerprint.
    StructureState captureStructure() const;
    bool restoreStructure(const StructureState& state);
    qsizetype structureSnapshotBytes(const StructureState& state) const;
    QUuid structureRevision() const;

    // Empty path means the current file. Performs conflict checks and an atomic
    // commit; protected or unrecognised editing data is never overwritten.
    bool save(const QString& path = {}, const QByteArray& expectedTargetSha256 = {});
    static QByteArray fileSha256(const QString& path, QString* error = nullptr);
    // Creates a complete recovery PDF at a new path without changing the loaded
    // base, currentPath, source fingerprint, dirty flag or lastError. No source
    // file or existing destination is overwritten. Error belongs to this call.
    bool writeRecoveryCopy(const QString& path, QString* error = nullptr,
                           QByteArray* writtenSha256 = nullptr) const;
    QByteArray recoveryFingerprint() const;

    bool hasDocument() const;
    bool isReadOnly() const;
    QString readOnlyReason() const;
    QString lastError() const;
    QString currentPath() const;
    bool isModified() const;

    int pageCount() const;
    QSizeF pageSize(int pageIndex) const;
    QRectF pageRect(int pageIndex) const;
    QTransform pageToDisplayTransform(int pageIndex) const;
    RenderedPage renderPage(int pageIndex, qreal pixelsPerPoint, bool showAnnotations = true);
    PdfTextPage extractTextPage(int pageIndex, const std::atomic_bool* cancelled = nullptr) const;
    PageAnnotations annotations(int pageIndex) const;
    // Atomically validates this page together with all other pages. UUIDs are
    // unique across ink and text throughout the document. Marks content dirty
    // only when the complete page value changes.
    bool setAnnotations(int pageIndex, const PageAnnotations& annotations);
    // Compatibility helpers preserve the page's text boxes.
    QVector<InkStroke> strokes(int pageIndex) const;
    bool setStrokes(int pageIndex, const QVector<InkStroke>& strokes);

private:
    friend class BackupStore;
    pdf::PDFDocument* textSourceDocument() const;
    // Storage claims the known digest/size in its journal before the payload
    // commit. Returning false from claim cancels an identical snapshot.
    bool writeRecoveryCopyClaimed(const QString& path,
        const std::function<bool(const QByteArray&, qint64)>& claim,
        QString* error, QByteArray* writtenSha256) const;
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace propernotes
