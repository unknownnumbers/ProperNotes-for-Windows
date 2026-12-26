// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "OutlineData.h"

namespace pdf { class PDFDocument; class PDFDictionary; }

namespace propernotes {

OutlineTree readPdfOutline(const pdf::PDFDocument& document, bool* editable = nullptr);
int readLocalPdfDestination(const pdf::PDFDocument& document, const pdf::PDFDictionary& item,
                            std::optional<OutlineDestination>& position);
pdf::PDFDocument replacePdfOutline(const pdf::PDFDocument& document, const OutlineTree& tree);
pdf::PDFDocument retargetPdfOutlineEntry(const pdf::PDFDocument& document, const OutlineEntry& expected, int page);
pdf::PDFDocument removePdfOutlineDestinations(const pdf::PDFDocument& document, int page);

} // namespace propernotes
