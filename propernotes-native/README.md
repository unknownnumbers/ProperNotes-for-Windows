# ProperNotes for Windows - native Qt prototype

Developed through human and AI collaboration. Some AI-assisted material has not received complete human review.

本專案由人類與 AI 協作開發. 部分 AI 協作內容尚未經完整人工審查.

本项目由人类与 AI 协作开发. 部分 AI 协作内容尚未经过完整人工审查.

## English (en)

0.3.34 lets you right-click a bookmark in Outline and change its target page. Enter a page number or use the current page. Undo, redo and saving preserve the bookmark title and its place in the tree.

Use Edit to add a page note or select all annotations on the current page. Filter the annotation list by lock status. The favorites bar can collapse to an edge button. Focus reading (F9) and full screen (F11) are independent.

Reading settings cover wheel and middle-button actions, zoom anchoring, zoom lock and annotation visibility. Pen settings add smoothing and a choice of preview response for new strokes. Settings also lets you assign up to three shortcuts to each of 57 commands, check conflicts and restore defaults. Page notes and bold or italic text use native edit data v7. Keep an original copy if you also edit with older builds.

0.3.33 closes floating panels when their reader exits. Tap an embedded PDF link to open a web address or jump within the document, copy the address or label, or edit its target. Target changes support undo, redo and saving.

0.3.32 lists Outline, Pages and Annotations by name when you right-click a panel header. While dragging a tab or group, a preview of its contents follows the point you grabbed.

0.3.31 aligns navigation tabs and the menu, dock and close buttons on a common
centerline, with one background and divider across the panel.
Navigation panels also support a narrower layout. The default dock width can
be set as low as 80 logical pixels.

0.3.30 puts the navigation tabs and window controls in one row. Drag a tab to
move a single panel, or use the space beside the tabs to move the whole group.

0.3.29 shows a drop preview before merging navigation panels into tabs.
Drag the side of the Favorites toolbar to resize its buttons and icons, or
set a separate size for each orientation in Settings.
Bookmarks without a zoom value now default to Fit Page.

0.3.28 adds a reading preference for bookmarks without a zoom value. Keep your
current magnification, or choose a percentage, Fit Page, Fit Width or Fit Height.

0.3.27 makes history entries clickable. Select an edit to undo or redo through
that entry, or select a view to jump to its saved position. New outline bookmarks
restore the recorded page position, zoom and layout when the PDF is reopened.
Outline, Pages and Annotations have separate icons and can float, tab together
or stack vertically. Pages scales thumbnails to its width, uses compact numeric
labels and keeps the add-page button below the final thumbnail. Interactive
and Surface acceptance remain pending.

In 0.3.26, right-click Undo or Redo to see the current tab's edit history.
Right-click Back or Forward to see view destinations. The next step appears
first in each list. The default limits per document are 100 edit operations
and 50 view destinations. Adjust them in Settings → Reading and Session.

0.3.25 carries over application settings when a new portable version starts for
the first time alongside an older one. It keeps paper defaults, corner-control
delays, pen pressure, theme, reading and tool options, favorites and backup
preferences. The session-restore switch is inherited separately from the
workspace data.

0.3.24 puts the add-page button after the last thumbnail in both page views.
It scrolls with the thumbnails. The full-screen overview leaves a gap between
the last row of page numbers and the button. Lasso is available from the tool
library and can be added as its own favorite. A newly unpacked version can
inherit its favorites from older versions alongside it.

0.3.23 uses one navigation sidebar button for Outline, Pages and Annotations.
The page sidebar and full-screen overview have visible add-page buttons. The
overview leaves more room beneath its last page numbers. Annotation selection
supports both rectangles and a freehand lasso.

0.3.22 adds an editable PDF outline beside the Pages and Annotations tabs.
Page thumbnails offer insertion, paper style and deletion. A plus button after
the last page adds a blank page using the default paper setting. Outline and
page changes share Undo and Redo with annotations.

0.3.21 adds blank PDF creation, insertion of blank pages after the current
page, and six paper styles. Paper lines are PDF page content and save alongside
editable annotations. Corner controls support a 0-second delay, with 0.5 seconds
still the default. See the [portable guide](PORTABLE.md) for the controls.

0.3.20 places view history at the upper left, undo and redo at the lower left,
and zoom and view controls at the lower right. The three groups can share a
hide delay or use their own values. The default for new settings is 0.5 seconds.

0.3.19 handles pixel scrolling in the full-screen page overview, leaves room
under the last row's page numbers, and requests previews using the actual grid.
The selection bar has a distinct background and a Delete action for editable
annotations. A locked selection offers only the applicable copy and unlock actions.
The favorites bar context menu offers both orientations and all four dock edges.
Docking at the top or bottom makes the bar horizontal. Docking at the left or
right makes it vertical. The unlocked drag preview follows the target edge.

In 0.3.18, select an annotation to lock or unlock it and edit its appearance.
Locked annotations remain selectable and copyable. Mixed selections apply edits
to eligible unlocked objects. Text boxes scale and rotate with other movable
annotations. Text review marks remain anchored to their original text. Locking
or rotating a text box is undoable and saved in the PDF. See the
[portable guide](PORTABLE.md) for controls and [limits](KNOWN-LIMITATIONS.md) for
file compatibility.

The 0.3.17 source corrects corner avoidance for vertical palettes: it retains the user's horizontal
placement and edge anchor, shortening the palette vertically and adjusting its
top only as needed to fit between the corner controls at that same horizontal
position. The favorite list scrolls; icon widths and touch targets stay fixed.
Users can still move horizontally using the unlocked handle or keyboard. Passive
fitting preserves the saved anchor, vertical ratio and desired height. If no
usable vertical space remains for the fixed controls and minimum favorite area,
the floating palette temporarily hides and restores when room returns. This
replaces the automatic horizontal repositioning used in 0.3.16. Cloud compilation
and packaging are pending at source preparation time. No installation,
application launch or test is performed on the recipient's PC; actual behavior
still requires acceptance.

Settings also offers vertical (default) and horizontal palette orientation, with
independent placement and length memory. A horizontal palette keeps a fixed
80-logical-pixel height, anchors to the nearer top or bottom edge, and remembers
its horizontal travel ratio. Corner avoidance retains that vertical position
and adjusts only its horizontal span and length. Favorites scroll horizontally;
drag its transparent left or right edge to resize. Horizontal docking uses the
top/bottom reading edges, mirroring vertical left/right docking. Settings v13
migrates older configurations to vertical. Icon and touch sizes remain fixed.
These are project rules; compilation and actual input acceptance remain pending.

