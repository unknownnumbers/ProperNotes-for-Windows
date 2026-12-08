// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "OutlineData.h"

namespace pdf { class PDFDocument; }

namespace propernotes {

OutlineTree readPdfOutline(const pdf::PDFDocument& document, bool* editable = nullptr);
pdf::PDFDocument replacePdfOutline(const pdf::PDFDocument& document, const OutlineTree& tree);
pdf::PDFDocument removePdfOutlineDestinations(const pdf::PDFDocument& document, int page);

} // namespace propernotes
