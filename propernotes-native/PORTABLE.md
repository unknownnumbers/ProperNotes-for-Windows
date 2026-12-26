# ProperNotes native preview - portable use

Original explanatory text: CC BY-SA 4.0. See COPYRIGHT.md.

## English (en)

### Reading, writing and keyboard controls in 0.3.34

- **Reading and session → Canvas navigation** chooses scrolling or zooming for the wheel, whether Ctrl reverses it, the zoom center and the middle-button drag action. Shift+wheel pans horizontally. In the canvas, hold Space and drag to pan without changing tools. A completed middle-button lasso switches to selection. Shift adds to the selection.
- **Reading** can lock the current magnification or hide annotations. Each tab keeps its own scale. Hiding also suppresses separate PDF annotation and form appearances in the reader and page previews. It pauses annotation editing and leaves the stored PDF objects intact. Content baked into the page stays visible.
- **Edit → Page note** (便笺) lets you drag a colored frame with the pen. For mouse or single-finger input, turn on following the current tool in Pen and input. Type the note, then use Ctrl+Enter or click outside to finish. Esc cancels. Select the note to edit its style. Use the favorites + button to save text and background colors, opacity, font, size, bold, italic and single-use or continuous behavior.
- **Pen and input** sets smoothing from 0 to 100. Zero preserves the input path. The default preview combines queued repaints. Immediate updates can cost more on long strokes. Neither choice changes existing ink.
- **Edit → Select all annotations on the current page** (Ctrl+A) respects the option for text review marks. Locked items stay protected. The Annotations panel can filter by lock status as well as page and type.
- Use **View** to collapse the favorites bar. Click the edge arrow to expand. **Focus reading** (F9) hides the tabs, rail, panels and favorites bar temporarily. Use the Reading menu or F9 to return. F11 controls full screen separately.
- **Settings → Shortcuts** lists 57 commands. Select an operation and an existing key or a new slot, then record one chord. Esc cancels recording. Each command accepts up to three shortcuts. Clear a conflicting assignment first. Restore one command or all defaults and apply settings to save. Shortcuts in this guide are defaults. P, H, E and V select pen, freehand highlighter, eraser and selection. Text fields and dialogs keep their own editing keys.

### Carrying settings to a new version

Keep the original names of your old and new portable folders and place them in
the same parent folder. When the new version starts with no settings file, it
inherits the older application's settings and saves a copy in its own folder.
When upgrading from versions that could carry over favorites alone, default
values can be filled from earlier customized settings. Existing settings in the
new folder take precedence. The session-restore switch can also carry over.
Backup preferences carry over with the default `Backups` location relative to
the new program folder. Existing backup files stay in their original locations.

### Outline and quick page editing

To change a bookmark's destination, right-click the entry in Outline or
select it and press Shift+F10. Choose
**Change target page** (`修改目标页...`). The field starts at the bookmark's page
when available. Enter a page number starting at 1, or use **Use current page**
to fill it in without leaving your reading position. Check the replacement
notice if shown, then choose **Apply**. Esc cancels the edit.

This sets a whole-page destination for this bookmark only. It replaces any
previous view, named destination reference or action on the selected entry.
The shared destination, title, children and order are preserved. Use Ctrl+Z
or Ctrl+Y to undo or redo. Save the PDF with Ctrl+S to keep the change.
Your optional zoom override for `/Fit` bookmarks also applies to these entries.

In Pan mode, click or tap a PDF link to see its actions. For a web link, choose
Open web page or copy its address. For an internal link, choose the destination
page. Copy displayed text reads text from the link area when available. Choose
Edit link to set an HTTP/HTTPS address or a page in this PDF, then save the PDF.
Undo and redo also apply to link edits. You can right-click a link while using
an annotation tool.

Outline, Pages and Annotations each have an icon on the left. By default the
three panels share a tab group. The top row contains the tabs on the left and
the menu, float/dock and close buttons on the right. Select a tab to switch
panels. Drag its label to move that panel, or drag the empty part of the top
row to move the whole group. To merge floating panels, release when the
destination lights up with the merge prompt. The ⋯ menu can also merge panels.
The left icons reopen panels you have closed.

You can also right-click the panel header and choose a panel by name. During
a drag, the panel preview follows the pointer at the point where you grabbed
it. Press Esc to cancel before releasing the mouse button.

Drag the divider of a docked panel, or the edge of a floating panel, to narrow
it. Settings → Appearance and Interface → Default dock width accepts 80–1200
logical pixels. In a narrow header, use ⋯ for the dock and close commands.
At the smallest width, the same menu switches between the group's open panels.

To make the Favorites toolbar more compact, unlock it with the pin. Drag a
vertical toolbar's left or right edge, or a horizontal toolbar's top or bottom
edge. For a docked toolbar, use the edge facing the document. Its tool icons,
buttons and pen-width badges resize together. Settings → Appearance and
Interface stores a width for vertical and a height for horizontal orientation,
each from 48 to 160 logical pixels. The initial size is 80.

In Outline, add a title at the place you want to revisit. Clicking the entry
restores the page position, zoom and layout. Save the PDF to keep the bookmark
when reopening it. Other PDF readers can use its standard XYZ destination.
Earlier page-only bookmarks still point to their original pages.
Right-click an entry to rename or remove it. Drag above or below
an entry to change order, onto it to make a child, or onto empty space to move
it to the top level.

Under Settings → Reading and Session → Outline Bookmarks, choose what happens
when a bookmark omits zoom. The default is **Use default zoom → Fit Page**.
You can also keep the current magnification, use a fixed percentage (25–400%),
or fit the width or height. A bookmark with a saved ProperNotes view restores
that view. When upgrading from 0.3.28, the old factory combination (Keep Current
with the stored percentage at 100% and percentage mode selected) changes to
Fit Page, including if you selected that exact combination yourself. Other
stored combinations and the separate Fit Page compatibility checkbox carry over.

Some older ProperNotes bookmarks contain the standard PDF Fit Page instruction
(`/Fit`). By default they fit the destination page. To use your chosen rule
for these bookmarks, enable the option to include Fit Page bookmarks. The
option applies to plain `/Fit` bookmarks from other PDF editors as well.

Right-click a page thumbnail to insert before or after it, change its paper
style, or delete it. Widen the Pages panel to enlarge its thumbnails. Each
thumbnail has a small numeric label. In the panel and the full-screen overview,
scroll below the last thumbnail to reach the add-page button.
Quick insert uses the default paper style from Settings → Reading and Session
and copies the adjacent page size when supported. Outline and page edits use
Ctrl+Z and Ctrl+Y alongside annotations. Save to write the changes into the PDF.

In the favorites bar, right-click Select/Move or click its ellipsis to choose
Rectangle or Lasso. You can also switch under Edit → Annotation Selection.
Drag a freehand loop to select annotations that are inside it or touch it.
Open the favorites bar's plus menu to use Lasso directly or pin it as a
separate favorite.

### Blank PDFs and paper styles

Choose File → New Blank PDF (Ctrl+N), select the size, orientation, number of
pages and style, and save it under a new file name. Page → Insert Blank Pages
adds pages after the current page. Choose Page → Set Paper Style to change the
current page. The six choices are blank, ruled, ruled with a red margin,
vertical lines, graph grid and dots. Choose Blank to clear a paper style added
by ProperNotes. Save the PDF to retain page changes and annotations.

### Corner controls

Right-click Undo or Redo in the lower left to see edit operations for the
current tab. Right-click Back or Forward in the upper left to see where each
step would take you. Each menu lists the next step first. Click row 3 in the
Undo or Redo list to apply the three most recent steps in that direction.
Click a view-history entry to jump straight to its saved position. In
Settings → Reading and Session → History, choose separate per-document limits
from 0 to 1,000. The defaults are 100 edit operations and 50 view destinations.
Applying a lower limit discards excess entries in every open tab. Setting a
limit to 0 clears and disables that history.

Open Settings → Appearance and interface to adjust the hide delay from 0
to 30 seconds in 0.1 second increments. Clear the uniform delay option to set
individual delays for upper-left view history, lower-left undo and redo, and
lower-right zoom and view controls. At 0 seconds the controls hide when idle
and can still be opened from the arrow. The default is 0.5 seconds.