The following 0.3.16 note is historical; its horizontal avoidance is superseded
by the 0.3.17 rule above.

The 0.3.16 source keeps the floating palette clear of the upper-right page
capsule, lower-left history/undo controls and lower-right zoom/view controls.
Placement uses their actual widget bounds plus a small gap. The lower groups
keep their reserved space while automatically hidden. Viewport, font and page
count changes refresh this constraint without replacing the saved edge anchor,
vertical ratio or requested height. This is the project's own interaction rule.
Cloud compilation and packaging are pending at source preparation time. No
installation, application launch or test is performed on the recipient's PC;
actual spacing, cramped-window behavior and input remain to be accepted.

The 0.3.15 source positions the floating vertical palette relative to the reading
viewport. A deliberate move remembers the nearer left or right edge and its gap
in logical pixels; the vertical position is a ratio of the available travel space.
Window resizing reflows the palette using those values. A temporarily small
viewport can limit its displayed position and height without replacing the saved
placement. Settings v12 preserves docking separately and migrates older pixel
coordinates when the reading viewport is available. Cloud compilation and
packaging are pending at source preparation time. No installation, application
launch or test is performed on the recipient's PC; actual input and resize
behavior remain subject to user acceptance.

The 0.3.14 source corrects the blank upper-right page field. It uses an independent
text field with integer validation instead of a styled NoButtons spin box, whose
internal edit area can collapse under the pinned Qt style implementation. Digit
width, centered text and a theme-aware opaque group keep the current page and
overview entry visible. Refreshes preserve an active input draft and commit it
separately from display updates. Cloud compilation and packaging are pending at
source preparation time. No installation, application launch or test is performed
on the recipient's PC; actual display and input acceptance remain pending.

The 0.3.13 source removes the large top and bottom resize-icon rows from the
floating palette. When it is unlocked and floating, drag its top or bottom edge
directly to change the height. Locked palettes cannot be resized, and docked
palettes keep the full height of their side strip. The bottom movement handle
and existing PDF commands and document formats are retained. At source
preparation time, cloud compilation and packaging are pending. No software is
installed, application started or test run on the recipient's PC.

The 0.3.12 source corrects icon sizing and alignment across the sidebar, floating
palette and bottom controls. Vector glyphs use a common visual scale and adapt
to high-DPI rendering. Favorite point-size badges are laid out separately from
their glyphs. Existing tool behavior and saved document formats are unchanged.
At source preparation time, cloud compilation and packaging are pending. The
recipient's PC is not used to install, start or test this revision.

Pan keeps a hand icon; Mouse and Touch Follow Tool uses a mouse icon, and palette
pinning shows a toolbar with a pin. Edge docking is restored: unlock the palette,
drag toward a reading-area edge, and release on the preview to occupy the left or
right side without covering the PDF. Drag the unlocked move handle out to float
again. Dock side and the separate floating geometry are saved in settings v11.
Pen settings explain the default pressure response and the independent settings
of saved presets. A button opens Windows Pen & Windows Ink settings only when
clicked. Custom pressure curves, device calibration, tilt and prediction are not
implemented by this revision. Bundled Lucide SVGs keep their own full notices.

The 0.3.11 source adopts the approved compact native layout: a narrow left rail,
a floating favorites palette, and separate bottom-corner history and zoom controls.
Pan and Select stay at the top of the palette, favorites scroll in the middle,
and the bottom + opens one tool/options picker with Add to Toolbar and Use.
Favorite icons show their color and applicable point size, with an options entry
for the selected preset. Unlock the palette from the left rail to move it or
resize its height from its edges. Locking hides its movement and resizing handles.
Its position, height and lock state are remembered. The settings gear opens the
categorized application settings. Bottom controls default to hiding after 3 seconds
of inactivity, adjustable from 1 to 30 seconds in Settings, and remain visible
during interaction. Cloud compilation and packaging of this revision are pending
at source preparation time. The application is not installed, started or tested
on the recipient's PC. Large-document work remains deferred. Earlier version
entries below retain their historical control placements.

0.3.10 adds a native annotation sidebar with page and kind filters and navigation
to an annotation. Select and Erase expose the text-review inclusion setting in
their toolbar. Page previews reuse suitable reading images and schedule visible
thumbnails without a fixed wait after each result.

0.3.9 adds editable lines, arrows, rectangles and ellipses with outline styles,
optional fills for rectangles and ellipses, and favorites. Shapes and ink can
move, scale and rotate together. Text boxes and shapes can be cut, copied and
pasted in the same PDF. Settings control whether Select and Erase include text
review marks. PDFs with ProperNotes shapes use native editing format v5.

0.3.8 adds proportional scaling and rotation for selected pen and freehand
highlighter strokes. Cut, copy and paste work across pages of the same open PDF,
with on-screen buttons and keyboard shortcuts. The floating favorites bar can be
pinned at a position restored on restart.

0.3.7 fixes canvas input routing. With Mouse & Touch Follow Tool off, a mouse or
single finger can pan, manually select text, or select and move existing annotations.
Drawing, erasing and automatic review marks still follow the pen.

0.3.6 adds an in-place style editor for a selected pen or freehand highlighter stroke.
Change color, width and opacity in one undoable edit, and reopen the saved PDF to
continue editing. The four text review tools can be activated from favorites and
used continuously or for a single completed mark.

0.3.5 adds Freehand Highlighter, a separate tool for drawing directly on PDF pages,
including scans. Save color, width and opacity as a favorite. Strokes support
undo, redo and editing after saving and reopening the PDF. See PORTABLE.md for the controls.

In 0.3.4, mixed text selections can mark supported glyphs and report skipped
glyphs. Copy retains the whole selection. A mark uses one undo step. The favorites
bar has a close button and follows the main window when minimized or closed.

The 0.3.3 source improves visible-page raster resolution on high-DPI displays.
It also accepts review geometry for more horizontal text, including synthetic
italics, clipped glyphs and Type 3 fonts with reliable metrics. The text selection
strip exposes each review action and reports why a mark could not be applied.

