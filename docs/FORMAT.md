# Folio document format

## Standalone document

Folio uses one SQLite database per `.folio` file.
Paper notes retain application ID `0x464f4c49` and user version `1`.
A canvas uses application ID `0x464f4c43` and user version `2` with the same
tables. The distinct ID prevents older recovery readers from treating
the background swatch as a page and clipping the drawing. Use Folio
0.5.0 or later to open these files.

A canvas has exactly one page row with `size` set to `canvas` in its paper
JSON. It stores a 1×1 blank background with reduction 1 and no margins.
Ink and objects use signed coordinates. The interactive area extends
1,000,000 document pixels from the origin in each direction, matching
the text and picture coordinate limit. The view and export crop do not
change those coordinates.

Open normally with Folio before copying after an unexpected exit. SQLite
can need its rollback journal. On clean close, the document is portable
as a single file. **Save As** takes a consistent snapshot of an open
document. Recovery writes to a new file and never upgrades the source.

| Strict table | Contents |
| --- | --- |
| `document` | One row containing a UUID, revision, page count and metadata |
| `pages` | Stable integer page ID, zero-based position, paper, dimensions, reduction, locked background flag, object and asset counts, legacy `replay_offset` |
| `objects` | Ordered object IDs within each page, layer, color, pencil flag, JSON description and binary samples |
| `assets` | Images at positive object IDs, metadata at −1, background at −2 and an optional legacy `sINK` chunk at −3 |

Each sample stores x, y, radius and pressure as four little-endian
binary64 values. Pressure −1 means unknown. An imported radius is kept
even when no pressure was recorded. Page numbers reflect display order.
Undo entries reference stable IDs. A missing page row is an error during
normal use. Recovery uses the recorded page count to preserve gaps.

The reader limits the index to 1,000,000 pages and a page to 100,000
objects. Per-page budgets include 64 MiB of editable vector data and
200 MiB for raster and metadata, including any legacy chunk. See [object validation](../app/src/document/objects.cpp)
for the image and sample limits. The archive size limit below only
applies to legacy exchange archives.

SQL writes use a rollback journal and a transaction. The writer checks
the identity and revision before saving. Object upserts skip equal rows.
The app stores view state, drafts, recovery copies and local checkpoints
outside ordinary documents.

### Text wrapping

The `txt` field holds the displayed text, including line feeds for both
manual and automatic breaks. This keeps the same lines visible in v0.3.1.
Starting with v0.4.0, an optional `frame` object records three fields.

| Field | Meaning |
| --- | --- |
| `width` | Width in document pixels from 0 to 16,384. Zero enables automatic width. |
| `soft` | Strictly increasing zero-based UTF-16 offsets of inserted line feeds in `txt`. |
| `digest` | Lowercase hexadecimal SHA-256 of the UTF-8 bytes of `txt`, including line feeds. |

Each offset must refer to a line feed between two characters other than
line feeds. The stored text is limited to 20,000 UTF-16 units. The editor
removes only validated automatic breaks before reflowing the text. If a
legacy editor changes `txt` or the frame fails validation, Folio keeps the
current text and treats its existing breaks as manual. Saving or sharing
that object drops stale frame data. The frame contains no second copy of
the text. See [the text reader](../app/src/page/objects/objects.cpp).

### Groups, locks and connectors

On pages with linked or locked objects, metadata asset −1 contains a
private `foEd` chunk. Its payload is a compact JSON array. Each entry is
`[objectId, group, node, start, end, locked]`. The first field is the
stored object ID. The next four fields are page-local nonnegative integers
with zero for no link. The last field is a boolean.

A rectangle or ellipse and its label share a node ID. The optional boolean
`centered` in the text description centers each line of a label. An arrow references
nodes at either end. Group and node IDs survive changes to paint order,
including the renumbering that can follow a partial erase. Pasting assigns
new IDs to copied groups and nodes. References to missing shapes are cleared.

The reader extracts the chunk before handing legacy metadata to the editor.
The writer regenerates it from the current objects, including for an
editable shared copy. With no links or locks the writer omits the chunk.
The database schema and the sample records are unchanged. Folio 0.5.0 can
display the stored geometry but ignores these editing rules. Use a version
that understands them to edit a diagram. A lock provides no access control.

Legacy version 3 vector JSON carries the same optional array under `links`.
There the object IDs follow the order used by the reader, starting at 1
with images, followed by ink and shapes, then text.

### Legacy page metadata

Older versions could embed a recording as a GIF in an `sINK` chunk.
Folio preserves those bytes when importing, editing and saving a page.
It checks the chunk length and CRC without decoding the GIF. Folio no
longer records edits or plays recordings.

In schema 1, asset −3 stores the complete chunk, including its length,
type and CRC. The `replay_offset` column gives the byte position at which
to insert it into the page metadata. A value of −1 means the chunk is
absent. The `.folio` reader rejects duplicate `sINK` chunks and
inconsistent offsets.

**Save As**, backups and editable `.wcanvas` archives can retain these
bytes, which may reveal deleted content. A full database copy can also
retain unused space. **Share editable copy** builds a fresh file from
current objects and omits legacy metadata. Recipients can still move
objects to reveal what they cover. Use PDF, PNG or JPEG to share only
what is visible.

The following sections describe legacy sources accepted by the converter
and the readers retained for compatibility with v0.1.3.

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
| `sINK` | [Legacy recording](#legacy-page-metadata) preserved as opaque bytes |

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

The converter accepts manifest versions 0 and 1 and creates a standalone
document in a separate destination. The limits are 9,999 pages, 200 MiB per entry, 1 GiB for the
archive and 1 GiB for the total uncompressed manifest and referenced pages.