### 0.3.18 editing selected annotations

Switch to Select and choose an annotation. The controls beside the selection
open its appearance properties and let you lock or unlock it. The annotation
list marks locked items. Copying a locked annotation creates an editable copy
when pasted, and cutting a selection keeps locked objects in place. Drag the
scale or rotation handle for text boxes, ink and shapes with the pen or with
mouse/touch following the selected tool. Scaling a text box also scales its
font. The text box remains editable after rotation. Enable
inclusion of text review marks in Select to edit their color or opacity at the
original text position. Save the PDF to retain these changes.

### 0.3.17 fit vertically at the chosen horizontal position

For a vertical palette, corner avoidance keeps its horizontal position and edge anchor. It
shortens the height and adjusts the top only as needed to fit around the actual
corner controls at that position. The favorite area scrolls; icons and touch
targets are not scaled down. Unlock the palette to move it horizontally with the
handle or keyboard. Window reflow retains the saved anchor, vertical ratio and
desired height; automatically hidden corner groups still reserve their space.
If the same horizontal position cannot fit the fixed controls and at least 44
logical pixels of favorites, the floating palette temporarily hides and returns
when room is available. Its visibility choice stays saved, and the sidebar pin
and settings remain accessible. Cloud compilation and packaging are pending at
source preparation time. No installation, application launch or test is performed
on the recipient's PC; actual fit and input still require acceptance.

In Settings, choose vertical (default) or horizontal orientation. Each keeps its
own placement and length. The horizontal palette has a fixed height of 80 logical
pixels and a variable width, anchored by the nearer top/bottom gap and a ratio of
horizontal travel. Its corner avoidance keeps that vertical position and only
adjusts its horizontal range and length. Favorites scroll horizontally. Unlock
and drag the transparent left or right edge to resize, or use the movement handle
to dock at the top or bottom reading edge. Vertical palettes dock left/right.
Settings v13 migrates old configurations to vertical; switching orientation does
not scale icons or touch targets. These source changes are awaiting cloud
compilation and user acceptance.

### 0.3.16 keep corner controls clear

Historical behavior: automatic horizontal avoidance in this revision is
superseded by 0.3.17's vertical fitting at the chosen horizontal position.

The floating palette leaves a small gap around the actual bounds of the
upper-right page capsule, lower-left view-history and undo/redo group, and
lower-right zoom/view group. The lower groups reserve their space even while
automatically hidden, so revealing them does not occupy the palette's space.
Window, font and page-count changes refresh the available placement. Passive
avoidance does not replace the saved edge anchor, vertical ratio or desired
palette height. Pinning still prevents user movement; automatic layout can
adjust the displayed position. Cloud compilation and packaging are pending at
source preparation time. No installation, application launch or test is performed
on the recipient's PC. Actual spacing and small-window input require acceptance.

The palette keeps its fixed controls and at least 44 logical pixels for favorite
tools. If an extremely small reading area has no safe usable slot 80 logical pixels wide,
the floating palette temporarily hides and returns when space is available.
Its visibility choice, anchor, ratio and desired height stay saved; the sidebar
pin and settings remain accessible.

### 0.3.15 relative floating-palette placement

Unlock the floating palette and move it with its bottom handle. On release, the
app remembers the nearer left or right reading edge and the logical-pixel gap.
Its vertical placement is saved as a ratio of the available space between the
top margin and reserved bottom controls. Resizing the window follows this anchor
and ratio, even while pinned. A smaller viewport temporarily constrains the
displayed size and position; expanding restores the saved placement. Docking
retains its separate saved floating placement. Settings v12 migrates old pixel
coordinates when the reading viewport is available. Cloud compilation and
packaging are pending at source preparation time. No installation, application
launch or test is performed on the recipient's PC. Actual dragging, docking and
resize behavior require user acceptance.

### 0.3.14 page-field display correction

The upper-right page field uses integer-validated text input with an explicit
digit width and centered text. Its page count and overview button share an opaque
theme-aware group. This avoids the internal edit-area collapse of a styled
NoButtons spin box in the pinned Qt version. An active input draft is kept during
display refreshes and handled separately when submitted. Cloud compilation and
packaging are pending at source preparation time. No installation, application
launch or test is performed on the recipient's PC. Display scaling and actual
input behavior still require user acceptance.

### 0.3.13 resize from the palette edges

Unlock the floating palette with the left-rail pin button, then drag its top or
bottom edge directly to adjust the height. The large resize-icon rows have been
removed. Keep using the bottom movement handle to move or dock the palette.
Locking disables edge resizing, and a docked palette keeps its full side-strip
height. Existing PDF behavior is retained. Cloud compilation and packaging are
pending at source preparation time. No installation, application launch or test
is performed on the recipient's PC.

### 0.3.12 icons, docking and pen settings

The sidebar, favorite tools and bottom controls use consistently scaled vector
glyphs, with point-size badges positioned separately. High-DPI icon rendering
and spacing are corrected without changing the existing tool commands or saved
document format. Cloud compilation and packaging are pending at source
preparation time. The package is not installed, started or tested on the
recipient's PC. Follow its build provenance for the actual compilation result.

Unlock the palette using the left-rail toolbar-and-pin button. Drag its bottom
move handle toward the left or right reading edge and release when the docking
preview appears. The dock occupies layout space. Drag the unlocked handle away
from the edge to float again; its former floating size is retained. Pinning hides
the move/resize handles in either mode. The follow-tool switch uses a mouse icon;
Pan remains a hand. Settings > Pen and input explains the default pressure curve,
while a saved pen's pressure is edited from that preset's options. The Windows
settings button launches the system Pen & Windows Ink page only on user click.

### 0.3.11 compact native layout

Use the narrow left rail for page/annotation navigation, the mouse-and-touch
follow-tool switch, palette locking, full screen and the application settings gear.
The floating palette keeps Pan and Select above the scrollable favorite tools.
Use a wheel or one finger to scroll its middle area. Its bottom + stays visible
and opens shared tool properties, with Add to Toolbar for a saved preset and Use
for immediate activation. Select a preset and open its options to change it.

Unlock the palette from the left rail to show the movement handle below + and
the height handles at its edges. Drag the movement handle to reposition it or an
edge to make it taller or shorter. Locking hides these handles. The app remembers
the palette geometry and lock state. Fixed top and bottom controls remain available
when favorites overflow. Tool icons use the preset color and show applicable pt values.

View Back/Forward and Undo/Redo appear near the lower-left corner. Zoom and
Fit Width/Page/Height appear near the lower-right corner. Reveal a hidden group
from its corner. Related operations show their controls. Hover, keyboard focus,
touch interaction and open menus keep them visible. The idle hide delay defaults
to 3 seconds and can be set from 1 to 30 seconds in the categorized Settings window.

This revision is awaiting cloud compilation and portable assembly at source
preparation time. Build provenance records the actual result. Packaging does not
install, start or test the app on the recipient's PC. Older instructions below
also document earlier versions and their previous toolbar placements.

The **Annotations** panel lists this
program's editable objects, with current-page or whole-document scope and a kind
filter. Click an entry to navigate to it. Review marks are selected only when
**Include text review marks** is on. Find that setting in the Select/Move or
Eraser toolbar, or in Settings. The choice is saved.

Choose Line, Arrow, Rectangle or Ellipse from **Shapes** (形状). Drag to preview
and release to draw. Hold Shift to constrain lines and arrows to 45° increments,
or rectangles and ellipses to squares and circles. Save the current shape as a
favorite with its outline, fill and continuous or single-use setting. Use the
whole-object eraser to remove a shape by touching its outline or visible fill.

In **Select / Move** (框选 / 移动), select one or more strokes or shapes. Drag a
corner to scale the selection and its stroke widths together.
Drag the rotation handle to rotate about the selection center. Hold Shift to snap
to 15° increments. Use the pen, or enable **Mouse & Touch Follow Tool** to drag
these handles with a mouse or one finger.

Select ink, shapes, text boxes or a group of them. Use **Cut** or **Copy** beside the selection and
**Paste Annotations** (粘贴批注) in the toolbar, or use Ctrl+X, Ctrl+C and Ctrl+V.
Paste into another page of the same open PDF to keep the selected annotations
editable. Paste selects the new objects near the center of the visible page.
Each completed transform, cut or paste can be undone.

