# Folio note format

Back up the whole library to keep folders and page order. Use **.wcanvas**
to share one editable note with its saved replays. Export PNG, JPEG or PDF
to share just the visible page content. Those exports render fresh images
without editable objects, replay data or undo history.

## Library layout

```text
<library>/
  native.json
  Scribble/
    2-1.png
    2-3.png
```

`native.json` is a UTF-8 JSON object with `version` and `nativeVersion` both
set to 1, a `nextId` greater than all allocated IDs, and an `items` array.
Each item has a unique positive `id`, a `name`, a `type` of `folder` or `note`,
and a `parent` folder ID. Folder 1 is the root and has parent 0. Timestamps
use milliseconds since the Unix epoch.

A note's `note.pages` array sets the display order. `note.currentPage` is a
zero-based index. Each page has a `file` name relative to `Scribble/` and
can carry `paper` settings. Filenames use `<note ID>-<file number>.png`.
Moving pages leaves filenames unchanged. Removing a saved page keeps its
PNG on disk and reserves its number. Each note has 9,999 possible numbers.

A new page with `"blank": true` can exist without a PNG. If the file exists,
its contents take precedence. The app uses `.native.lock` to coordinate
writers and replaces each file atomically. The index limit is 32 MiB.

Importing a library with `index.json` copies referenced PNGs into a new
library outside the source folder. The importer tries `index.json.bak` if
it cannot read the primary index. The source library stays untouched.

## Page PNG

The standard `IDAT` data shows the complete page. On save, Folio
inserts private chunks before `IEND`. The reader checks chunk lengths and
CRCs. Text chunks below contain a four-byte big-endian byte count followed
by UTF-8 text.

| Chunk | Payload |
| --- | --- |
| `sVER` | Four-byte big-endian version, 3 for new pages |
| `sLYT` | One byte, 0 for portrait or 1 for landscape |
| `sBKG`, `sCRP`, `sBRL` | One byte each for template presence, compatibility flag (1 on new pages) and border lines |
| `sSTD`, `sPNA`, `sBKC` | Text for paper size, template path and background color (`#AARRGGBB`) respectively |
| `sRST` | PNG background underneath editable objects |
| `wcBg` | ASCII `1` for a custom background. The centered crop is stored in `sRST` without its source path. |
| `wcVe` | UTF-8 JSON for editable content. The reader also accepts `sVec`. |
| `wcIn` | ASCII `1` marks freehand samples as normalized diameters. |
| `wcOl`, `wcRs` | Original vector payload and optional raster base retained when a page falls back to a flat image |
| `sINK` | Saved replay GIF |

A readable image with missing or unsupported vectors opens as a protected
background. On the next save the flattened image becomes `sRST`. New marks
on top remain editable. Imported PNGs retain their bytes until changed.

### Coordinates and ink

A portrait Letter page measures 2,500 × 3,235 document pixels. The canvas
uses four units per millimetre. Multiply a document coordinate by
`4 × 25.4 × 8.5 / 2500` to get canvas units. A0 and A1 previews and paper
images use half the document width and height. Vector coordinates and
widths always use the full document scale.

The writer stores version 3 payloads. The reader accepts versions 1–3.
Pictures render first, then strokes and shapes, then text.

```json
{
  "v": 3,
  "images": [],
  "strokes": [
    {
      "type": "marker", "color": "#172f49", "width": 4, "opacity": 1,
      "pts": [{"x": 100, "y": 80, "p": 0.4}, {"x": 120, "y": 140, "p": 1}]
    }
  ],
  "texts": [{"txt": "Example", "x": 200, "y": 80, "color": "#172f49", "size": 50}]
}
```

With `wcIn`, each freehand point stores a diameter ratio `0 < p ≤ 1`.
The diameter in document pixels is `width × p × factor`. The factor is
1.65 for `marker`, 0.99 for `pencil` and 4.2 for `highlighter`. This
preserves Calligraphy's changing width when a stroke reopens. The reader
also accepts a numeric `"wcIn": 1` on an individual stroke, allowing
diameter samples and older pressure-based strokes on the same page.

Shapes carry a `shape` descriptor and explicit points at a constant width.
Text boxes support `bold`, `italic` and `underline`. Pictures store `x`, `y`,
`w`, `h` and a base64 PNG or JPEG data URL in `data`.

### Limits

- A page PNG can occupy up to 200 MiB and its vector JSON up to 64 MiB.
- Each decoded raster is limited to 40 megapixels. The reader can verify
  full-size A0 and A1 non-interlaced 8-bit RGB or RGBA previews row by row
  when complete version 2 or 3 editable data can reconstruct the page.
- Each page allows 40 pictures with 32 MiB of combined data URLs. Pictures,
  rendered text and filled shapes share a 40-megapixel budget with a maximum
  side of 16,384 pixels per object.
- A text box allows 20,000 UTF-16 code units and a font size of 1–1,024
  document pixels.

## Saved replays

Autosave preserves existing `sINK` chunks. Explicitly saving a replay
replaces them with one GIF89a animation of up to 64 MiB and 1,280 pixels
on its longest side. Its first frame shows the page before the last 400
recorded edits in the session, or before the first edit in a shorter
session. Later frames update changed regions. Removing a replay strips all
`sINK` chunks. Both operations preserve the other chunks byte for byte.

## Editable .wcanvas archive

A ZIP archive holds `manifest.json` and page PNGs such as `page-01.png`.
The writer uses STORE. The importer also accepts DEFLATE. Folio keeps the
`writecanvas` identifier in the manifest for compatibility with older notes.

```json
{
  "schemaVersion": 1, "app": "writecanvas", "kind": "note", "name": "Draft",
  "pages": [{"file": "page-01.png"}, {"file": null, "paper": {"size": "a4"}}]
}
```

The writer includes ISO 8601 `createdAt` and `modifiedAt` timestamps and
can include `project` and `tool`. A null file represents a blank page.
For compatibility, export renames `wcVe` to `sVec` and recomputes its CRC.
Strict PNG readers can reject the lowercase third letter in `sVec`.

Import accepts manifest versions 0 and 1 and creates a new note in the
root folder. The limits are 9,999 pages, 200 MiB per entry, 1 GiB for the
archive and 1 GiB for the total uncompressed manifest and referenced pages.