The 0.3.2 source adds selection and copying from the existing PDF text layer,
page-by-page literal search with cancellation and jump-to-result, and Highlight,
Underline, Squiggly and StrikeOut. Review favorite presets store kind, color and
opacity. Hold Shift while turning the wheel to
pan the PDF horizontally. Ctrl + wheel zooms. See PORTABLE.md for the controls.

The source for `0.3.1-native-preview.1` integrates up to 32 horizontal document tabs,
with independent unsaved content, editing/view histories and reading positions. Closing
a tab or exiting checks unsaved documents individually; a cancelled or unsuccessful
save keeps the tab. Save As must not overwrite another tab's file, including an unloaded
session placeholder. Loaded background tabs retain independent backup revisions and schedules.

Workspace metadata supports 100 recent files, 256 reading records, a 4MiB metadata
limit and approximately 650ms coalesced writes. Startup tab restoration defaults on and
can be disabled. It restores tab order, the active tab and reading state through lazy
placeholders; missing or inaccessible files remain retryable. Loading reads the current
disk PDF. Session metadata contains no PDF content, unsaved ink or undo stack; a previous
unsaved-state marker prompts checking backups. Removing recent entries does not delete
PDFs, backups or the reading/session registry.

One compact favorites bar supports the five existing tools: Pen, Eraser,
Pan, Select/Move and Text Box. Tool/style snapshots support create, edit, duplicate,
delete, drag reorder, collapse, left/right docking and floating, with small icons and
a project limit of 128 presets.
Preset editing is separate from tool defaults and selected-object editing; activating a
preset configures subsequent operations. Multiple bars and presets for tools not yet
migrated remain later work. Compilation status is recorded in each artifact's provenance;
application startup, tests and runtime acceptance have not been performed.

The 0.3.0 source adds four reading layouts (single/facing, paged/continuous), fit
width/page/height, independent view back/forward, full-screen resizable page previews,
document-wide session undo/redo, whole/partial erasure, selection/movement and editable
plain-text boxes. The pen has pressure enable/sensitivity, color, width and independent
opacity. Creation/erasure tools have remembered persistent/single-use modes; successful
single use returns to the previous persistent tool. Flipping a supported pen to its
eraser end temporarily uses the chosen eraser mode and preserves the selected tool.

The mouse-and-touch annotation switch starts off. Pen input uses its selected tool.
Mouse-left and single-finger input support panning, manual text selection and moving
selected annotations. Turning the switch on lets those inputs follow the selected tool.
Two fingers browse, and pen contact suppresses canvas touch.
Ctrl+wheel zooms the document, or changes thumbnail size inside the full-screen preview.
These are this project's confirmed interaction rules, not a claim that every Drawboard
setting has been independently verified.

Native editing data is now version 2 for ink and text boxes. Version 1 native ink remains
editable with its original pressure interpretation. Text-box appearances are rasterized
with alpha for other readers, while plain Unicode text and geometry stay editable here.
No font files are bundled; a missing font may change the editing overlay's fallback.
Undo/redo and view histories are bounded session state and are not saved into the PDF.
Actual startup, device response, file round trips and failure recovery remain untested.

This separate native prototype uses Qt 6.11.3 and PDF4QT 1.7.0.0. It targets ordinary PDFs with the reading and basic-annotation features described above, saving one PDF and recovering editable native annotations after reopening. Mouse/touch annotation provides a constant-pressure fallback when enabled. PDF rendering and saving are serialized on a worker thread; the live overlay is separate.

The toolbar exposes Pen, Eraser, Pan, Select/Move and Text Box tools. Input routing and single-use behavior follow the user-confirmed application policy. Device, palm-rejection, latency and PDF compatibility acceptance remain unperformed. This is not a port of every feature from the previous preview.

Native edit data is versioned inside the PDF with standard Ink, FreeText and text review annotations and their appearances. Files containing this build's text review marks use native schema v3. The app continues to read native v1 and v2. The older web preview uses a separate format and opens under overwrite protection.

The 0.2.1 preview adds native settings for system/light/dark theme, page-sidebar visibility/width and the current pen style. Preferences are stored separately from PDF content in `propernotes-native-settings.json` beside the program. Corrupt, future or externally changed settings are not silently overwritten. Local recovery backups default to `Backups` beside the program, every 5 minutes after content changes, retaining 10 copies per PDF. Count 0 stops new backups and preserves existing copies. Registered old directories remain manageable after a directory change; migration is optional. The manager supports current/selected/all PDF cleanup and verified restoration to a separate PDF. Backup success never marks the current document as saved. Legacy web-preview backup catalogs are not imported by this native catalog.

Large-document capacity is not yet established. The current input/output guard remains 512MiB; [the design record](LARGE-DOCUMENTS.md) explains why page caching alone cannot establish 1GB support.

Use `Start-ProperNotes.cmd` only in a complete compiled portable package. This program does not need WebView2, Node.js or a local Qt SDK. Build prerequisites and downloads are restricted to the GitHub-hosted build recipe under `cloud`; normal startup never builds or installs them. Consult packaged provenance and validation records for actual compilation and acceptance status. The application and tests are not launched by the recipe.

Original code is GPL-3.0-only; original explanatory documentation is CC BY-SA 4.0. Third-party terms, source and notices are preserved separately. See COPYRIGHT.md and the packaged licenses.

## Traditional Chinese (zh-TC)

0.3.34 可在目錄中右鍵點選書籤, 輸入新的目標頁碼或使用目前頁面. 標題和層級保持不變, 可復原、重做並儲存至 PDF.

可在「編輯」新增頁面便箋或全選目前頁的批註, 在批註清單依鎖定狀態篩選. 收藏工具列可摺疊為頁邊按鈕. 專注閱讀 (F9) 與全螢幕 (F11) 可分開切換.

閱讀設定可選滾輪與中鍵操作、縮放中心、鎖定縮放和顯示批註. 筆的設定新增平滑度和書寫預覽方式, 只影響新筆跡. 57 項操作各可設定最多 3 個快捷鍵, 可查看衝突和還原預設值. 便箋、粗體或斜體文字使用原生編輯資料 v7. 若仍需用舊版編輯, 請先保留原檔.

0.3.33 在閱讀器退出時一併收起浮動面板。點選 PDF 連結可開啟網頁、跳到文件內的位置、複製網址或顯示文字，也可修正目標。修正可復原、重做並儲存。