In Settings, **Include text review marks in Select and Erase** is on by default.
It covers editable highlights, underlines, squiggly lines and strikeouts, which
stay attached to their text. In mixed selections, drag the dashed frame to move
ink, shapes and text boxes. Dotted outlines show the attached marks. Delete removes the
entire selection. For cut or copy, select movable annotations without review marks.
The eraser removes a whole review mark when enabled. Partial erase
preserves shapes and text boxes. Freehand highlighter strokes follow the same eraser rules
as pen strokes.

The floating favorites bar has a pin button. Pin it where you want it, and unlock
it before dragging it again. The position and pin state are restored on restart.

With **Mouse & Touch Follow Tool** off, use the mouse or one finger to pan,
drag in **Select Text** for manual selection, or drag in **Select / Move** to select and
move existing annotations. Turn on the switch to draw, erase or apply a review tool
automatically on release with the mouse or one finger. Toolbar, favorites and visible
style controls remain clickable.

For an existing pen or freehand highlighter stroke, use **Select / Move**
(框选 / 移动), select one stroke and click **Style** (样式) by the selection.
Apply color, width and opacity together. Ctrl+Z undoes the style change in one
step. Save the PDF and reopen it to keep editing the stroke.

Select **Freehand Highlighter** (自由荧光笔) and draw directly on the PDF page.
Image-only scans work too. Turn on **Mouse & Touch Follow Tool** to draw with
the left mouse button or one finger. Adjust color, width and opacity in the
style row, then use **Favorite Current Tool** to save the settings as a preset.
Use Ctrl+Z or Ctrl+Y to undo or redo. Save the PDF, then reopen it in this version
to select, move or erase the highlighter strokes.

Click **Select Text** (选文字), then drag over the PDF text on one page. In 0.3.3,
the strip above the page shows the four review buttons and what happened to the selection.
Use Ctrl+C to copy or click a review button to mark the selection. The review
menu lets you choose Highlight, Underline, Squiggly or StrikeOut, change color and
opacity, and save the tool as a favorite. Activate a tool under **Text Review →
Choose Review Tool** (正文审阅 → 选用审阅工具) or from the favorites bar, then drag
across text to mark it on release. With **Keep Tool Active**
(持续使用) off, one successful mark returns to the previous persistent tool. Cancelled
and unsuccessful selections keep the tool active. Set a favorite's saved mode in its editor.
Search with Ctrl+F, Enter to start, and click a result to jump.
Search supports a case option, cancellation, and up to 1,000 matches. It reads the
existing PDF text layer. Hold Shift + wheel to pan horizontally in the document.
Ctrl + wheel zooms the document or resizes previews in the full-screen page grid.
In 0.3.4, a selection that mixes supported and unsupported glyph geometry can
mark the supported text. The strip reports how many glyphs were skipped. Copy
uses the full selected text. An oversized mark is refused as a whole.
Close the favorites bar with its × button and reopen it from View. A floating
favorites bar hides when the main window is minimized or closes.

The `0.3.1-native-preview.1` source integrates the workspace features below. See each
artifact's provenance for compilation status; application startup, tests and runtime
acceptance have not been performed. Open adds a horizontal tab or activates the same registered
path, up to 32 tabs. Each tab keeps its own unsaved content and editing/view history.
Closing or exiting checks unsaved tabs individually; cancelling or failing a save keeps
them open. Save As protects other tabs' paths, including unloaded restoration placeholders.
Loaded background documents retain their own backup revisions and schedules.

Recent files (100 visible entries) support reopen/activate, individual removal and clear.
Clearing does not delete PDFs, backups or the separate reading/session registry (256
records). Workspace metadata is limited to 4MiB and writes are coalesced for approximately
650ms. Startup restoration defaults on: ordered lazy placeholders preserve the active tab
and reading state, and a failed file remains retryable. Reopening reads the current disk
file; unsaved ink, PDF content and undo stacks are not restored from session metadata.
An earlier unsaved-state marker directs you to backups.

The small-icon favorites bar snapshots Pen, Eraser, Pan, Select/Move and Text Box
styles. Create/edit/duplicate/delete or drag-reorder presets, collapse the bar, dock it
left/right or float it, up to the project's 128-preset limit. Editing a preset does not modify tool defaults or selected PDF
objects; selecting the preset applies it to subsequent operations. Multiple bars and
presets for additional tools remain future work.

Pen input uses the selected tool. Enable the mouse-and-touch switch to draw,
erase or create a text box with the left mouse button or one finger.
Two fingers always pan/zoom. The tool's Persistent button retains that tool; switch it
off for one successful operation followed by a return to the previous persistent tool.
Pen-tail erasure is temporary and uses the selected whole/partial eraser option.

Use the layout selector and Fit Width/Page/Height to read; the view back/forward buttons
are independent from Ctrl+Z/Ctrl+Y content undo/redo. Text-entry undo stays in the editor.
New text: drag a frame, type (Enter inserts a line), then Ctrl+Enter or click outside to
confirm; Save also confirms valid text. Esc cancels the draft. Empty new frames create
nothing; clearing and confirming an existing text box is an undoable removal.
Choose Select/Move to intersect-select objects, then drag the selection; double-click a
text box to edit and use its handles to resize. Whole/partial erasure is undoable.

Expand Pages opens a real full-screen page grid. Adjust its slider or Ctrl+wheel to
resize previews. Click a page to return there; Esc returns to the previous reading view.
This does not change the document's zoom. Ordinary Ctrl+wheel changes document zoom.

Keep the complete program directory together. Double-click `Start-ProperNotes.cmd`.
No Qt SDK, Node.js or WebView2 installation is required by this package.

1. Choose Open PDF and select an ordinary local PDF.
2. Choose Pen, a color and a width. A tablet pen uses pressure reported by Qt;
   mouse drawing uses a constant pressure. Touch browsing and the Pan tool move
   the page. Ctrl + wheel changes zoom.
3. Use the object eraser to remove complete strokes made by this native preview.
   Undo/redo follows document editing order in this open session, including across pages.
4. Save or Save As writes a PDF containing both standard annotation appearances
   and this preview's editable pressure samples. Reopen that PDF in this preview
   to continue adding or erasing its strokes.
5. Open Settings to choose the system/light/dark theme, sidebar and current pen
   style. Applied preferences persist beside the program. Moving the entire
   portable directory keeps its default relative Backups location.
6. Local backups default to 5 minutes and 10 copies per PDF, only after content
   changes. Count 0 stops creation and preserves old copies. Changing the folder
   affects later backups by default; optional migration copies/verifies first.
7. In Backup Management, inspect source paths and sizes, clean current/checked/all
   PDF groups, or select a snapshot for verified restoration to a separate PDF.
   Restoring does not overwrite the original PDF. Keep ordinary Save separate
   from the backup status.

Older ProperNotes v1-v4 files and unsupported or inconsistent editing data can be
read-only. A read-only banner explains the reason. Editing arbitrary handwriting
from other programs and migrating old ProperNotes data are outside this preview.
The former preview remains separate. This package is compiled but has not been
launched or device-tested by the build workflow. See KNOWN-LIMITATIONS.md.

## Traditional Chinese (zh-TC)

### 0.3.34 的閱讀、書寫和快捷鍵

