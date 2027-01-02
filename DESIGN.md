---
name: Folio
description: A desktop writing canvas with floating tools and a separate layout for paper notes.
colors:
  wine: "#9e304c"
  warning: "#a12b27"
  plum: "#382a34"
  muted: "#6e5861"
  inactive: "#97888d"
  rule: "#d9ced0"
  pressed: "#e8d6da"
  blush: "#f4e9eb"
  surround: "#f0eae9"
  window: "#fffcfb"
  paper: "#ffffff"
typography:
  dialog: {fontFamily: Nunito, fontSize: 20px, fontWeight: 700}
  editor: {fontFamily: Nunito, fontSize: 18px}
  sheet: {fontFamily: Nunito, fontSize: 17px, fontWeight: 600}
  note: {fontFamily: Nunito, fontSize: 16px, fontWeight: 600}
  emphasis: {fontFamily: Nunito, fontSize: 14px, fontWeight: 600}
  control: {fontFamily: Nunito, fontSize: 14px, fontWeight: 500}
  counter: {fontFamily: Nunito, fontSize: 13px}
  status: {fontFamily: Nunito, fontSize: 12px}
rounded:
  control: 5px
  ink: 7px
  menu: 8px
  dialog: 10px
spacing:
  compact: 4px
  icon-gap: 6px
  settings: 8px
  group: 12px
  sheet-gap: 16px
  dialog: 20px
components:
  save:
    backgroundColor: "{colors.wine}"
    textColor: "{colors.paper}"
    typography: "{typography.emphasis}"
    rounded: "{rounded.control}"
    padding: "6px 16px"
    height: 36px
  action:
    textColor: "{colors.plum}"
    typography: "{typography.control}"
    rounded: "{rounded.control}"
    padding: "6px 8px"
  action-hover:
    backgroundColor: "{colors.blush}"
  action-pressed:
    backgroundColor: "{colors.pressed}"
  action-checked:
    backgroundColor: "{colors.blush}"
    textColor: "{colors.wine}"
  tool:
    textColor: "{colors.plum}"
    typography: "{typography.control}"
    rounded: "{rounded.control}"
    height: 56px
    padding: "6px 9px"
  tool-checked:
    textColor: "{colors.wine}"
  note-selector:
    height: 44px
    rounded: "{rounded.control}"
    typography: "{typography.note}"
    textColor: "{colors.plum}"
  ink-color:
    rounded: "{rounded.ink}"
    padding: 7px
  page-control:
    width: 68px
    height: 36px
    typography: "{typography.counter}"
    rounded: "{rounded.control}"
  text-editor:
    backgroundColor: "{colors.paper}"
    textColor: "{colors.plum}"
    typography: "{typography.editor}"
    rounded: "{rounded.control}"
    padding: 10px
  dialog:
    backgroundColor: "{colors.window}"
    rounded: "{rounded.dialog}"
    padding: "{spacing.dialog}"
---
# Design System: Folio

## Overview

**The proofreader’s mark**

New notes open on a plain canvas that fills the window. The writer can pan in any direction and zoom around the pointer. A short wine underline marks the active tool.

The title opens document actions. The files button toggles the sidebar.
The sidebar starts hidden. Its temporary view closes when a file opens.
Pinning it reserves a resizable area. Show tabs only with two or more
documents. On a canvas, the pen row floats above the writing and zoom sits in the lower left. Leave the gaps between controls available for writing.

**Key characteristics**

- A single row of tools with a fixed place for each pen.
- Rounded Nunito labels and thin, round-ended icons.
- Paper notes keep a flat rose-grey surround with a square-edged sheet.

## Colors

### Primary

Wine marks the active tool, selected controls, slider and primary action. The ink swatch shows the writer’s actual color.

**The Underline Rule.** Pair the active tool’s wine icon with a 3 px underline. Hover alone never adds the line.

### Secondary

Warning red identifies errors, Delete and the temporary laser mode. Keep the label visible so the meaning survives without color.

### Neutral

Use plum for icons and text, muted plum for status and placeholders, and inactive grey for disabled window text. Blush indicates hover or a checked option. A deeper rose shows a press. Fine rules divide groups on the warm white header. Paper and text fields start white.

## Typography

Use the bundled Nunito for the frame. Keep Qt’s native line metrics and spacing. The scale follows the task.

- **Titles** use bold for dialogs and semibold for the temporary sheet and saved note. Elide long titles and expose the path in a tooltip.
- **Controls** use medium weight. Save and the pen width use semibold. Set status beneath the note title and center counters in the margin.
- **Text editing** uses an 18 px preview. The size field controls text on the page independently.

## Layout

At 1180 × 800, the default Letter sheet is about 864 px wide and starts 16 px below the 56 px header. Center the sheet when space permits. At fit width, reserve 12 px on each side inside the viewport. Clip scrolling and zooming to that viewport.

Keep the right margin 96 px wide, narrowing to 60 px below 1020 px. Below 1000 px, reduce header group gaps from 12 to 4 px, the gap above the sheet to 10 px and tool widths from 42 to 36 px for icons alone. The minimum window is 750 × 480.

Show the Calligraphy label from 1080 px, the Insert label from 1150 px and the remaining tool labels from 1700 px. Keep the icons and accessible names at every width.

## Elevation & Depth

Separate the sheet, surround and header by tone. The frame has no drop shadows. Menus use a thin border. A centered dialog dims the workspace with plum at 28% opacity.

## Shapes

Draw icons on a 24 px square with 1.8 px strokes and round caps and joins. Use 12 px chevrons for dropdowns. Controls have small rounded corners, menus and dialogs slightly larger ones. Ink samples and the slider handle are circles.

## Components

- **Writing tools** fill the header height. The underline expands from 16 px to the tool width in 95 ms with Qt’s OutExpo easing. Change settings in place after the divider.
- **Actions** start transparent. Use a 2 px plum border for keyboard focus. Disabled icons use 46% of their normal tint. Save uses white on wine and darkens on hover and press.
- **Menus** use 6 px of padding and show unavailable entries at 52% opacity.
- **Documents** open from pinned folders, recent files or quick search. Show the current note in semibold. Highlight the row under the pointer in wine on blush. Truncate long titles on the right and keep the full title and status in the tooltip.
- **Ink settings** pair a 24 px color sample with the width slider and a millimetre value. The picker offers two rows of six swatches with a wine ring for focus or selection. It blocks drawing while keeping the sheet at full brightness for color comparison.
- **Canvas controls** group zoom out, reset, zoom in, fit all writing and the minimap toggle in one row. The minimap starts visible above the row. Focus hides both and the toolbar.
- **Paper notes** center page controls vertically in the right margin. A 30 px rule separates navigation from zoom. The count opens page actions and the percentage resets zoom.
- **Dialogs** use a wrapped title, 20 px inset and right-aligned actions. The text editor changes its 1 px neutral border to 2 px wine on focus. Keep validation errors beside the field.

## Do's and Don'ts

### Do

- **Do** keep the writing tools in one 56 px row down to 750 × 480.
- **Do** keep Export beside Save and Add page beside page navigation. Collapse Export to its icon below 1180 px.

### Don't

- **Don't** hide document actions behind nested menus.
- **Don't** cover the writing area with a permanent library panel or footer.