0.3.32 在導覽面板頂列按右鍵，可依名稱選擇目錄、頁面或批註。拖曳分頁或整組時，面板內容的預覽會跟隨滑鼠，維持按下時的位置。

0.3.31 導覽分頁與右側按鈕在同一列垂直置中，頂列共用底色和下邊線。
面板可繼續縮窄，預設停靠寬度最低可設為 80 個邏輯像素。

0.3.30 將導覽分頁移到頂列，與視窗按鈕共用一列。拖分頁可移動單一欄目，拖旁邊空白處可移動整組。

0.3.29 拖動導覽面板合併為分頁時會預覽放開後的結果。拖動收藏工具列邊緣或在設定中調整尺寸，圖示會一起縮放。書籤未指定縮放時預設為「適合頁面」。

0.3.28 引入書籤縮放選項，支援沿用目前倍率、自訂百分比、適合頁面、適合寬度及適合高度。

0.3.27 可點選歷史條目，一次復原或重做到該步，或直接跳到所選視角。新增的目錄書籤會保存頁內位置、縮放與佈局。目錄、頁面、批注各有圖示，可以浮動、合成分頁或上下排列。頁面縮圖隨欄寬調整，使用小數字頁碼，加頁鈕位於最後一張縮圖下方。實際互動及 Surface 操作待驗收。

0.3.26 可在目前分頁按右鍵查看復原或重做的操作，也可在視角上一個或下一個按鈕上按右鍵查看跳轉位置。下一步列在最前面。「設定 → 閱讀與會話」可分別調整每份文件的上限，預設為 100 步編輯操作與 50 個視角位置。

0.3.25 在新版便攜目錄首次開啟時，沿用同一父目錄下舊版的應用程式設定，包括預設紙張、隱藏時間、筆壓、外觀、閱讀、工具收藏和備份偏好。啟動時恢復標籤的開關也會沿用。

0.3.24 將加頁按鈕放在最後一頁縮圖下方，隨側欄與全螢幕縮圖捲動。全螢幕預覽的末列頁碼與按鈕之間留有空間。套索可從工具庫直接使用或加入收藏。新版首次開啟可沿用同一父目錄下舊版的收藏。

0.3.23 以一個圖示開啟或收起導航側欄，目錄、頁面與批注在側欄內切換。頁面側欄與全螢幕預覽提供加頁按鈕，末列頁碼下方留有較多空間。批注支援矩形框選與自由套索。

0.3.22 在側欄加入可編輯的 PDF 目錄，支援拖曳調整順序與層級。從頁面縮圖右鍵可插頁、改紙張、刪頁，末頁下方「＋」按預設紙張直接加頁。目錄、頁面和批注共用復原與重做。

0.3.21 支援新建空白 PDF、在目前頁後插入空白頁、套用紙張樣式，以及將角落控件的隱藏時間設為 0 秒。

0.3.20 將視角返回／前進放在左上角、復原／重做放在左下角，縮放及視圖控件放在右下角。新設定預設統一空閒 0.5 秒隱藏，取消勾選「統一隱藏時間」後可分組設定。

0.3.19 修正「展開頁面」的像素捲動，最後一列頁碼下方留出空間，並依實際排列載入縮圖。選區操作列加入背景和「刪除」。僅選取鎖定批注時顯示可用的複製及解鎖操作。收藏工具列的右鍵選單提供垂直、水平及四邊停靠。上、下停靠採水平排列，左、右停靠採垂直排列。解除固定後，拖動時會預覽目標邊。

0.3.18 可在選取批注後鎖定、解鎖及修改適用外觀。鎖定的批注仍可選取和複製。混選時只修改符合條件且未鎖定的物件。文字框可與可移動批注一同等比縮放和旋轉，審閱標記仍定位在原文字上。鎖定和變換可復原，並隨 PDF 儲存。操作見[便攜版指南](PORTABLE.md)。

0.3.17 源碼修正垂直工具框的角落避讓：保留使用者選定的水平位置及左右錨點，只在同一水平位置縮短工具框高度，並按需要最小幅度調整上下位置。中間收藏區捲動，圖示寬度和觸控尺寸維持固定；使用者仍可從解鎖把手或鍵盤自行左右移動。被動調整保留保存的錨點、垂直比例和要求高度；同一水平位置放不下固定控件及最小收藏區時暫時隱藏，空間恢復後自動顯示。此規則取代 0.3.16 的自動水平移位。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試，實際操作仍待驗收。

設定另提供垂直（預設）／水平工具框，兩種方向獨立記住位置及長度。水平工具框高度固定為 80 邏輯像素，按較近的上／下邊間距及左右可移動空間比例定位；避讓保留上下位置，只調整水平範圍和長度。收藏區左右捲動，直接拖動透明左／右邊緣調整長度，可在閱讀區上／下邊停靠，對應垂直工具框的左／右停靠。設定 v13 將舊配置遷移為垂直，圖示及觸控尺寸固定。這些是本專案規則，編譯與實際輸入仍待驗收。

下方 0.3.16 說明為歷史紀錄，其水平避讓由上述 0.3.17 規則取代。

0.3.16 源碼讓懸浮工具框避開右上頁碼框、左下視角歷史／復原及右下縮放／視圖控件，按實際控件邊界加小間距計算；底角控件自動隱藏時仍保留其空間。閱讀區、字體和頁數變化會重新計算避讓，不覆寫已保存的邊緣錨點、垂直比例及要求高度。這是本專案的操作規則。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試，實際間距、狹小視窗及輸入仍待驗收。

0.3.15 源碼改為相對閱讀區定位垂直懸浮工具框。主動移動後記住較近的左／右邊及邏輯像素間距，上下位置按可移動空間的比例保存；視窗縮放時依此重新排放。閱讀區暫時變小只限制顯示位置和高度，不覆寫已保存的定位。設定 v12 獨立保留停靠資訊，舊像素座標待閱讀區可用後遷移。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試，實際輸入和視窗縮放仍待驗收。

0.3.14 源碼修正右上頁碼空白框，改用整數校驗的獨立文字輸入框，避開目前 Qt 自訂樣式與 NoButtons 數字框導致內部編輯區過窄的問題。頁數字寬、文字居中及不透明主題背景明確設定，刷新時保留正在輸入的草稿，提交與顯示更新分開處理。源碼準備時仍待雲端編譯及打包，沒有在使用者 PC 安裝、啟動應用或執行測試，實際顯示和輸入仍待驗收。