- 「設定 → 閱讀與工作階段 → 畫布導覽」可選滾輪捲動或縮放、Ctrl 暫時反轉、縮放中心及中鍵拖曳操作. Shift+滾輪橫移. 焦點在畫布時, 按住空格拖曳可暫時平移. 中鍵圈選完成後進入選取工具, 按住 Shift 可加選.
- 「閱讀」可鎖定目前倍率或隱藏批註. 各分頁保留自己的倍率. 隱藏後正文與預覽都暫停顯示獨立 PDF 批註和表單外觀, 批註編輯也暫停. PDF 內的物件保留, 已併入頁面內容的標記仍可見.
- 「編輯 → 便箋」可用筆拖出帶底色的框. 使用滑鼠或單指時, 先在「筆與輸入」啟用跟隨目前工具. 輸入後按 Ctrl+Enter 或點框外完成, 按 Esc 取消. 選取便箋可修改樣式. 收藏欄的「＋」可儲存文字顏色、底色、不透明度、字型、字號、粗體、斜體及單次或持續使用方式.
- 「筆與輸入」的平滑度為 0 至 100, 設成 0 可保留原始路徑. 書寫預覽預設合併重繪, 選擇立即更新時長筆跡可能增加負載. 兩項都只影響新筆跡.
- 「編輯 → 全選目前頁的批註」(Ctrl+A) 遵循包含正文標記的設定. 鎖定的項目仍受保護. 批註清單能同時依範圍、類型和鎖定狀態篩選.
- 從「檢視」摺疊收藏工具列, 點頁邊箭頭展開. 「專注閱讀」(F9) 暫時隱藏分頁、側欄、面板和收藏工具列, 再按 F9 或從「閱讀」選單還原. F11 單獨切換全螢幕.
- 「設定 → 快捷鍵」提供 57 項操作. 選擇已有按鍵或新增鍵位後錄入一個組合, 按 Esc 可取消錄入. 每項最多 3 個快捷鍵, 若衝突請先清除原有綁定. 可單項或全部還原預設, 按「套用設定」儲存. 本說明列出預設按鍵. P、H、E、V 依次選用筆、自由螢光筆、橡皮擦和選取工具. 輸入欄及對話框保留原有編輯鍵.

### 查看歷史記錄

在左下角的復原或重做按鈕上按右鍵，可查看目前分頁的編輯操作。下一步列在最前面。點第 3 筆會依序復原或重做最近 3 步。在左上角的視角返回或前進按鈕上按右鍵，選一筆即可直接跳至該位置。「設定 → 閱讀與會話 → 歷史記錄」可分別設定每份文件的編輯歷史與視角歷史上限，範圍均為 0 至 1,000，預設為 100 步與 50 個位置。套用較低的上限會捨棄所有已開啟分頁中超出的記錄，設為 0 會清空並停用該類歷史。

### 升級時沿用設定

保留新舊版便攜目錄原名，並將它們放在同一父目錄。新版尚未有設定檔時，首次開啟會沿用舊版的應用程式設定並儲存至新版目錄。從僅能沿用收藏的舊版升級時，可用更早的自訂設定補齊預設項目。新版已有的設定優先。啟動時恢復標籤的開關也會沿用。預設 `Backups` 對應新版目錄，備份檔留在原處。

### 目錄與快速頁面操作

在目錄項目上按右鍵, 或選取後按 Shift+F10, 選 `修改目标页...`. 能定位原目標時會先顯示原頁碼. 輸入從 1 開始的頁碼, 或按 `使用当前页` 填入目前頁碼, 閱讀位置保持不變. 若有替換提示, 核對後勾選確認, 再按 `应用`. 按 Esc 取消.

只有這一筆書籤會改為整頁跳轉. 原來的視角、命名目標參照或動作會被替換, 共用目標、標題、子項和順序保留. Ctrl+Z 復原, Ctrl+Y 重做, Ctrl+S 儲存到 PDF. 若開啟對 `/Fit` 書籤套用縮放偏好, 跳轉時也會沿用該偏好.

左側各有「目錄」「頁面」「批注」圖示。面板頂列左側直接顯示可點選的分頁，右側保留「⋯」、浮動／停靠及關閉按鈕。拖分頁可移動單一欄目，拖頂列空白處可移動整組。當另一個面板亮起並顯示「松开后合并为标签」，放開即可合併。也可點「⋯」選擇合併目標，或從左側圖示重新打開已關閉的欄目。

在平移模式點選 PDF 連結，可開啟網頁、複製網址、跳到文件內的目標，或複製連結區域的文字。批註時也可在連結上按右鍵。「修正链接…」可修改網址或目標頁，支援復原、重做及儲存。

在頂列按右鍵可按名稱選擇面板。拖曳時，面板預覽會跟隨抓取的位置。放開前可按 Esc 取消。

拉動停靠面板的分隔線或浮動視窗邊緣可繼續縮窄。「設定 → 外觀與介面 → 預設停靠寬度」可輸入 80–1200 個邏輯像素。頂列空間不足時，從「⋯」停靠或關閉欄目；在最窄模式也可從該選單切換同組分頁。

要縮小收藏工具列，先解除圖釘鎖定。直向拖左、右邊緣；橫向拖上、下邊緣。停靠時可拖靠文件的內側邊緣。按鈕、圖示和筆寬角標會一起縮放。在「設定 → 外觀與介面 → 收藏工具列」也能直接輸入兩個方向的尺寸，各自記憶。範圍是 48 至 160 個邏輯像素，原始尺寸為 80。

在想記住的位置新增目錄標題，點擊項目即可恢復頁內位置、縮放與佈局。儲存 PDF 後重開仍可跳轉，其他 PDF 閱讀器可讀取標準 XYZ 目的地。舊版僅記錄頁碼的目錄項仍指向原頁面。右鍵可重新命名或刪除。拖曳到項目上方或下方調序，拖至項目上成為子項，拖到空白處移至最上層。

在「設定 → 閱讀與會話 → 目錄書籤」，書籤未指定縮放時預設使用「使用預設縮放 → 適合頁面」。也可沿用目前倍率、指定 25–400% 的倍率，或選擇適合寬度或高度。帶有 ProperNotes 已存視角的書籤會恢復該視角。從 0.3.28 升級時，舊出廠組合（保持目前縮放，同時儲存的備用方式是百分比 100%）會改為適合頁面，手動選過完全相同的組合也會遷移。其他組合及獨立的適合頁面相容選項會保留。

早期 ProperNotes 產生的部分書籤使用 PDF 標準的適合頁面指令（`/Fit`），預設會顯示完整頁面。勾選同樣對「適合頁面」書籤使用此規則後，這些書籤也會採用選定的縮放方式。其他 PDF 編輯器產生的普通 `/Fit` 書籤同樣適用。

頁面縮圖隨面板寬度調整，縮圖下方以小數字標頁碼。右鍵縮圖可在前後插頁、改紙張或刪頁。在面板或全螢幕預覽捲到最後一張縮圖下方，可按「＋」加頁。快速插頁採用「設定 → 閱讀與會話 → 插入空白頁的預設紙張」。可用 Ctrl+Z／Ctrl+Y 復原或重做目錄、頁面與批注修改，再儲存到 PDF。

在收藏列右鍵點擊「選取／移動」，或點選它的「⋯」，可切換矩形與套索。沿批注畫一圈，圈內或碰到圈邊的批注會被選取。
也可在收藏列點「＋」，選「套索圈選」直接使用或加入工具列。

### 空白 PDF 與紙張樣式

從「文件 → 新建空白 PDF」（Ctrl+N）選擇大小、方向、頁數和樣式，存為新檔。「頁面」選單可以在目前頁後插入空白頁或更改目前頁的紙張樣式。提供空白、橫線、橫線＋紅色頁邊線、直線、方格和點陣。選擇空白可移除 ProperNotes 加上的紙張樣式。儲存 PDF 即可保留頁面變化與批注。

### 角落控件

在設定的「外觀與介面」可用 0.1 秒為單位調整 0–30 秒的空閒隱藏時間。取消勾選「統一隱藏時間」後，可分別設定左上視角歷史、左下復原／重做和右下縮放／視圖。設為 0 秒時空閒即隱藏，仍可從箭頭開啟控件。預設為 0.5 秒。

### 0.3.18 選取批注後編輯

切換至「框選／移動」，選取批注後可從選區旁開啟外觀屬性，或鎖定及解鎖。批注清單標示鎖定狀態。複製鎖定的批注後，貼上的副本可直接編輯。剪下時會保留鎖定的物件。用手寫筆拖動把手可等比縮放或旋轉文字框、筆跡和圖形。用滑鼠或手指拖動把手時須開啟跟隨工具。文字框縮放會同步調整字體大小。啟用「包含正文標記」後，可編輯審閱標記的顏色和透明度，位置仍固定在原文字上。儲存 PDF 可保留這些變更。

### 0.3.17 在選定水平位置只調整高度

