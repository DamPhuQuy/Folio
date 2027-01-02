# Folio desktop guide

Folio stores notes locally. The same C++ application handles handwriting,
library management, paper templates and export on Linux and Windows.
Folio and its ink benchmark use OpenGL on both platforms. Setting
`QSG_RHI_BACKEND` does not change the graphics API. Headless tests and
package smoke checks can still use Qt Quick's software renderer.

## Build and run

Use CMake 4.3 or newer, a compiler with C++26 mode and Qt 6.12.1 or newer with Quick,
Quick Controls 2, Quick Shapes, Quick Dialogs, Widgets, Concurrent and Qt Test.
Install the SQLite (3.37 or newer), zlib and libzip development packages and
Qt's JPEG image plugin. Qt PDF enables extra export tests that
render the finished document. The commands below run from the
repository root. Use a Qt installation that includes its QML runtime modules.

Use GCC 14+ or Clang 17+ with a standard library that provides `std::stop_token`.
For MSVC, use the latest Visual Studio toolset with `/std:c++latest`.
See the [Qt 6.12 platform requirements](https://doc.qt.io/qt-6/supported-platforms.html)
for supported operating systems.

```sh
cmake -S app -B out/app -DCMAKE_BUILD_TYPE=Release
cmake --build out/app --config Release --parallel 4
./out/app/folio
```

Multi-configuration generators put executables in the `Release` subdirectory.
On Windows the executable is `folio.exe`. The verified desktop build runs on
Linux x86-64 with Qt 6.12.1.

### Install and check a build

On Linux, keep the matching Qt runtime, QML modules and native libraries
installed. To check a private installation from the repository root, run

```sh
cmake --install out/app --config Release --prefix "$PWD/out/stage"
./out/stage/bin/folio --smoke-test
```

The startup check loads the interface and Folio icon, verifies JPEG read and
write support, then saves and reopens a temporary document. On Windows,
CMake deploys Qt when installing the executable.

## Save and reopen notes

This guide covers the standalone document build. Keep v0.1.3 and its
library if you need to return to the old version. Older releases cannot
read the new files. They will only show the edits in the original library.

- Write on the blank canvas. After the first edit, Folio requests a local
  recovery draft. Use **Files and drafts** to return to it. Closing a tab
  or canceling the save dialog keeps the draft. **Discard draft…** previews
  the first saved page and shows the last edit time before deleting all pages.
- Choose **Save** to name a draft and place it in an existing folder.
  **Save As…** changes the active file after verifying the copy. Pick a new
  name. Two documents may have the same name in different folders.
- Folio normally saves after 700 ms of inactivity and periodically while writing. When two pages are visible, it requests an early background save 25 ms after the first edit in a burst. Edits less than 350 ms apart share the usual idle and periodic saves. A page switch still waits for any unsaved changes to reach disk.
  An unfinished stroke waits for pen lift. Use Save to flush now.
- A second window opens the same document read-only. If the original is
  replaced or disappears, keep the window open. Check the status above
  the page, reconnect the drive and retry or save a copy. A recovery
  draft holds the affected page. **View recovery** previews that saved
  page while your unsaved document stays open. It cannot reconstruct other pages on
  a disconnected drive. Use **Save page…** to keep that one page in a
  new document. Reload keeps a saved recovery draft.
- If Folio reports that the document is locked, allow the other operation
  to finish and retry. A lock can temporarily prevent even a read or an export.
- After a crash, open the original with Folio in the same folder as its
  journal. Close normally before copying just the `.folio` file elsewhere.

### Organize notes

Use `Ctrl+B` to browse files, pin folders and open drafts. Pinning the
sidebar reserves space beside the page. Unpinning a folder leaves its
contents on disk. Use `Ctrl+K` to search by name or path. Press `Enter` to
open the first match as soon as the results arrive. Clear the search
with the × in the field or close the sidebar with `Esc`.

Open any document with `Ctrl+O` or pass its path to the executable. A
folder's **New Document** creates a canvas there. Select **Use paper pages**
to create a paged document. `Ctrl+N` starts a new canvas draft.
Use `Ctrl+Tab` or `Ctrl+Shift+Tab` to switch, `Ctrl+W` to close
and `Ctrl+Shift+T` to reopen the last closed file. If a tab's file was
renamed outside Folio, use **Locate…** or open the renamed file with `Ctrl+O`.

Folio saves edits before leaving a tab. When you cycle through tabs that
are already open, **Recent** and the startup document follow the tab you
stop on. Folio waits about a quarter of a second and lets any current
stroke finish before updating these preferences. Closing normally saves
the choice immediately.

### Write on a canvas

Hold `Space` and drag, or drag with the middle mouse button. The pen stays
selected as the canvas moves. Hold `Ctrl` and scroll to zoom at the pointer.
Click the percentage at the bottom left or press `Ctrl+0` to reset zoom.
Choose **Fit all writing** (`Shift+1`) to find your marks again. If the
canvas is empty, this returns to the starting view. Press `F11` for Focus.
The first time you open a canvas, Folio fits all the writing in the window.
After that, each tab remembers its own position and zoom.

The minimap starts visible above the zoom buttons. The outline shows the
part of the canvas in view. Tap a destination, drag the outline or focus
the minimap and use the arrow keys. The overview refreshes after a pause
in writing. The **Minimap** button beside **Fit all writing** toggles it.
Focus hides the map. Paper notes use page thumbnails instead.

Select part of the canvas and press `Shift+2` or choose **Fit selection**
to bring that area into view at up to 400%. Press `Shift+1` for the whole
canvas again.

### Find typed text

Press `Ctrl+F` and type a word or phrase. Folio highlights the first
match on the current canvas or the current paper page. Press `Enter`
for the next match, `Shift+Enter` for the previous one and `Esc` to close.
Search includes shape labels and words that wrap automatically. It ignores
case. Handwritten strokes, pictures and text in a scanned background stay
outside the search. Use `Ctrl+K` to look for a file.

### Organize pages

Choose **New paper note** from the document title menu for a notebook with
pages. Existing paper files open with their previous paper and page order.

Scroll vertically or click the page counter and turn off **Continuous**.
Use the checkboxes in the page grid to select or deselect pages.
Shift-click a thumbnail to extend the range from the first selection.
Select one page to change its paper. Check the page number on the button.
Drag to reorder. Undo applies to edits and page operations across the document.
Moving every page leaves a blank source page. Undoing a transfer restores
the source and leaves the verified copy at the destination to protect later
edits there. If a selection would exhaust undo memory, move fewer pages
at a time. Check both files after an interrupted transfer.

### Bring existing notes across

From the document title menu, choose **Convert old library…** for a
`native.json` or `index.json` library. Choose a destination outside the
source. Use **Import .wcanvas…** for an archive. **Recover file…**
attempts to read a damaged document into a separate copy. Inspect the
report for renamed files, locked images or missing pages before relying
on the result. Keep the source and any previous backups.

### Personalize Folio

Open **Settings** with `Ctrl+,`, from the document menu or
from the file browser. Use `Ctrl+F` inside Settings to search in English or
Vietnamese. For example, type **do day** for brush width. **Changed only**
filters the results to overrides.

- **General** selects how Folio starts. The primary window can continue the last
  document, start blank or restore saved tabs. Background tabs load when
  selected. Opening a file directly takes priority. Reconnect a missing file
  or remove its tab. Drafts remain in the file browser.
- **Appearance** controls the theme, contrast, paper display, tool groups,
  density and interface scale. Try a layout and choose **Keep changes** within
  15 seconds, or allow it to revert. In Focus, tap the bottom handle or
  press `F11` to return. Adaptive Paper changes the display of paper and ink.
  Copies, pictures and exports keep their original colors.
- **Writing** sets defaults for each pen. Use the trial area to check dots,
  short strokes, pressure and the highlighter. Clear it or close Settings to
  discard the marks. Choose **Apply defaults to open tabs** to override their
  current tools. Turn off **Remember last used** to start new tabs from
  your defaults. Width and pressure changes take effect on a new stroke.
- Under **Writing → Pen buttons**, choose **Detect**, hover over the trial
  pad and press a side button. If the pad stays silent, check the tablet
  driver's button mapping. The first button defaults to Eraser and the
  second to Lasso. Choose **Hold** or **Toggle** for Eraser, Lasso or Pan.
  You can also assign Undo, Redo, Switch pens or Off. Switch pens recalls
  the other pen in the last pair you used. A tool change during a stroke
  waits for lift. Undo and Redo only work between strokes. Release Lasso to
  keep the selection, then tap outside it to return to the pen. **Reset
  Pen buttons…** restores just these mappings.
- **Cursor** adjusts hover and pen-down behavior for the mouse and stylus.
  The outline follows the actual tool. A fixed cursor size changes the pointer
  alone. Set the eraser diameter under Writing.
- **Paper** sets paper for new paper notes. Adding a page inherits the current
  paper unless you enable **Always use default paper** or the source uses
  an imported image. **Page paper…** edits an existing page.

Use **Export settings…** to transfer personal choices as JSON. Open **Import…**
on the receiving machine, review the groups and select how to handle duplicate
themes. Select Pen buttons and Calibration explicitly to import them.
File paths, recent documents, backups
and session contents stay on the original machine.

If a custom layout or theme blocks access, launch `folio --safe-mode`.
Open General to restore the last good settings or reset personal choices.
Restart normally. Documents, drafts, history and backup folders are retained.

### Back up and restore

Use **Settings → Storage & Recovery** to choose the default folder and a backup
destination. Local version history and automatic backups are separate.
The default local budget is 2 GiB. Checkpoints are spaced 15 minutes
apart when edits occur. After seven days history keeps one per day
through day 30. Drafts have their own storage. Automatic backup is
opt-in and defaults to seven daily, four weekly and three monthly
restore points. Restore into a different location, open the result and
check it before retiring the original.

**Pages before Cut** lists local recovery copies of individual pages from
documents and drafts. Choose the time and page, then **Restore a copy…**
to recover the page in a separate document. This includes unsaved strokes
and objects hidden under other objects. These files stay in the private
`History/Cuts` folder and are excluded from scheduled backups. Folio protects
the first seven days of cuts. If space runs out, Cut leaves the page intact.

## Change paper

Choose **Page paper…** from the document title menu on a temporary or saved sheet. The page
counter menu also opens the dialog. Choose Letter, Legal, Tabloid or A0–A8,
portrait or landscape, a background color, and optional margin lines. The
patterns include ruled, blank, dots, graph, isometric, math, music and to-do.
**Custom picture** takes a local PNG or JPEG up to 40 MiB and 40 megapixels.
It crops from the center to cover the page.

**Apply** keeps existing ink in place. The editor rejects a smaller sheet
if it would cut off visible work. Undo restores the prior paper. The editor
drops the oldest undo steps when previous paper images exceed 256 MiB.
Imported raster backgrounds are protected from replacement.

A0 and A1 preserve the physical page dimensions in PDF and keep full
vector coordinates. Raster exports use half the document dimensions along
each axis. Full-size imported pages need a supported editable payload and
a non-interlaced 8-bit RGB or RGBA preview. An oversized raster-only page
cannot be opened.

## Insert and edit

- Choose **Insert → Text** (`T`). Tap to type directly on the paper or drag
  to set a fixed width. Tap existing text with the same tool to edit it.
  The width handle reflows the text without changing the font size. You can
  also Tab to the handle and press Left or Right. Choose a color, a size
  in document pixels, bold, italic or underline. Enter adds a line break.
  **Apply text** (`Ctrl+Enter`) saves one edit. **Cancel** (`Esc`) discards
  the draft. If your input method is composing a word, finish or dismiss
  that word first. When the text exceeds the page or the 20,000 UTF-16
  unit limit including automatic line breaks, the draft stays open for
  correction.
- Choose **Line** (`L`), **Arrow**, **Rectangle** (`R`) or **Ellipse** (`O`).
  Drag to draw, or tap for a default size. Use the tool menu to switch
  shapes. Shapes share the Pen color and width. New text uses the Pen color.
  Press `Esc` to go back to the last pen.
- To label a rectangle or ellipse, press `T` and tap inside it. Apply with
  `Ctrl+Enter`. The label wraps to the shape and stays centered. Tap again
  with `T` to edit it. Selecting the label also selects its shape.
- To connect two shapes, drag **Arrow** from near one outline to the
  other. Either end can attach within 12 screen pixels of a rectangle
  or ellipse. Move or resize a shape to adjust its connectors. Moving
  an arrow by itself detaches it. A locked arrow stays in place when a
  connected shape moves.
- Use **Insert → Picture…** for a local PNG or JPEG, or paste an image with
  `Ctrl+V`. The picture appears at the center of the visible
  page. Drag it to move it and use **−** or **+** next to **Delete** to resize.
  The app fits large pictures within 65% of the sheet before storing them.
- **Select** (`S`) lets you tap an item or choose **Box** or **Lasso**.
  Drag a box around the items to include, or draw a freehand loop to
  select writing between nearby lines. The loop closes when you lift
  the pen. A stroke with a sample inside the loop is selected in full.
  Drag the selection to move it, use **Delete** to remove it or press
  `Esc` to clear it.
- **Group** (`Ctrl+G`) keeps selected handwriting, text, pictures and shapes
  together. Selecting any member selects the whole group. Use **Ungroup**
  (`Ctrl+Shift+G`) to separate the members. Labels stay with their shapes.
- **Lock** (`Ctrl+Shift+L`) protects a selection against accidental changes,
  including erasing, cutting and deleting. You can still select and copy it.
  Use the same shortcut to unlock it. Groups and locks are saved with the
  note. Older versions of Folio can ignore these protections.
- **Copy** (`Ctrl+C`) shares the visible parts of the selection as a
  transparent PNG, including on read-only pages. Objects outside the
  selection can still obscure the selected content. **Cut** (`Ctrl+X`)
  also removes the group in one undo step after verifying a local recovery
  copy. If Cut was your last edit in the source, `Ctrl+Z` puts the group back.
- **Paste** (`Ctrl+V`) places the group in the middle of the visible part of
  the page. To choose a position, press **Paste** at the edge of the writing
  area or choose **Insert → Paste**, then tap the page. Press `Esc` to cancel.
  The pasted objects stay selected and retain their groups and locks. A
  pasted arrow connects only to shapes copied with it. Folio moves the
  selection inside the page and scales it down
  only if necessary. A notice shows the scale.
- Editable copies stay in memory while Folio owns the clipboard, including
  when you switch pages or tabs. Copying an image from another application
  replaces the group with a picture. Undo removes a whole paste in one step.
  If pasting fails after Cut, **Return to source page** navigates back without
  undoing any edits. Use **Settings → Storage & Recovery → Pages before Cut**
  to recover a separate copy if you have made other changes.
- Use **−** (×0.8) or **+** (×1.25) beside **Delete** to resize the
  selection together. Stroke widths and text sizes scale with the group.
  Near the page edge the group shifts or stops growing to fit. If an
  item exceeds a size limit, the whole selection stays unchanged.
- With only ink and shapes selected, drag the rotation handle. Hold
  `Shift` or enable **15°** to snap to steps. On the keyboard, Tab to the
  handle and use Left or Right. `Ctrl+R` turns the selection 90° clockwise
  and `Ctrl+Shift+R` turns it counterclockwise. Press `Esc` while dragging
  to cancel. Folio shifts the group inside the paper when possible. A turn
  that cannot fit leaves the original in place. Rotation stays unavailable
  for selections containing pictures or text.
- Pictures sit behind ink and shapes. Text sits on top. Use **Select**
  and **Delete** to remove text or pictures.

## Ruler, protractor and laser

Open **Guides** beside **Insert** and choose **Ruler** or **Protractor**.
Start a stroke within 12 screen pixels of the straight edge or upper arc
to follow it. Starting away from the guide keeps the whole stroke freehand.
Use Calligraphy, Pen or Highlighter. Drag the angle label to move the
guide or the circular arrow to rotate it. The handle snaps near multiples
of 45°. The menu also rotates in 10° steps. Press `Esc` to hide the guide.
Choose the guide again to center it in the current view. On very small
pages, choosing a guide restores the default zoom to keep its handles visible.

Use **Guides → Laser pointer** or press `P` to point without marking the
page. Strokes remain for 1.2 seconds after the last lift and then fade over
0.5 seconds. During continuous use, the oldest parts of the trail can
disappear sooner. Press `P` again or `Esc` to return to writing. Guides and laser
traces stay out of the note, undo history and exports.

## Share a page or note

Tap the **Export** icon beside Save or press `Ctrl+E`. Select PDF, PNG or JPEG,
then check the preview, file names and destination. A canvas exports all its
content with a small margin, including writing beyond the visible area.
Each canvas creates one PDF page or one image. Large drawings scale down
to fit the image limits. For paper, choose a range such as `1–5, 8, 12–15`
or select pages in the grid first.
Export a folder from its context menu. Keep both files on a collision,
skip the item or explicitly replace it. Cancel leaves completed files in
place. **Keep both** previews the available names. In **Results**, use
**Open** next to a file to open the version just exported. A merged PDF
needs every input. **Retry failed** uses the same document versions you
confirmed. Folio can retry an unreadable input once you restore it. If a
document changed, reopen Export to review the new version before exporting.

If the document title is hidden, use **More tools → Document…**.
**Copy page as picture** puts a rendered page on the clipboard.
**Share editable copy…** rebuilds every page from current objects and
leaves out deleted items and old page metadata. Recipients can still move
objects that cover text or pictures. Remove sensitive objects before
sharing or send a flattened PNG or JPEG.

**Save As…** makes a full copy. Older files and backups may contain hidden
data that reveals deleted writing, text or pictures. Keep those copies private.

## Try writing

- **Calligraphy** starts at 0.6 mm. The nib opens gradually as a loop turns
  downwards and narrows as it turns upwards. Pressure widens the downstroke
  up to the selected size while keeping the return stroke fine. At half
  pressure (also used for a mouse), a vertical upstroke is about 0.18 mm
  and a downstroke is about 0.53 mm at the default size. The canvas uses
  four page pixels per millimetre. Physical size depends on the display.
  When a tablet reports a pressure change without moving, the nib adjusts
  at the visible tip. Motion under 0.1 page pixels accumulates from the last
  accepted contact so slight jitter does not reverse the nib.
- **Pen** keeps a constant width. Each pen remembers its own width for the session.
- For **Calligraphy** and **Pen**, aim with the small hollow ring. It hides
  while the stylus touches the sheet and reappears on lift. With a mouse the
  ring stays visible throughout the stroke.
- **Highlighter** (`H`) starts at 4 mm and 24% opacity. Double back over a
  word without lifting to keep the color even. Lift and highlight again to
  make it darker.
- The three pens sit together, followed by ink color and stroke width.
  Tap a swatch to change ink or the arrow for the full palette and
  **Custom color…**. In a narrow window or with a custom ink, tap the
  current color dot to open the palette. Drag the tapered slider to
  change width. Each pen remembers its own color and width.
- All three writing tools show ink up to the latest pen or mouse position.
  The Natural preset smooths the path with a 9 ms time constant. The last
  four page pixels can still adjust as you move. A pause of 18 ms or a lift
  fixes the tip at the last contact point. The eraser tracks the pointer directly.
- Press `E` to switch between **Eraser** and the last pen. **Whole stroke**
  (default) removes complete strokes and shapes. Choose **Segment** to cut
  through handwriting, imported Pencil strokes or highlights. The remaining
  pieces are individually editable. Shapes, pictures and text stay intact.
  One eraser drag takes one undo step. The red ring shows the erasing radius
  at the current zoom.
- **Select** (`S`) picks the top stroke at a tap. Drag a box around several
  strokes to select them together. Drag inside the selection to move it,
  press `Esc` to clear it or cancel a drag, or press `Delete` to remove it.
  Moving, resizing or deleting a group takes one undo step per action.
- Use **−** and **+** by the zoom percentage, or hold `Ctrl`
  and scroll over the page. Click the percentage or press `Ctrl+0`
  to reset. Zooming finishes a pen or eraser stroke at its last point.
  Scrollbars let you reach the edges of a magnified page.
- Undo with `Ctrl+Z` and redo with `Ctrl+Y` or `Ctrl+Shift+Z`.

For a stylus check, write “Tiếng Việt” in small letters along one rule. Check
the dot under “ệ”, the accent marks and the openings in “ế” and “ệ”. Vary
pressure through a loop, flick back to make a hook, and pause for a second
before the next stroke. Confirm that the ink follows the tip, keeps its shape
at lift and stays clear of the page when hovering. For a sharper tracking check,
write a short horizontal line and turn down just before a right angle. The bend
should stay under the last contact point as the next part appears. Lifting at
zero pressure should leave the line where the last contact ended.

## Verify the build

```sh
ctest --test-dir out/app -C Release --output-on-failure
./out/app/ink-tests
./out/app/ink-benchmark
./out/app/ink-benchmark --stress
./out/app/ink-benchmark --burst --samples
./out/app/ink-benchmark --resume-ui
```

CTest runs offscreen and skips the GPU pixel comparisons. Run `ink-tests` in a
graphical session to include those checks. Keep the benchmark window visible and
leave it undisturbed. Set `QSG_INFO=1` to identify the graphics driver. If Qt
redirects logs on Linux, set `QT_FORCE_STDERR_LOGGING=1`.
On Linux the last line reports total CPU time across all benchmark threads
and peak resident memory (RSS) for the process. Compare Release builds on
the same machine with the same rendering backend and display scale.

Use `--documents` for the synthetic 1,000-page file and ten open tabs.
Use `--resume-documents` for 1, 2 and 5 second pauses. Repeat with
`--export`, `--backup` and both flags to measure background work.
See the [Linux verification report](documents/VERIFICATION.md) for
the development build and its comparison with v0.1.3.

### Editing benchmarks

Run these cases only in a **separate graphical session with a disposable
clipboard**. They replace its contents. Use an empty profile and leave the
benchmark window in front. On Linux, see the [session setup](AUTOMATION.md)
before starting a nested desktop.

```sh
export FOLIO_BENCH_CLIPBOARD=1 QSG_INFO=1 QT_FORCE_STDERR_LOGGING=1
./out/app/ink-benchmark --editing 1000 --samples
./out/app/ink-benchmark --editing 5000 --partial
./out/app/ink-benchmark --editing 10000 --distinct
./out/app/ink-benchmark --editing 1000 --mixed
./out/app/ink-benchmark --editing 1000 --after-paste
./out/app/ink-benchmark --resume-documents --clipboard --export --backup
./out/app/ink-benchmark --soak --seconds 1800
```

Run the plain `--editing` case at 1,000, 5,000 and 10,000 strokes. Each
stroke has 200 samples. The grid repeats every 1,000 strokes, so the largest
case includes ten overlapping passes. `--distinct` offsets successive passes
and varies pressure. `--partial` leaves a stationary dot on the target.
`--mixed` includes a 2,800 × 1,800 picture and Vietnamese text and checks
that rotation is disabled. `--after-paste` measures each pen immediately
after a paste. The benchmark verifies the saved samples and separates
refusal of an oversized duplicate from a successful paste on a blank page.
See [the group limits](editing/VERIFICATION.md#v34--tải-chuẩn-200-điểm-mẫu-mỗi-nét).

On Wayland, `--resume-documents --clipboard` needs `wl-paste`. It starts
a PNG transfer while the pen writes and verifies the received pixels.
`--soak` defaults to 30 minutes with ten temporary documents. It writes,
erases, edits text, transfers groups across tabs, rotates, resizes, undoes
and redoes, checks autosave and exports PDF in the background. It closes
and reopens each file. A shorter `--seconds` value is useful for setup.

Repeat at 1180 × 800 and 3840 × 2160 on a 60 Hz output. Check the
reported window size, refresh rate, DPR and OpenGL renderer for every
run. On a matching output, pass `-qwindowgeometry 3840x2160` if the
application retains its initial window size. `--samples` logs the time
from each scheduled event to dispatch and submission in microseconds.
For actions such as opening a file or switching tabs, `action_ms` splits
the total into application work, waiting for the frame, synchronization,
preparation, rendering and submission. The ten-tab `--documents` and
`--soak` cases use a temporary primary session to exercise saving the
last active file. With `--presentation` the benchmark also logs the time
to Wayland presentation for pen input and selection operations.

### Measuring input latency

`--burst` writes 42 short Pen strokes of 20 samples each with 65 ms
between strokes on a 5,000-stroke page with a visible neighbor. It measures
process CPU through the final frame, including pauses and automatic saves.
It then saves, reopens the file and compares all 5,042 strokes. The write
count includes the final explicit save if the page was still dirty.

Use `--resume-ui` to measure the full writing window with a temporary library.
Calligraphy, Pen and Highlighter each repeat the same gesture after pauses of
1, 2, 2 and 1 seconds. Each pause follows an edit. The test records the time
since autosave completed (`saved_ago`, or −1 while pending). It checks each
first press against 33.3 ms separately from the stroke percentile.
`to_sync` includes dispatch. The remaining columns measure synchronization,
time to rendering, preparation of the render pass, recording and submission.
Prefer an active desktop session. Qt's offscreen OpenGL backend can defer
work across frames, so record its results separately.

The default benchmark uses a temporary library with autosave enabled.
`--stress` isolates three cases on a page seeded with 1,000 strokes of
200 samples each. It writes one long stroke, 40 short strokes, then 10 more
short strokes immediately after cutting a cached stroke. The last case
measures writing after the cut. The cut itself is outside that interval.

Synthetic contacts have fixed deadlines 5 ms apart (200 Hz). A late callback
sends overdue samples with their scheduled timestamps and keeps the remaining
deadlines intact. The benchmark checks that the app accepts every contact
and the separate release. It pairs each contact with the first frame that
synchronises after it. The `frames` column counts Qt submissions with new
input. The compositor can replace a submission before presenting it.

- `median`, `p95`, `p99` and `max` measure from each scheduled contact to
  Qt's `frameSwapped`. The median averages the two middle values for even
  counts. P95 and P99 use the nearest rank rounded up. `first_press` is the
  first pen-down latency and `max_press` covers every pen-down in the case.
- `dispatch_p99` starts when the GUI thread dispatches the event. Compare
  this with `p99` to investigate stalls. `max_late` and `late_gt5ms` give
  the worst delay before dispatch and the count over one sample period.
- `max_gap` includes the wait from the first deadline to the first submission
  and the gaps between submissions with new ink. It excludes planned pauses.

At 60 Hz, P99 and every press must be at most 33.3 ms, and the largest
update gap at most 50 ms. Missed limits, rejected input and missing frames
cause a nonzero exit status.

On Linux, `--presentation` adds Wayland feedback to the timing cases.
Building the probe requires matching Qt Gui private headers, Qt Wayland
Client, Wayland protocol tools, the presentation-time XML and a C compiler.
An explicit request fails if support is unavailable or the data is incomplete.
The probe counts presented and discarded submissions and estimates
`median_present`, `p95_present`, `p99_present` and `max_present` from the
first presented frame carrying each sample.
These additional timings are diagnostic. The pass thresholds still apply
to submission. Neither measurement includes digitiser delay or panel scanout.
See the [Radeon stress test](VULKAN_STRESS.md) for measurement limits.

**Historical results.** The measurements below come from earlier Linux builds.
Some of those builds also captured each edit in memory. Rerun the benchmark
on the current build before comparing timings.

### Writing after a pause

The build measured here kept the current pen stroke in a separate Qt Quick
batch until lift. Within each chunk it updated the last two pieces and any
new samples. The [current renderer](ARCHITECTURE.md#rendering-and-ownership)
uses indexed triangles for live ink and shape outlines. The chunk size
does not limit stroke length.
`successiveStrokesMatchRebuiltInk` checks pressure changes, chunk boundaries
and a second press before the next frame.

Four Release runs of `--resume-ui` per build compared the v0.1.2 renderer with
the changes above. Both used C++26, Qt 6.12.1 and OpenGL on a Radeon 780M
under virtual Wayland at 60 Hz (1180 × 800, DPR 1). Each cell shows the
median of eight first presses in milliseconds.

| Tool | 1 s pause, old | 1 s pause, new | 2 s pause, old | 2 s pause, new |
| --- | ---: | ---: | ---: | ---: |
| Calligraphy | 0.91 | 2.64 | 2.95 | 0.95 |
| Pen | 0.83 | 0.62 | 1.12 | 1.04 |
| Highlighter | 3.11 | 3.14 | 3.11 | 3.43 |

The slowest Calligraphy press moved from the second trial to the first in
all four runs. Most of that delay was between `afterRendering` and
`frameSwapped`. Compare both pauses when testing changes. The highlighter
showed no improvement in this sample. Physical pen and display latency
remain unmeasured.

### First contact and highlighter checks

Compare `first_press` for `long` on a fresh page and `max_gap` for
`highlighter` on both fresh and seeded pages. A slow first paper upload can
delay the next ink frame even when input handling is fast. The GPU tests
`paperDetailFollowsZoom` and `incrementalHighlightMatchesRebuiltTiles`
check restored paper detail and compare a live highlight with the same
stroke after undo and redo.

Three Release runs per build on Linux with Qt 6.12.1, the offscreen platform
and OpenGL on a Radeon 780M (1280 × 900, nominal 60 Hz) gave these results.
The latency rows use the worst observation across the three runs.

| Measurement | Before | With filtered paper and incremental highlights |
| --- | ---: | ---: |
| Checks meeting both latency limits | 58/60 | 60/60 |
| First press on a fresh page, long stroke | 141.6 ms | 7.6 ms |
| Gap between highlighter frames, including first press | 210.1 ms | 17.2 ms |
| Median process CPU time | 8.79 s | 8.76 s |
| Median peak RSS | 564.4 MiB | 590.1 MiB |

Filtering the preview costs CPU on page load. Each active highlighter tile
can retain up to 256 KiB of extra display pixels until pen lift. The RSS
figures cover the entire benchmark, including A0 creation and autosave.

### Long strokes on dense pages

The thirteenth check, `dense-long`, draws a continuous 1,200-contact
Calligraphy stroke over 1,000 strokes of 200 contacts each. The fourteenth,
`dense-short`, follows with 40 strokes of 10 contacts each. This crosses
the cache update at stroke 1,024. The fifteenth check, `after-cut`, splits
the first cached stroke and times the next 10 strokes of 10 contacts each.
Timing starts at the first pen contact after erasing. The other seeded checks
use 20 contacts per stroke. Three more checks exercise the ruler,
protractor and laser on the dense page. They verify straight line and arc
geometry and check that the laser leaves the page unchanged.
Two A0 checks time 40 short strokes and writing again after a one-second
pause. The benchmark reports initial page creation, saving and the first
frame separately.

At 128 page items, Qt Quick caches finished ink above the paper and pictures
at the current zoom and display density. The cache aligns to the screen
pixel grid to preserve thin upstrokes and realigns after zooming or scrolling.
New ink stays above this layer and below text. The canvas groups cached ink
by ranges of 64 original stroke IDs so a cut can rebuild a smaller batch.
Once 64 more items accumulate, the canvas updates the cache on the next
layer redraw or after 200 ms of inactivity. Erasing refreshes the affected
ink immediately and leaves new strokes separate until the idle timer fires.
A new pen press cancels the timer. The cache only affects display and each
stroke remains individually editable. Above 4,096 pixels on either axis or
8 million pixels for the whole page, the default cache uses 1,024 × 1,024
device-pixel tiles. Smaller pages default to a single texture.

For cropped handwriting the canvas can choose finer tiles when it builds
the cache. They measure 512 pixels per side for large pages and 256 for
smaller ones. The page must exceed the window by at least two tile widths
or heights, with each stroke spanning at most two tile lengths per axis.
This avoids drawing offscreen rows of short strokes. A selection or a
separately cached paste keeps the default layout at cache creation.
The canvas allocates a tile only when
it intersects both the window and a cached stroke's padded bounds. Paper
and pictures stay underneath. Scrolling drops tiles outside the window.
Edits release tiles that no longer contain ink. Zooming rebuilds the grid
at the new density. The GPU test `tiledInkSurvivesScrollCutAndZoom` checks
tile counts and blending at a four-tile corner through scrolling, erasing,
moving a selection, undo and changes in scale.

On Linux the canvas uses 4× MSAA without depth or stencil attachments.
The current scene uses axis-aligned rectangular clips. Recheck this setting
before introducing rotated clips or 3D content. On Wayland, the first
contact after a cache update follows the compositor's frame schedule.
Forcing an immediate second frame can allocate another full window
buffer. Folio groups requests that arrive while Qt is still submitting
the ink frame and requests one update when the frame ends. The initial
contact goes through immediately. During continuous tablet motion, Folio
can collect more samples for up to half a refresh interval (at most 8 ms)
before drawing the next frame. The existing 20 ms retry deadline still
applies. Synchronizing the tip or replacing the page clears the pending
state so a later erase cannot trigger a retry for that stroke.
See the [OpenGL timing results](editing/PERFORMANCE.md).

On a headless 60 Hz Wayland output with the Radeon 780M (OpenGL,
1916 × 1054 window, Qt 6.12.1 Release), the old renderer passed the
first 12 checks. In `dense-long` its p99 was 68.9 ms and its largest
update gap was 162.4 ms. Two consecutive runs with the cache passed
all 13 checks each. The dense stroke took 16.7 and 16.8 ms at p99,
with maximum gaps of 19.5 and 19.0 ms respectively.

### Calligraphy regression checks

See the [Radeon 780M results](INK_RENDERING.md) for thin strokes, paper
rendering and the earlier comparison of OpenGL and Vulkan.

With the default 0.6 mm nib, a pressure-only tablet report used to move
the tip up to four page pixels. A 0.01 pixel reversal could switch a
downstroke to an upstroke. Both cases now have tests. The GPU test compares
thin strokes across the transition from 127 to 128 items at 80% zoom.

Two Release runs on the 60 Hz Wayland setup above passed all 20 scenarios
each. The highest p99 over the first 14 writing tests was 16.91 ms.
The longest update gap across all scenarios was 32.24 ms. These measurements
use synthetic input and end at frame submission.

### Stage 11 installation and timing checks

The installed Release executable passed startup checks offscreen and
on Wayland. All seven CTest suites passed. The Wayland run passed all 46
ink and interface checks, including the three GPU checks skipped offscreen.

Both 60 Hz Wayland runs on the Radeon 780M passed all 20 scenarios.
The numbers below measure synthetic input through frame submission.

| Measurement | Run 1 | Run 2 |
|---|---:|---:|
| Highest p99 across the first 14 writing tests | 16.91 ms | 16.97 ms |
| Writing after a cut, p99 | 24.45 ms | 17.09 ms |
| Longest update gap across all tests | 30.18 ms | 25.86 ms |
| A0 short strokes, p99 | 16.41 ms | 16.36 ms |
| A0 resume during autosave, p99 | 15.38 ms | 16.24 ms |

Creating the A0 sheet, saving it and submitting its first frame took
1.03 and 0.95 seconds. This initial cost is separate from writing latency.
The runs do not rule out occasional stalls during sustained system load.

### Stage 10 sharing checks

The Release build passed 18 of 18 scenarios. Peak p99 was 27.46 ms
immediately after cutting ink. The longest gap, 31.22 ms, occurred at
first contact with the ruler. In a separate Wayland session, an external
clipboard reader received a 2500 × 3235 PNG with the unsaved text and
no private page chunks. The app reported the clipboard ready after
23 ms. This time excludes transfer to the receiving app.

### Stage 8 and 9 timing checks

On the same 60 Hz Wayland setup, stage 8 passed 15 of 15 scenarios.
The highest p99 was 20.40 ms and the longest gap was 25.52 ms.

After fixing guide placement on A8 and A0, stage 9 passed 18 of 18.
The ruler, protractor and laser had p99 values of 16.68, 16.19 and
16.11 ms. The first ruler contact had the longest gap at 29.44 ms.
Writing after a cut had the highest p99 at 23.89 ms.

### Stage 7 timing checks

Two Release runs on the same 60 Hz Wayland setup with the Radeon 780M
passed all 15 checks each. Across the first 14 checks, the highest p99
was 16.78 ms and the largest gap was 24.01 ms.

In `after-cut`, the first new pen contact took 28.51 and 31.39 ms to
reach frame submission. The corresponding p99 values were 23.43 and
26.30 ms. Splitting an early stroke usually updated only its fragments
in undo history and session capture. The display still refreshed the cached ink layer.
These checks exclude the eraser gesture and physical tablet latency.

### Stage 6 timing checks

On the Radeon 780M with the same 60 Hz Wayland setup, the Release build
passed all 14 checks. The highest p99 was 16.90 ms during `dense-long`.
The largest gap was 25.11 ms during highlighting on an empty sheet.
This test covers synthetic writing and pauses. It does not time selection.

### Stage 5 timing checks

On the same setup, a separate test starting with 1,023 dense strokes
reproduced 52.8–56.1 ms gaps when the next pen lift triggered a refresh.
Waiting for a pause reduced those gaps to 20–21 ms. One other trial
still had a 118 ms stall mid-stroke.

Two isolated Release runs passed all 14 checks each. Across both runs,
the highest p99 was 16.89 ms and the longest update gap was 24.45 ms.
The new `dense-short` check had maximum gaps of 17.41 and 17.52 ms.
An earlier run during a concurrent build missed the gap target twice.
These figures measure synthetic events through frame submission.

### Fountain pen and curve checks

At 0.6 mm and 50% simulated pressure, the ratio of downstroke width to
upstroke width increased from 2.2 to 2.9. The loop test checks the radius
of a second lap to catch repeated jumps to the raw pen position. The
reversal test checks the first sample after turning back inside the trail.

Five 60 Hz Wayland runs on the Radeon 780M passed 55 of 60 timing checks.
One long stroke and two resumes on the 1,000-stroke page missed the targets.
Two highlighter runs on empty pages exceeded the gap limit. The longest gap
was 522 ms, including 505 ms in Qt's GUI preparation phase. The final run
passed 11 of 12 checks. Resuming after two seconds on the seeded page took
40.1 ms at p99. The intermittent stalls remain unresolved.

### Stage 4 reference runs with edit capture

Three runs used a virtual Wayland output at 60 Hz (AMD Radeon 780M,
OpenGL, 1916 × 1054 window). Each included the same 12 checks with
background saves and in-memory edit capture. All short strokes, pause and
highlighter checks passed. Three long strokes exceeded the 50 ms gap
limit. The largest gap was 76.7 ms at first contact on an empty page.
One long stroke on a 1,000-stroke page also exceeded the p99 target at
48.4 ms. The final run passed all 12 checks with a highest p99 of 20.7 ms
and a largest gap of 23.8 ms. The intermittent stalls remain unresolved.

### Stage 3 reference runs with highlighting and selection

Three runs on a virtual Wayland output at 60 Hz (AMD Radeon 780M, OpenGL,
1916 × 1054 window) covered empty sheets and sheets with 1,000 strokes.
The highest p99 was 18.9 ms. Highlighter p99 ranged from 16.3 to 16.8 ms.
The first run had a 99.4 ms gap during rapid short strokes on an empty
sheet. The next two passed all 12 cases with maximum gaps of 24.4 ms and
23.4 ms. The cause of the intermittent stall remains open.

### Stage 2 reference runs with autosave

On the Wayland setup below, three runs with temporary libraries met both
targets. These runs used a ruled Letter sheet scaled to the benchmark window
width. One one-second pause ended while a save was still running on the
1,000-stroke page. Its resume p99 was 16.5 ms. The test uses synthetic input
and cannot establish how a real stylus feels.

| Input pattern | Empty p99 | 1,000 strokes p99 | Largest gap across both |
|---|---:|---:|---:|
| One long stroke | 16.2–16.5 ms | 17.3–19.8 ms | 26.0 ms |
| 40 short strokes | 16.4–16.7 ms | 16.9–18.2 ms | 23.5 ms |
| Resume after 1 s | 16.2–16.4 ms | 16.5–16.9 ms | 26.7 ms |
| Resume after 2 s | 16.1–16.4 ms | 16.6–20.4 ms | 25.8 ms |

### Reference runs before library support

Release build, Qt 6.12.1, separate 60 Hz Wayland session with a virtual output,
1916 × 1054 window, AMD Radeon 780M, OpenGL and 4× MSAA. Each case starts on
a fresh sheet or a sheet seeded with 1,000 strokes. The two resume runs follow
a short warm-up stroke on the same sheet. The ranges cover five runs on the
same build, including two with Qt scene graph timing enabled.

| Input pattern | Empty p99 | 1,000 strokes p99 | Largest gap across both |
|---|---:|---:|---:|
| One long stroke | 16.2–16.9 ms | 17.3–54.0 ms | 72.4 ms |
| 40 short strokes | 16.3–17.0 ms | 16.9–25.2 ms | 30.8 ms |
| Resume after 1 s | 16.0–16.8 ms | 16.6–18.8 ms | 19.7 ms |
| Resume after 2 s | 16.4–16.9 ms | 17.1–36.5 ms | 43.0 ms |

All five runs met the targets on an empty page. On the seeded page, two
runs exceeded the p99 target after a two-second pause. One of those runs
also missed both targets during the long stroke. The cause remains open.

The initial Wayland run with a swap interval of one sometimes waited an extra
frame. The app requests a zero swap interval on Wayland and leaves the
platform default elsewhere. A separate CPU-rendered trial using llvmpipe
missed the target with 1,000 strokes.

## Known limits

Continuous scrolling shows neighboring pages as previews. Touch a page
to edit it. Other applications receive a rendered PNG of the selection
or the whole page. Only the same Folio session can paste the original
editable objects. Imported styles and textures may look different,
especially on pages with a protected background.

Physical tablet feel requires a separate check on the target device. The timing
results above describe Linux only.