0.3.13 源碼移除浮動工具框上下兩排大型拉伸圖示，解鎖且懸浮時可直接拖動上、下邊緣調整高度。鎖定時不能拉伸，停靠時維持側欄整高。底部移動把手、原有 PDF 操作及文件格式保留。源碼準備時仍待雲端編譯及打包，不在使用者 PC 安裝、啟動應用或執行測試。

0.3.12 源碼修正側邊欄、浮動工具框與底角控件的圖示大小及對齊，向量圖形採統一的視覺尺寸並適應高 DPI，收藏的 pt 角標與圖形分開排版。平移保留手形，跟隨工具使用滑鼠圖示，固定使用工具欄與圖釘圖示。恢復靠左右邊緣預覽、釋放停靠及解鎖後拖出懸浮，側欄留出版面空間，設定 v11 記住停靠側與獨立懸浮位置。筆設定說明預設筆與收藏的獨立壓感，並加入點擊後開啟 Windows 筆設定的入口。自訂曲線、校準、傾斜及預測尚未接入。Lucide 素材保留原授權通知。PDF 儲存格式保持原有邏輯。源碼準備時仍待雲端編譯及打包，不在使用者 PC 安裝、啟動或測試。

0.3.11 源碼採用已確認的精簡原生版面，包含左側窄邊欄、浮動收藏工具框，以及分置底角的歷史與縮放控件。平移和框選固定在工具框頂部，收藏區可用滾輪或手指捲動，底部「＋」統一開啟工具與選項，提供「加入工具欄」和「使用」。預設圖示反映顏色與適用的 pt 數值，選中後可開啟選項。從左側解除固定後可移動工具框或拖動邊緣調整高度，鎖定時隱藏移動及調高把手，位置、高度和鎖定狀態會保留。齒輪開啟分類軟體設定，底角控件預設空閒 3 秒隱藏，可在設定調整為 1 至 30 秒，操作期間保持顯示。此修訂在源碼準備時仍待雲端編譯與打包，不在使用者 PC 安裝、啟動或測試。大文件優化繼續留待後續，下方舊版條目保留當時的控件位置。

0.3.10 新增批注側欄，可按頁面範圍及類型篩選，點選批注可定位。框選和橡皮的工具列加入「包含正文標記」設定。頁面預覽會重用適用的閱讀圖像，依可見範圍排程，完成一張後接續處理。

0.3.9 新增可編輯的直線、箭頭、矩形和橢圓，支援線條樣式、矩形及橢圓填充與收藏。圖形和筆跡可一起移動、縮放及旋轉，圖形和文字方塊可在同一份 PDF 內跨頁剪貼。設定可控制框選和橡皮是否作用於正文審閱標記。含 ProperNotes 圖形的 PDF 使用原生編輯格式 v5。

0.3.8 可等比縮放及旋轉選取的普通筆跡和自由螢光筆跡。按鈕及快捷鍵可在同一份開啟的 PDF 內跨頁剪貼。浮動收藏欄可以固定，重新開啟程式後會恢復位置和固定狀態。

0.3.7 修正畫布輸入。關閉「鼠标与手跟随工具」時，滑鼠和單指可平移、手動選字、框選或移動既有批注。繪製、擦除和自動審閱仍由筆操作。

0.3.6 可就地編輯選取的普通筆跡或自由螢光筆跡。顏色、粗細和不透明度可一次套用並復原，儲存後可重新開啟 PDF 繼續編輯。四種正文審閱工具可從收藏啟用，支援持續或單次使用。

0.3.5 新增獨立的自由螢光筆，可直接在 PDF 頁面上劃線，掃描頁也能使用。顏色、粗細和不透明度可收藏。筆跡可復原、重做，儲存後重新開啟 PDF 仍可編輯。操作見 PORTABLE.md。

0.3.4 在混合選區中為有可靠座標的正文加標記，並顯示略過數量。複製保留整段選字，一次標記可一併撤銷。
收藏欄有獨立關閉按鈕，主視窗最小化或關閉時，浮動收藏欄也會隱藏。

0.3.3 依螢幕像素密度改善可見頁面的渲染清晰度。審閱支援更多橫排文字，包含模擬斜體、
頁邊裁切字形和具有可靠字寬的 Type 3 字型。選字工具列顯示四種標記及套用結果。

0.3.2 源碼加入 PDF 既有文字的拖選、複製、逐頁搜尋與結果跳轉，以及高亮、
底線、波浪線和刪除線。審閱收藏儲存類型、顏色及不透明度。
正文 Shift + 滾輪左右平移，Ctrl + 滾輪縮放。含本版審閱標記的 PDF 使用原生格式 v3，仍可讀原生 v1/v2。

`0.3.1-native-preview.1` 源碼已接入最多 32 個橫向文件標籤, 各自保留未儲存內容、
編輯/視角歷史及閱讀位置. 關閉標籤或退出時逐一確認未儲存文件, 取消或儲存失敗
保留標籤; 另存不得覆蓋其他標籤的文件, 包含尚未載入的會話佔位標籤.
已載入的背景標籤分別保留備份修訂及排程.

工作區上限為 100 筆最近文件、256 筆閱讀記錄及 4MiB 中繼資料, 約 650ms 合併寫入.
啟動恢復預設開啟且可關閉, 透過按需載入的佔位標籤恢復順序、活動標籤及閱讀狀態;
缺失或無權存取的文件保留重試. 載入讀取目前磁碟 PDF, 會話不含 PDF 正文、未儲存
墨跡或撤銷棧; 上次未儲存標記提示核對備份. 清理最近列表不刪 PDF、備份或閱讀/會話登記.

單一小圖示收藏欄已接入筆、橡皮、平移、框選/移動及文字框五種現有工具的樣式快照,
支援新增、編輯、複製、刪除、拖排、折疊、左右停靠及浮動, 專案上限 128 預設. 編輯收藏、工具預設及
已選物件分開, 點擊收藏才設定後續操作. 多收藏欄及尚未遷入工具的預設仍列後續.
編譯狀態以各構件的 provenance 為準; 應用尚未啟動、測試或實際驗收.