角落避讓保留工具框的水平位置和左右錨點，只縮短高度並按需要最小幅度調整上下位置，以適應同一水平位置的實際角落控件。中間收藏區捲動，圖示和觸控區不縮小。解鎖後仍可從把手或鍵盤自行左右移動。視窗排放保留保存的錨點、垂直比例和要求高度，底角控件自動隱藏時仍保留空間。同一水平位置放不下固定控件及至少 44 邏輯像素收藏區時暫時隱藏，空間恢復後自動顯示，不改顯示選擇，側欄固定與設定入口可用。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試，實際排放及操作仍待驗收。

在設定選擇垂直（預設）或水平，兩種方向各自記住位置和長度。水平工具框固定高 80 邏輯像素、寬度可調，按較近上／下邊的間距與左右可移動空間比例定位；避讓保持上下位置，只調整水平範圍及長度。收藏左右捲動，解鎖後直接拖透明左／右邊緣調長短，移動把手可在閱讀區上／下停靠；垂直方向仍在左／右停靠。設定 v13 將舊配置遷移為垂直，方向切換不縮放圖示或觸控區。這些源碼變更仍待雲端編譯及實際驗收。

### 0.3.16 避開底角與頁碼控件

歷史行為：此版自動水平移位由 0.3.17「保留水平位置，只調整高度及必要上下位置」規則取代。

懸浮工具框按實際控件邊界加小間距，避開右上頁碼框、左下視角歷史／復原及右下縮放／視圖控件。底角控件自動隱藏時也保留空間，喚出時不佔用工具框的位置。視窗、字體及頁數變化時重新排放；被動避讓不覆寫保存的邊緣錨點、垂直比例和要求高度。固定仍禁止手動移動，自動排放可調整顯示位置。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試，實際間距及小視窗操作待驗收。

工具框保留固定控件及至少 44 邏輯像素的收藏區。極小閱讀區若沒有寬 80 邏輯像素的安全可用位置，懸浮工具框會暫時隱藏，空間足夠後自動恢復；顯示選擇、錨點、比例及要求高度不變，側欄固定和設定入口仍可操作。

### 0.3.15 懸浮工具框相對定位

解除固定後從底部把手移動懸浮工具框，放開時記住較近的左／右閱讀邊及邏輯像素間距。上下位置按頂部留白與底角控件保留區之間的可移動空間比例保存。視窗變化時依錨點與比例排放，固定時同樣跟隨視窗；暫時變小只限制顯示尺寸和位置，重新放大會恢復保存的定位。停靠資訊與懸浮定位分開保留，設定 v12 在閱讀區可用後遷移舊像素座標。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試。拖動、停靠及視窗縮放仍待實際驗收。

### 0.3.14 頁碼框顯示修正

右上頁碼改用整數校驗的文字輸入框，明確設定字寬和居中對齊；頁碼、總頁數及展開頁面入口共用不透明的主題背景。此做法避開目前 Qt 樣式與 NoButtons 數字框造成的內部文字區過窄問題。顯示刷新會保留輸入草稿，提交另行處理。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試，實際顯示縮放和輸入仍待驗收。

### 0.3.13 直接拖動工具框邊緣

先用左側圖釘解除固定，再直接拖動懸浮工具框的上、下邊緣調整高度。上下大型拉伸圖示已移除，底部移動把手仍用於移動及停靠。鎖定時不能拉伸，停靠時維持側欄整高，PDF 操作保留原有邏輯。源碼準備時仍待雲端編譯及打包，不在使用者 PC 安裝、啟動應用或執行測試。

### 0.3.12 圖示、停靠及筆設定

側邊欄、收藏工具與底角控件的向量圖示採統一尺寸，pt 角標獨立排版，並修正高 DPI 顯示和間距。工具命令及 PDF 儲存格式維持原有邏輯。源碼準備時仍待雲端編譯及打包，不在使用者 PC 安裝、啟動或測試，實際編譯結果以包內構建紀錄為準。

左側「工具欄與圖釘」解除固定後，從底部把手拖到閱讀區左右邊緣，出現預覽後釋放即可停靠。停靠欄會留出版面空間；解鎖後拖離邊緣可恢復懸浮及原尺寸。跟隨工具使用滑鼠圖示，平移保留手形。「設定 → 筆與輸入」說明預設壓感，收藏筆的壓感在該預設選項中修改。Windows 筆設定入口僅在點擊後開啟系統頁。

### 0.3.11 精簡原生版面

左側窄邊欄提供頁面／批注入口、滑鼠與手跟隨工具、工具框固定、全螢幕及完整軟體設定。浮動工具框頂部固定平移和框選，中間收藏區可用滾輪或單指上下捲動，底部「＋」始終可用。同一工具與選項窗口提供「加入工具欄」及「使用」，選中收藏預設後可開啟其選項，圖示反映顏色及適用的 pt 數值。

從左側解除固定後，「＋」下方出現移動把手，上下沿出現高度把手，可移動、拉長或縮短工具框。鎖定後隱藏這些把手，位置、高度和鎖定狀態會保留。收藏過多時，頂部及底部控件維持可見。

左下顯示視角返回／前進及復原／重做，右下提供縮放及適寬／適頁／適高。隱藏後可從對應底角喚出，相關操作也會顯示控件。懸停、鍵盤焦點、觸控操作及展開選單期間保持顯示，空閒隱藏預設 3 秒，可在分類設定調整為 1 至 30 秒。

此修訂在源碼準備時仍待雲端編譯與打包，實際結果以構件 provenance 為準，不在使用者 PC 安裝、啟動或測試應用。下方保留舊版的功能說明及當時控件位置。

「批注」面板列出本應用的批注。可按目前頁面或整份 PDF、批注類型篩選，點選條目即可定位。選取正文標記會遵循「包含正文标记」開關，該開關可從框選或橡皮的工具列及設定頁操作，選擇會儲存。

從「形状」選擇直線、箭頭、矩形或橢圓，拖曳時預覽，放開後建立。按住 Shift 可將直線和箭頭約束為 45° 的倍數，將矩形和橢圓約束為正方形和正圓。線條、填充和持續或單次模式可收藏。整筆橡皮碰到邊線或可見填充即可移除整個圖形。

在「框选 / 移动」中選取筆跡或圖形，拖曳角點可等比縮放並同步調整線寬，拖曳旋轉把手可繞選區中心旋轉，按住 Shift 可每 15° 吸附。可用手寫筆拖曳，滑鼠或單指拖曳需開啟「鼠标与手跟随工具」。

選取筆跡、圖形或文字方塊，點選區旁的「剪切」「复制」，再於同一份 PDF 的目標頁點工具列上的「粘贴批注」。也支援 Ctrl+X、Ctrl+C、Ctrl+V。貼上後會選取目前頁面可見區域中央附近的副本。變換、剪下和貼上各可復原。浮動收藏欄可按圖釘固定，重啟後恢復位置和固定狀態。

設定中的「框选和橡皮作用于正文审阅标记」預設開啟，適用於可編輯的高亮、底線、波浪線和刪除線。混選時，拖曳虛線框會移動筆跡、圖形和文字方塊，點線輪廓的審閱標記仍附在原文字上。「删除」會移除整個選區。剪貼時請單獨選取可移動的批注。開啟設定時，橡皮碰到審閱標記會移除整項。局部擦除會保留圖形和文字方塊，自由螢光筆跡沿用普通筆跡的擦除規則。

關閉「鼠标与手跟随工具」時，可用滑鼠左鍵或單指平移、在「选文字」模式手動選字，或在「框选 / 移动」模式選取和移動既有批注。若要用滑鼠或單指繪製、擦除或拖選後自動加審閱標記，請開啟開關。工具列、收藏欄及選區旁的「样式」按鈕可直接點擊。

點「選文字」後在同一頁拖選，Ctrl+C 複製。0.3.3 在頁面上方顯示高亮、底線、
波浪線及刪除線按鈕，也顯示套用結果。從「正文审阅」開啟「选用审阅工具」，也可用「收藏当前审阅工具」加入收藏欄。啟用後拖選正文，放開時套用。關閉「持续使用」後，成功標記一次即回到上一個持續工具。取消或未成功時保留目前工具。編輯收藏可儲存其持續或單次模式。
Ctrl+F 搜尋既有文字層，Enter 開始，可選大小寫、停止，點結果跳轉，上限 1,000 筆。
正文 Shift + 滾輪左右平移，Ctrl + 滾輪縮放。全螢幕縮圖的 Ctrl + 滾輪調整預覽尺寸。
用「框选 / 移动」選取一條普通筆跡或自由螢光筆跡，再點選區旁的「样式」。套用顏色、粗細和不透明度後，可按 Ctrl+Z 一次復原。儲存並重開 PDF 後仍可編輯該筆跡。