0.3.0 原生源碼增加單/雙頁及連續/分頁閱讀、適寬/適頁/適高、獨立視角歷史、
真正全螢幕且可調尺寸的縮圖、整文件會話撤銷/重做、整筆/局部擦除、框選移動及
純文字框. 筆有壓感開關/靈敏度、顏色/粗細/透明度, 工具持續/單次設定可記憶.
滑鼠與觸摸跟隨工具開關預設關閉。筆使用所選工具，滑鼠左鍵與單指可平移、手動選字及框選移動。開啟後
兩者也使用所選工具。兩指可瀏覽，筆接觸時抑制畫布觸摸。Ctrl+滾輪分別調整
正文倍率或全螢幕縮圖尺寸. 這是本專案確認規則, 不宣稱全部 Drawboard 邏輯已核實.
原生資料 v2 保存墨跡及文字框, 舊原生 v1 墨跡可編輯. 文字外觀含 alpha 點陣圖,
Unicode 原文仍可編輯; 不打包字型, 缺字型時編輯覆蓋層可能回退. 歷史不寫入 PDF.
目前只有源碼/構建交付流程, 啟動、裝置、檔案往返和異常恢復仍待驗收.

此獨立原生原型使用 Qt 6.11.3 與 PDF4QT 1.7.0.0, 提供上述閱讀/基礎批注範圍及單 PDF 儲存重開編輯. 啟用批注後的滑鼠/觸摸採固定壓力. PDF 渲染及儲存於工作執行緒串行處理, 即時覆蓋層分開.

工具欄提供筆、橡皮、平移、框選/移動與文字框, 輸入及單次模式按使用者確認規則實作. 裝置、防誤觸、延遲和 PDF 相容性尚未驗收, 亦未移植前版全部功能.

原生編輯資料與標準批注外觀一起存在 PDF 中, 不需要旁邊的工程檔. 舊 Web 版 v1-v4、未知或不一致的資料禁止覆蓋; 完整舊 Web 格式遷移另行安排. 原生 v1 墨跡可編輯.

0.2.1 增加原生設定及偏好記憶: 跟隨系統/淺/深主題、頁面側欄顯隱/寬度和目前筆色/粗細. 設定檔為程式旁的 `propernotes-native-settings.json`, 不含 PDF 正文; 損壞、未來版本或外部改動不靜默覆蓋. 本地備份預設程式根目錄 `Backups`, 每 5 分鐘內容變動才新增, 每 PDF 保留 10 份; 數量 0 停新增並保留舊份. 目錄變更預設不遷移, 舊登記目錄仍可管理, 可另選遷移. 管理器可清理目前/勾選/全部 PDF 備份, 校驗後另存恢復副本. 備份不替代普通儲存, 舊 Web 版目錄格式暫不匯入. 目前仍限制 512MiB, 1GB 級改造見 LARGE-DOCUMENTS.md, 尚未驗收.

完整便攜包以 `Start-ProperNotes.cmd` 啟動, 不需要 WebView2、Node.js 或本機 Qt SDK. 依賴下載及構建只在 GitHub 託管流程執行, 普通啟動不構建或安裝. 實際編譯及驗收範圍見包內紀錄; 構建流程不啟動應用或測試. 原創程式 GPL-3.0-only, 原創說明 CC BY-SA 4.0, 第三方保留原條款.

## Simplified Chinese (zh-SC)

0.3.34 可在目录中右键点击书签, 输入新的目标页码或使用当前页. 标题和层级保持不变, 可撤销、重做并保存到 PDF.

可在「编辑」新增页面便笺或全选当前页批注, 在批注列表按锁定状态筛选. 收藏工具栏可折叠为页边按钮. 专注阅读 (F9) 与全屏 (F11) 可分开切换.

阅读设置可选滚轮与中键操作、缩放中心、锁定缩放和显示批注. 笔的设置新增平滑度和书写预览方式, 只影响新笔迹. 57 项操作各可设置最多 3 个快捷键, 可查看冲突和恢复默认. 便笺、粗体或斜体文字使用原生编辑数据 v7. 若仍需用旧版编辑, 请先保留原文件.

0.3.33 在阅读器退出时一并收起悬浮面板。点选 PDF 超链接可打开网页、跳到文档内的位置、复制网址或显示文字，也可修正目标。修正可撤销、重做并保存。

0.3.32 在导航面板顶栏点右键，可按名称选择目录、页面或批注。拖动标签或整组时，面板内容的预览会跟随鼠标，保持按下时的抓取位置。

0.3.31 导航标签与右侧按钮在同一行垂直居中，顶栏共用底色和下边线。
面板可以继续缩窄，默认停靠宽度最低可设为 80 个逻辑像素。

0.3.30 将导航标签移到顶栏，与窗口按钮共用一行。拖标签可移动单个栏目，拖旁边空白处可移动整组。

0.3.29 拖动导航面板合并为标签时会预览松开后的结果。拖动收藏工具栏边缘或在设置中调整尺寸，图标会一起缩放。书签未指定缩放时默认为「适合页面」。

0.3.28 引入书签缩放选项，支持保持当前倍率、自定义百分比、适合页面、适合宽度及适合高度。

0.3.27 可以点击历史条目，一次撤销或重做到该步，或直接跳到选定的视角。新加的目录书签会保存页内位置、缩放和布局。目录、页面、批注各有图标，可以悬浮、合成标签或上下排列。页面缩略图随栏宽调整，使用小数字页码，加页按钮位于最后一张缩略图下方。实际交互和 Surface 操作待验收。

0.3.26 可在当前标签页右键查看撤销或重做的操作，也可右键点击视角后退或前进按钮查看跳转位置。下一步排在最前面。「设置 → 阅读与会话」可分别调整每份文档的上限，默认为 100 步编辑操作和 50 个视角位置。

0.3.25 在新版便携目录首次打开时，沿用同一父目录下旧版的应用设置，包括默认纸张、隐藏时间、笔压、外观、阅读、工具收藏和备份偏好。启动时恢复标签的开关也会沿用。

0.3.24 把加页按钮放在最后一页缩略图下方，跟着侧栏和全屏的缩略图一起滚动。全屏预览的末排页码和按钮之间留有空白。套索可从工具库直接使用或加入收藏。新版首次打开可沿用同一父目录下旧版的收藏。

0.3.23 用一个图标打开或收起导航侧栏，目录、页面和批注在侧栏内切换。页面侧栏与全屏预览提供加页按钮，末排页码下方留有更多空间。批注支持矩形框选和自由套索。