選「自由荧光笔」可直接在 PDF 頁面上劃線，掃描頁也能使用。要用滑鼠左鍵或單指劃線，先開啟「鼠标与手跟随工具」。在屬性列調整顏色、粗細和不透明度，再用「收藏当前工具」存成預設。Ctrl+Z/Ctrl+Y 復原或重做。儲存 PDF 後用本版重開，可選取、移動或擦除螢光筆跡。

0.3.4 可針對混合選區中有可靠座標的正文加標記，並顯示略過的字形數。複製保留整段文字。
若標記超過上限，請縮短選區。
點收藏欄右上角 × 可關閉，從「檢視」重新顯示。主視窗最小化或關閉時，浮動收藏欄也會隱藏。

`0.3.1-native-preview.1` 工作區源碼已接入. 編譯狀態見各構件 provenance,
應用尚未啟動、測試或實際驗收. 開啟文件新增
橫向標籤, 同一登記路徑啟用已有標籤, 最多 32 個. 各標籤保留未儲存內容與編輯/視角歷史;
關閉或退出逐一確認, 取消或儲存失敗保留標籤. 另存保護其他標籤文件, 包含未載入佔位項.
已載入背景文件保留獨立備份修訂及排程.

最近列表最多 100 筆, 可開啟/啟用、逐筆移除或清空, 不刪 PDF、備份或另存的 256 筆
閱讀/會話登記. 工作區中繼資料上限 4MiB, 約 650ms 合併寫入. 啟動恢復預設開啟,
按順序建立按需載入佔位標籤並記住活動標籤/閱讀狀態, 失敗可重試; 重新讀取目前磁碟檔案,
不從會話恢復未儲存墨跡、PDF 正文或撤銷棧. 上次未儲存標記會提示查備份.

小圖示收藏欄支援筆、橡皮、平移、框選/移動和文字框樣式快照, 可新增/編輯/複製/
刪除/拖排、折疊、左右停靠或浮動, 專案上限 128 預設. 編輯收藏不改工具預設或已選 PDF 物件, 點擊後才套用
後續操作. 多收藏欄及其他工具預設另列後續.

筆直接使用所選工具。開啟「鼠标与手跟随工具」後，可用滑鼠左鍵或單指繪製、擦除或新增文字框。
兩指可瀏覽。取消「持续使用」後，成功使用一次就回前一個持續工具。
整筆/局部橡皮可選, 筆尾為臨時擦除. 框選後拖移; 文字框拖出後輸入, Enter換行,
Ctrl+Enter或點框外確認, Esc取消. Ctrl+Z/Y為內容歷史, 與視角返回/前進分開.
「展開頁面」進全螢幕縮圖, 滑杆或Ctrl+滾輪調預覽大小; 點頁跳轉, Esc回原視角.

保持完整程式目錄, 雙擊 `Start-ProperNotes.cmd`. 選擇「開啟 PDF」後, 用筆、
顏色及粗細工具手寫; 壓感取決於 Qt 收到的裝置資料, 滑鼠採固定壓力.
觸控或平移工具瀏覽, Ctrl + 滾輪縮放. 物件橡皮刪除本原型的整條筆跡,
撤銷/重做適用於本次開啟文件的整文件編輯歷史.

儲存或另存後, 標準批注外觀與可編輯的壓感資料同存在 PDF 內. 用本原型
重開可繼續新增和擦除筆跡. 舊版 v1-v4 或不支援的資料可能唯讀, 原因見
介面提示. 本包尚未經啟動及裝置驗收, 詳見 KNOWN-LIMITATIONS.md.

設定與備份: 透過「設定與本地備份」調整主題、側欄、筆色/粗細及備份規則.
預設程式根目錄 Backups, 5 分鐘、每 PDF 10 份; 0 停新增保留舊份.
可選遷移, 管理器支援目前/勾選/全部清理和校驗後另存恢復副本. 不代替普通儲存.

## Simplified Chinese (zh-SC)

### 0.3.34 的阅读、书写和快捷键

- 「设置 → 阅读与会话 → 画布导航」可选滚轮滚动或缩放、Ctrl 临时反转、缩放中心及中键拖动操作. Shift+滚轮横移. 焦点在画布时, 按住空格拖动可临时平移. 中键套索完成后进入选择工具, 按住 Shift 可加选.
- 「阅读」可锁定当前倍率或隐藏批注. 各标签页保留自己的倍率. 隐藏后正文与预览都暂停显示独立 PDF 批注和表单外观, 批注编辑也暂停. PDF 内的对象保留, 已并入页面内容的标记仍可见.
- 「编辑 → 便笺」可用笔拖出带底色的框. 使用鼠标或单指时, 先在「笔与输入」启用跟随当前工具. 输入后按 Ctrl+Enter 或点框外完成, 按 Esc 取消. 选中便笺可修改样式. 收藏栏的「＋」可保存文字颜色、底色、不透明度、字体、字号、粗体、斜体及单次或持续使用方式.
- 「笔与输入」的平滑度为 0 至 100, 设为 0 可保留原始路径. 书写预览默认合并重绘, 选择立即更新时长笔迹可能增加负载. 两项都只影响新笔迹.
- 「编辑 → 全选当前页批注」(Ctrl+A) 遵循包含正文标记的设置. 锁定项仍受保护. 批注列表能同时按范围、类型和锁定状态筛选.
- 从「视图」折叠收藏工具栏, 点页边箭头展开. 「专注阅读」(F9) 临时隐藏标签、侧栏、面板和收藏工具栏, 再按 F9 或从「阅读」菜单恢复. F11 单独切换全屏.
- 「设置 → 快捷键」提供 57 项操作. 选择已有按键或新增键位后录入一个组合, 按 Esc 可取消录入. 每项最多 3 个快捷键, 若冲突请先清除原有绑定. 可单项或全部恢复默认, 按「应用设置」保存. 本说明列出默认按键. P、H、E、V 依次选用笔、自由荧光笔、橡皮和选择工具. 输入框和对话框保留原有编辑键.

### 查看历史记录

右键点击左下角的撤销或重做，可查看当前标签页的编辑操作。下一步排在最前面。点第 3 条会依次撤销或重做最近 3 步。右键点击左上角的视角返回或前进，选一条即可直接跳到那个位置。「设置 → 阅读与会话 → 历史记录」可分别设置每份文档的编辑历史和视角历史上限，范围均为 0 至 1,000，默认为 100 步和 50 个位置。应用较低的上限会丢弃所有已打开标签页里超出的记录，设为 0 会清空并停用对应的历史。

### 升级时继承设置

保留新旧便携版的原目录名，把它们放在同一个父目录下。新版没有设置文件时，首次打开会继承旧版的应用设置，并存进新版目录。从只能继承收藏的旧版升级时，程序可以用更早的自定义设置补齐默认项。新版已有的设置优先。启动时恢复标签的开关也会继承。备份设置随之继承，默认 `Backups` 对应新版目录，已有备份文件留在原处。

### 目录与快捷页面操作

右键点击目录项, 或选中后按 Shift+F10, 选择 `修改目标页...`. 能定位原目标时会先显示原页码. 输入从 1 开始的页码, 或点 `使用当前页` 填入当前页码, 阅读位置保持不变. 如有替换提示, 核对后勾选确认, 再点 `应用`. 按 Esc 取消.

只有这条书签会改为整页跳转. 原来的视角、命名目标引用或动作会被替换, 共享目标、标题、子项和顺序保留. Ctrl+Z 撤销, Ctrl+Y 重做, Ctrl+S 保存到 PDF. 如果开启了对 `/Fit` 书签应用缩放偏好, 跳转时也会沿用该偏好.

左侧各有「目录」「页面」「批注」图标。面板顶栏左侧直接显示可点击的标签，右侧保留「⋯」、悬浮／停靠和关闭按钮。拖标签可移动单个栏目，拖顶栏空白处可移动整组。当另一个面板亮起并显示「松开后合并为标签」，松手即可合并。也可点「⋯」选择合并目标，或从左侧图标重新打开已关闭的栏目。