0.3.22 在侧栏加入可编辑的 PDF 目录，支持拖动调整顺序和层级。页面缩略图右键可插页、改纸张、删页，末页下方「＋」按默认纸张直接加页。目录、页面和批注共用撤销与重做。

0.3.21 支持新建空白 PDF、在当前页后插入空白页、应用纸张样式，以及将角落控件的隐藏时间设为 0 秒。

0.3.20 将视角返回／前进放在左上角、撤销／重做放在左下角，缩放和视图控件放在右下角。新配置默认统一空闲 0.5 秒隐藏，取消勾选「统一隐藏时间」后可分组设置。

0.3.19 修正「展开页面」的像素滚动，最后一排页码下方留出空间，并按实际排列加载缩略图。选区操作条加入背景和「删除」。仅选中锁定批注时显示可用的复制和解锁操作。收藏工具栏右键菜单提供垂直、水平和四边停靠。上、下停靠采用水平排列，左、右停靠采用垂直排列。解除固定后，拖动时会预览目标边。

0.3.18 可在选中批注后锁定、解锁及修改适用外观。锁定的批注仍可选中和复制。混选时只修改符合条件且未锁定的对象。文字框可与可移动批注一起等比缩放和旋转，审阅标记仍定位在原文字上。锁定和变换可撤销，并随 PDF 保存。操作见[便携版指南](PORTABLE.md)。

0.3.17 源码修正垂直工具框的角落避让：保留用户选定的水平位置和左右锚点，只在同一水平位置缩短工具框高度，并按需要最小幅度调整上下位置。中间收藏区滚动，图标宽度和触控尺寸保持固定；用户仍可从解锁把手或键盘自行左右移动。被动调整保留保存的锚点、垂直比例和要求高度；同一水平位置放不下固定控件和最小收藏区时暂时隐藏，空间恢复后自动显示。这条规则取代 0.3.16 的自动水平移位。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试，实际操作仍待验收。

设置另提供垂直（默认）／水平工具框，两种方向独立记住位置和长度。水平工具框高度固定为 80 逻辑像素，按较近的上／下边间距和左右可移动空间比例定位；避让保留上下位置，只调整水平范围和长度。收藏区左右滚动，直接拖动透明左／右边缘调整长度，可在阅读区上／下边停靠，对应垂直工具框的左／右停靠。设置 v13 将旧配置迁移为垂直，图标和触控尺寸固定。这些是本项目规则，编译和实际输入仍待验收。

下方 0.3.16 说明是历史记录，其水平避让由上述 0.3.17 规则取代。

0.3.16 源码让悬浮工具框避开右上页码框、左下视角历史／撤销和右下缩放／视图控件，按实际控件边界加小间距计算；底角控件自动隐藏时仍保留其空间。阅读区、字体和页数变化会重新计算避让，不覆盖已保存的边缘锚点、垂直比例和要求高度。这是本项目的操作规则。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试，实际间距、狭小窗口和输入仍待验收。

0.3.15 源码改为相对阅读区定位垂直悬浮工具框。主动移动后记住较近的左／右边和逻辑像素间距，上下位置按可移动空间的比例保存；窗口缩放时依此重新摆放。阅读区暂时变小只限制显示位置和高度，不覆盖已保存的定位。设置 v12 独立保留停靠信息，旧像素坐标待阅读区可用后迁移。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试，实际输入和窗口缩放仍待验收。

0.3.14 源码修正右上页码空白框，改用整数校验的独立文字输入框，避开当前 Qt 自定义样式与 NoButtons 数字框导致内部编辑区过窄的问题。页数字宽、文字居中和不透明主题背景明确设置，刷新时保留正在输入的草稿，提交与显示更新分开处理。源码准备时仍待云端编译和打包，没有在用户 PC 安装、启动应用或运行测试，实际显示和输入仍待验收。

0.3.13 源码移除浮动工具框上下两排大型拉伸图标，解锁且悬浮时可直接拖动上、下边缘调整高度。锁定时不能拉伸，停靠时保持侧栏整高。底部移动把手、原有 PDF 操作和文档格式保留。源码准备时仍待云端编译和打包，不在用户 PC 安装、启动应用或运行测试。

0.3.12 源码修正侧边栏、浮动工具框与底角控件的图标大小和对齐，矢量图形采用统一的视觉尺寸并适应高 DPI，收藏的 pt 角标与图形分开排版。平移保留手形，跟随工具使用鼠标图标，固定使用工具栏与图钉图标。恢复靠左右边缘预览、释放停靠和解锁后拖出悬浮，侧栏留出版面空间，设置 v11 记住停靠侧与独立悬浮位置。笔设置说明默认笔和收藏的独立压感，并加入点击后打开 Windows 笔设置的入口。自定义曲线、校准、倾斜和预测尚未接入。Lucide 素材保留原许可通知。PDF 保存格式保持原有逻辑。源码准备时仍待云端编译和打包，不在用户 PC 安装、启动或测试。

0.3.11 源码采用已确认的紧凑原生布局，包含左侧窄边栏、浮动收藏工具框，以及分置底角的历史和缩放控件。平移和框选固定在工具框顶部，收藏区可用滚轮或手指滚动，底部「＋」统一打开工具与选项，提供「加入工具栏」和「使用」。预设图标反映颜色和适用的 pt 数值，选中后可打开选项。从左侧解除固定后可移动工具框或拖动边缘调整高度，锁定时隐藏移动和调高把手，位置、高度和锁定状态会保留。齿轮打开分类软件设置，底角控件默认空闲 3 秒隐藏，可在设置调整为 1 至 30 秒，操作期间保持显示。此修订在源码准备时仍待云端编译和打包，不在用户 PC 安装、启动或测试。大文件优化继续留待后续，下方旧版条目保留当时的控件位置。

0.3.10 新增批注侧栏，可按页面范围和类型筛选，点击批注可定位。框选和橡皮的工具栏加入「包含正文标记」设置。页面预览会复用适用的阅读图像，按可见范围排队，完成一张后接着处理。

0.3.9 新增可编辑的直线、箭头、矩形和椭圆，支持线条样式、矩形及椭圆填充和收藏。形状和笔迹可一起移动、缩放和旋转，形状和文字框可在同一份 PDF 内跨页剪贴。设置可控制框选和橡皮是否作用于正文审阅标记。含 ProperNotes 形状的 PDF 使用原生编辑格式 v5。

0.3.8 可等比缩放及旋转选中的普通笔迹和自由荧光笔迹。按钮及快捷键可在同一份已打开的 PDF 内跨页剪贴。浮动收藏栏可以固定，重启后恢复位置和固定状态。

0.3.7 修复画布输入。关闭「鼠标与手跟随工具」时，鼠标和单指可平移、手动选字、框选或移动已有批注。绘写、擦除和自动审阅仍由笔操作。

0.3.6 可就地编辑选中的普通笔迹或自由荧光笔迹。颜色、粗细和不透明度可一次应用并撤销，保存后可重新打开 PDF 继续编辑。四种正文审阅工具可从收藏启用，支持持续或单次使用。

0.3.5 新增独立的自由荧光笔，可直接在 PDF 页面上划线，扫描页也能使用。颜色、粗细和不透明度可收藏。笔迹可撤销、重做，保存后重新打开 PDF 仍可编辑。操作见 PORTABLE.md。

0.3.4 在混合选区中为有可靠坐标的正文添加标记，并显示跳过数量。复制保留整段选字，一次标记可一并撤销。
收藏栏有独立关闭按钮，主窗口最小化或关闭时，浮动收藏栏也会隐藏。

0.3.3 按屏幕像素密度改善可见页面的渲染清晰度。审阅支持更多横排文字，包括模拟斜体、
页边裁切字形和具有可靠字宽的 Type 3 字体。选字工具栏显示四种标记及应用结果。

0.3.2 源码加入 PDF 既有文字的拖选、复制、逐页搜索与结果跳转，以及高亮、
下划线、波浪线和删除线。审阅收藏保存类型、颜色和不透明度。
正文 Shift + 滚轮左右平移，Ctrl + 滚轮缩放。含本版审阅标记的 PDF 使用原生格式 v3，仍可读原生 v1/v2。

`0.3.1-native-preview.1` 源码已接入最多 32 个横向文档标签, 各自保留未保存内容、
编辑/视角历史及阅读位置. 关闭标签或退出时逐一确认未保存文档, 取消或保存失败
保留标签; 另存不得覆盖其他标签的文件, 包含尚未加载的会话占位标签.
已加载的后台标签分别保留备份修订及调度.

工作区上限为 100 条最近文件、256 条阅读记录及 4MiB 元数据, 约 650ms 合并写入.
启动恢复默认开启且可关闭, 通过按需加载的占位标签恢复顺序、活动标签及阅读状态;
缺失或无权访问的文件保留重试. 加载读取当前磁盘 PDF, 会话不含 PDF 正文、未保存
墨迹或撤销栈; 上次未保存标记提示核对备份. 清理最近列表不删 PDF、备份或阅读/会话登记.

单个小图标收藏栏已接入笔、橡皮、平移、框选/移动及文字框五种现有工具的样式快照,
支持新建、编辑、复制、删除、拖排、折叠、左右停靠及浮动, 项目上限 128 预设. 编辑收藏、工具默认及
已选对象分开, 点击收藏才设置后续操作. 多收藏栏及尚未迁入工具的预设仍列后续.
编译状态以各构件的 provenance 为准; 应用尚未启动、测试或实际验收.

0.3.0 原生源码增加单/双页及连续/分页阅读、适宽/适页/适高、独立视角历史、
真正全屏且可调尺寸的缩略图、整文档会话撤销/重做、整笔/局部擦除、框选移动及
纯文字框. 笔有压感开关/灵敏度、颜色/粗细/透明度, 工具持续/单次设置可记忆.
鼠标与触摸跟随工具开关默认关闭。笔使用所选工具，鼠标左键与单指可平移、手动选字及框选移动。开启后
两者也使用所选工具。两指可浏览，笔接触时抑制画布触摸。Ctrl+滚轮分别调整
正文倍率或全屏缩略图尺寸. 这是本项目确认规则, 不宣称全部 Drawboard 逻辑已核实.
原生数据 v2 保存墨迹及文字框, 旧原生 v1 墨迹可编辑. 文字外观含 alpha 位图,
Unicode 原文仍可编辑; 不打包字体, 缺字体时编辑覆盖层可能回退. 历史不写入 PDF.
目前只有源码/构建交付流程, 启动、设备、文件往返和异常恢复仍待验收.

此独立原生原型使用 Qt 6.11.3 与 PDF4QT 1.7.0.0, 提供上述阅读/基础批注范围及单 PDF 保存重开编辑. 启用批注后的鼠标/触摸采用固定压力. PDF 渲染及保存于工作线程串行处理, 实时覆盖层分开.

工具栏提供笔、橡皮、平移、框选/移动与文字框, 输入及单次模式按用户确认规则实现. 设备、防误触、延迟和 PDF 兼容性尚未验收, 亦未移植前版全部功能.

原生编辑数据与标准批注外观一起存在 PDF 中, 不需要旁边的工程文件. 旧 Web 版 v1-v4、未知或不一致的数据禁止覆盖; 完整旧 Web 格式迁移另行安排. 原生 v1 墨迹可编辑.

0.2.1 增加原生设置及偏好记忆: 跟随系统/浅/深主题、页面侧栏显隐/宽度和当前笔色/粗细. 设置文件为程序旁的 `propernotes-native-settings.json`, 不含 PDF 正文; 损坏、未来版本或外部改动不静默覆盖. 本地备份默认程序根目录 `Backups`, 每 5 分钟内容变化才新增, 每 PDF 保留 10 份; 数量 0 停新增并保留旧份. 目录变更默认不迁移, 旧登记目录仍可管理, 可另选迁移. 管理器可清理当前/勾选/全部 PDF 备份, 校验后另存恢复副本. 备份不替代普通保存, 旧 Web 版目录格式暂不导入. 目前仍限制 512MiB, 1GB 级改造见 LARGE-DOCUMENTS.md, 尚未验收.

完整便携包以 `Start-ProperNotes.cmd` 启动, 不需要 WebView2、Node.js 或本机 Qt SDK. 依赖下载及构建只在 GitHub 托管流程执行, 普通启动不构建或安装. 实际编译及验收范围见包内记录; 构建流程不启动应用或测试. 原创代码 GPL-3.0-only, 原创说明 CC BY-SA 4.0, 第三方保留原条款.