在平移模式点选 PDF 超链接，可打开网页、复制网址、跳到文档内的目标，或复制链接区域的文字。批注时也可右键链接。「修正链接…」可以修改网址或目标页，支持撤销、重做和保存。

在顶栏点右键可按名称选择面板。拖动时，面板预览会跟随抓取的位置。松手前可按 Esc 取消。

拖停靠面板的分隔线或悬浮窗口的边缘可以继续缩窄。「设置 → 外观与界面 → 默认停靠宽度」可输入 80–1200 个逻辑像素。顶栏空间不足时，可从「⋯」停靠或关闭栏目；最窄时也能从该菜单切换同组标签。

要缩小收藏工具栏，先解除图钉锁定。竖排拖左右边缘，横排拖上下边缘。停靠时可拖靠文档的内侧边缘。按钮、图标和笔宽角标一起缩放。在「设置 → 外观与界面 → 收藏工具栏」也能直接输入两个方向的尺寸，各自记忆。范围是 48 到 160 个逻辑像素，原始尺寸为 80。

在想记住的位置添加目录标题，点击条目即可恢复页内位置、缩放和布局。保存 PDF 后重开仍可跳转，其他 PDF 阅读器可读取标准 XYZ 目标。旧版只记录页码的目录项仍指向原页面。右键可重命名或删除。拖到条目上方或下方可调整顺序，拖到条目上成为子项，拖到空白区域移到顶层。

在「设置 → 阅读与会话 → 目录书签」，书签未指定缩放时默认使用「使用默认缩放 → 适合页面」。也可以保持当前倍率、指定 25–400% 的倍率，或选择适合宽度或高度。带有 ProperNotes 已存视角的书签会恢复该视角。从 0.3.28 升级时，旧出厂组合（保持当前缩放，同时保存的备用方式是百分比 100%）会改为适合页面，手动选过完全相同的组合也会迁移。其他组合及独立的适合页面兼容选项会保留。

早期 ProperNotes 创建的部分书签使用 PDF 标准的适合页面指令（`/Fit`），默认会显示完整页面。勾选「也对“适合页面”书签使用此规则」后，这些书签也会采用选定的缩放方式。其他 PDF 编辑器创建的普通 `/Fit` 书签同样适用。

页面缩略图随面板宽度调整，缩略图下方用小数字标页码。右键缩略图可在前后插页、修改纸张样式或删除。在面板或全屏预览滚到最后一张缩略图下方，可点「＋」加页。快捷插页使用「设置 → 阅读与会话 → 插入空白页的默认纸张」，尺寸沿用相邻页，超出支持范围时使用 A4。用 Ctrl+Z／Ctrl+Y 撤销或重做目录、页面和批注修改，保存后写入 PDF。

右键收藏栏上的选择工具，或点它的「···」，可切换矩形框选和套索圈选，也可以从「编辑 → 批注选择方式」切换。沿想选的批注画一圈，圈内或碰到圈边的批注会被选中。按住 Shift 可追加到已有选区。
也可在收藏栏点「＋」，选「套索圈选」直接使用或加入工具栏。

### 空白 PDF 与纸张样式

从「文件 → 新建空白 PDF」（Ctrl+N）选择大小、方向、页数和样式，再保存为新文件。「页面」菜单可在当前页后插入空白页或修改当前页的纸张样式。可选空白、横线、横线＋红色页边线、竖线、方格和点阵。选空白可移除 ProperNotes 加上的纸张样式。保存 PDF 即可保留页面变化和批注。

### 角落控件

在设置的「外观与界面」可用 0.1 秒为单位调整 0–30 秒的空闲隐藏时间。取消勾选「统一隐藏时间」后，可分别设置左上视角历史、左下撤销／重做和右下缩放／视图。设为 0 秒时空闲即隐藏，仍可从箭头打开控件。默认为 0.5 秒。

### 0.3.18 选中批注后编辑

切换到「框选／移动」，选中批注后可从选区旁打开外观属性，或锁定及解锁。批注列表显示锁定状态。复制锁定的批注后，粘贴出来的副本可直接编辑。剪切时会保留锁定的对象。用手写笔拖动手柄可等比缩放或旋转文字框、笔迹和形状。用鼠标或手指拖动手柄时须开启跟随工具。文字框缩放会同步调整字号。启用「包含正文标记」后，可修改审阅标记的颜色和透明度，位置仍固定在原文字上。保存 PDF 可保留这些修改。

### 0.3.17 在选定水平位置只调整高度

角落避让保留工具框的水平位置和左右锚点，只缩短高度并按需要最小幅度调整上下位置，以适应同一水平位置的实际角落控件。中间收藏区滚动，图标和触控区不缩小。解锁后仍可从把手或键盘自行左右移动。窗口排放保留保存的锚点、垂直比例和要求高度，底角控件自动隐藏时仍保留空间。同一水平位置放不下固定控件和至少 44 逻辑像素收藏区时暂时隐藏，空间恢复后自动显示，不改显示选择，侧栏固定和设置入口可用。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试，实际排放和操作仍待验收。

在设置选择垂直（默认）或水平，两种方向各自记住位置和长度。水平工具框固定高 80 逻辑像素、宽度可调，按较近上／下边的间距和左右可移动空间比例定位；避让保持上下位置，只调整水平范围和长度。收藏左右滚动，解锁后直接拖透明左／右边缘调长短，移动把手可在阅读区上／下停靠；垂直方向仍在左／右停靠。设置 v13 将旧配置迁移为垂直，方向切换不缩放图标或触控区。这些源码变更仍待云端编译和实际验收。

### 0.3.16 避开底角和页码控件

历史行为：此版自动水平移位由 0.3.17「保留水平位置，只调整高度和必要上下位置」规则取代。

悬浮工具框按实际控件边界加小间距，避开右上页码框、左下视角历史／撤销和右下缩放／视图控件。底角控件自动隐藏时也保留空间，唤出时不占用工具框的位置。窗口、字体和页数变化时重新摆放；被动避让不覆盖保存的边缘锚点、垂直比例和要求高度。固定仍禁止手动移动，自动排放可调整显示位置。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试，实际间距和小窗口操作待验收。

工具框保留固定控件和至少 44 逻辑像素的收藏区。极小阅读区若没有宽 80 逻辑像素的安全可用位置，悬浮工具框会暂时隐藏，空间足够后自动恢复；显示选择、锚点、比例和要求高度不变，侧栏固定和设置入口仍可操作。

### 0.3.15 悬浮工具框相对定位

解除固定后从底部把手移动悬浮工具框，放开时记住较近的左／右阅读边和逻辑像素间距。上下位置按顶部留白与底角控件保留区之间的可移动空间比例保存。窗口变化时依锚点与比例摆放，固定时同样跟随窗口；暂时变小只限制显示尺寸和位置，重新放大会恢复保存的定位。停靠信息与悬浮定位分开保留，设置 v12 在阅读区可用后迁移旧像素坐标。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试。拖动、停靠和窗口缩放仍待实际验收。

### 0.3.14 页码框显示修正

右上页码改用整数校验的文字输入框，明确设置字宽和居中对齐；页码、总页数和展开页面入口共用不透明的主题背景。此做法避开当前 Qt 样式与 NoButtons 数字框造成的内部文字区过窄问题。显示刷新会保留输入草稿，提交另行处理。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试，实际显示缩放和输入仍待验收。

### 0.3.13 直接拖动工具框边缘

先用左侧图钉解除固定，再直接拖动悬浮工具框的上、下边缘调整高度。上下大型拉伸图标已移除，底部移动把手仍用于移动和停靠。锁定时不能拉伸，停靠时保持侧栏整高，PDF 操作保留原有逻辑。源码准备时仍待云端编译和打包，不在用户 PC 安装、启动应用或运行测试。

### 0.3.12 图标、停靠及笔设置

侧边栏、收藏工具和底角控件的矢量图标采用统一尺寸，pt 角标独立排版，并修正高 DPI 显示和间距。工具命令及 PDF 保存格式维持原有逻辑。源码准备时仍待云端编译和打包，不在用户 PC 安装、启动或测试，实际编译结果以包内构建记录为准。

左侧「工具栏与图钉」解除固定后，从底部把手拖到阅读区左右边缘，出现预览后释放即可停靠。停靠栏会留出版面空间；解锁后拖离边缘可恢复悬浮和原尺寸。跟随工具使用鼠标图标，平移保留手形。「设置 → 笔与输入」说明默认压感，收藏笔的压感在该预设选项中修改。Windows 笔设置入口仅在点击后打开系统页。

### 0.3.11 紧凑原生布局

左侧窄边栏提供页面／批注入口、鼠标与手跟随工具、工具框固定、全屏及完整软件设置。浮动工具框顶部固定平移和框选，中间收藏区可用滚轮或单指上下滚动，底部「＋」始终可用。同一工具与选项窗口提供「加入工具栏」和「使用」，选中收藏预设后可打开其选项，图标反映颜色和适用的 pt 数值。

从左侧解除固定后，「＋」下方出现移动把手，上下沿出现高度把手，可移动、拉长或缩短工具框。锁定后隐藏这些把手，位置、高度和锁定状态会保留。收藏过多时，顶部和底部控件维持可见。

左下显示视角返回／前进及撤销／重做，右下提供缩放和适宽／适页／适高。隐藏后可从对应底角唤出，相关操作也会显示控件。悬停、键盘焦点、触控操作和展开菜单期间保持显示，空闲隐藏默认 3 秒，可在分类设置调整为 1 至 30 秒。

此修订在源码准备时仍待云端编译和打包，实际结果以构件 provenance 为准，不在用户 PC 安装、启动或测试应用。下方保留旧版的功能说明和当时控件位置。

「批注」面板列出本应用的批注。可按当前页或整份 PDF、批注类型筛选，点击条目即可定位。选中正文标记会遵循「包含正文标记」开关，该开关可从框选或橡皮的工具栏及设置页操作，选择会保存。

从「形状」选择直线、箭头、矩形或椭圆，拖动时预览，松开后创建。按住 Shift 可将直线和箭头约束为 45° 的倍数，将矩形和椭圆约束为正方形和正圆。线条、填充和持续或单次模式可收藏。整笔橡皮碰到边线或可见填充即可删除整个形状。

在「框选 / 移动」中选中笔迹或形状，拖动角点可等比缩放并同步调整线宽，拖动旋转手柄可绕选区中心旋转，按住 Shift 可每 15° 吸附。可用手写笔拖动，鼠标或单指拖动需打开「鼠标与手跟随工具」。

选中笔迹、形状或文字框，点选区旁的「剪切」「复制」，再到同一份 PDF 的目标页点工具栏上的「粘贴批注」。也支持 Ctrl+X、Ctrl+C、Ctrl+V。粘贴后会选中当前页可见区域中央附近的副本。变换、剪切和粘贴各可撤销。浮动收藏栏可点图钉固定，重启后恢复位置和固定状态。

设置中的「框选和橡皮作用于正文审阅标记」默认开启，适用于可编辑的高亮、下划线、波浪线和删除线。混选时，拖动虚线框会移动笔迹、形状和文字框，点线轮廓的审阅标记仍附在原文字上。「删除」会移除整个选区。剪贴时请单独选中可移动的批注。开启设置时，橡皮碰到审阅标记会移除整项。局部擦除会保留形状和文字框，自由荧光笔迹沿用普通笔迹的擦除规则。

关闭「鼠标与手跟随工具」时，可用鼠标左键或单指平移、在「选文字」模式手动选字，或在「框选 / 移动」模式框选和移动已有批注。要用鼠标或单指画、擦，或在拖选后自动加审阅标记，请打开开关。工具栏、收藏栏和选区旁的「样式」按钮可以直接点击。

点「选文字」后在同一页拖选，Ctrl+C 复制。0.3.3 在页面上方显示高亮、下划线、
波浪线及删除线按钮，也显示应用结果。从「正文审阅」打开「选用审阅工具」，也可用「收藏当前审阅工具」加入收藏栏。启用后拖选正文，松开时应用。关闭「持续使用」后，成功标记一次就回到上一个持续工具。取消或未成功时保留当前工具。编辑收藏可保存其持续或单次模式。
Ctrl+F 搜索已有文字层，Enter 开始，可选大小写、停止，点结果跳转，上限 1,000 条。
正文 Shift + 滚轮左右平移，Ctrl + 滚轮缩放。全屏缩略图的 Ctrl + 滚轮调整预览尺寸。
用「框选 / 移动」选中一条普通笔迹或自由荧光笔迹，再点选区旁的「样式」。应用颜色、粗细和不透明度后，可按 Ctrl+Z 一次撤销。保存并重开 PDF 后仍可编辑该笔迹。

选「自由荧光笔」可直接在 PDF 页面上划线，扫描页也能使用。要用鼠标左键或单指划线，先打开「鼠标与手跟随工具」。在属性栏调颜色、粗细和不透明度，再用「收藏当前工具」存成预设。Ctrl+Z/Ctrl+Y 撤销或重做。保存 PDF 后用本版重开，可选取、移动或擦除荧光笔迹。

0.3.4 可对混合选区中有可靠坐标的正文添加标记，并提示跳过的字形数。复制保留整段文字。
如果标记超过上限，请缩短选区。
点收藏栏右上角 × 可关闭，从「视图」重新显示。主窗口最小化或关闭时，浮动收藏栏也会隐藏。

`0.3.1-native-preview.1` 工作区源码已接入. 编译状态见各构件 provenance,
应用尚未启动、测试或实际验收. 打开文档新增
横向标签, 同一登记路径激活已有标签, 最多 32 个. 各标签保留未保存内容与编辑/视角历史;
关闭或退出逐一确认, 取消或保存失败保留标签. 另存保护其他标签文件, 包含未加载占位项.
已加载后台文档保留独立备份修订及调度.

最近列表最多 100 条, 可打开/激活、逐条移除或清空, 不删 PDF、备份或另存的 256 条
阅读/会话登记. 工作区元数据上限 4MiB, 约 650ms 合并写入. 启动恢复默认开启,
按顺序建立按需加载占位标签并记住活动标签/阅读状态, 失败可重试; 重新读取当前磁盘文件,
不从会话恢复未保存墨迹、PDF 正文或撤销栈. 上次未保存标记会提示查备份.

小图标收藏栏支持笔、橡皮、平移、框选/移动和文字框样式快照, 可新建/编辑/复制/
删除/拖排、折叠、左右停靠或浮动, 项目上限 128 预设. 编辑收藏不改工具默认或已选 PDF 对象, 点击后才应用
后续操作. 多收藏栏及其他工具预设另列后续.

笔直接使用所选工具。打开「鼠标与手跟随工具」后，可用鼠标左键或单指画、擦或新建文字框。
两指可浏览。取消「持续使用」后，成功使用一次就回上一个持续工具。
整笔/局部橡皮可选, 笔尾为临时擦除. 框选后拖移; 文字框拖出后输入, Enter换行,
Ctrl+Enter或点框外确认, Esc取消. Ctrl+Z/Y为内容历史, 与视角返回/前进分开.
「展开页面」进全屏缩略图, 滑杆或Ctrl+滚轮调预览大小; 点页跳转, Esc回原视角.

保持完整程序目录, 双击 `Start-ProperNotes.cmd`. 选择「打开 PDF」后, 用笔、
颜色及粗细工具手写; 压感取决于 Qt 收到的设备数据, 鼠标采用固定压力.
触摸或平移工具浏览, Ctrl + 滚轮缩放. 对象橡皮删除本原型的整条笔迹,
撤销/重做适用于本次打开文档的整文档编辑历史.

保存或另存后, 标准批注外观与可编辑的压感数据同存在 PDF 内. 用本原型
重开可继续新增和擦除笔迹. 旧版 v1-v4 或不支持的数据可能只读, 原因见
界面提示. 本包尚未经过启动及设备验收, 详见 KNOWN-LIMITATIONS.md.

设置与备份: 通过「设置与本地备份」调整主题、侧栏、笔色/粗细及备份规则.
默认程序根目录 Backups, 5 分钟、每 PDF 10 份; 0 停新增保留旧份.
可选迁移, 管理器支持当前/勾选/全部清理和校验后另存恢复副本. 不代替普通保存.
