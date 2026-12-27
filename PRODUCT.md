# Product

<!-- impeccable:product-schema 1 -->

## Platform

adaptive

Folio is a native Qt desktop app for Linux, Windows and macOS. The same
writing and library workflows run on all three systems, with platform
conventions for shortcuts and file dialogs.

## Users

Folio is for people who regularly write by hand on a computer to capture
ideas and revisit them later. They may have only a moment to jot something
down. When they return, they need to pick up where they left off, mark
important passages and revise their writing.

## Product Purpose

Let people start writing as soon as an idea comes to mind and keep their
notes on their own computer. Success means the first mark appears where
the pen touches, the ink keeps up through a long highlight, and the writer
can reopen the note with their work intact.

## Positioning

Handwriting is the reason to choose Folio. A tap makes a dot, pressure
shapes a calligraphic stroke and a continuous highlighter pass keeps an
even tint where it crosses itself. Lifting the pen and making another pass
deepens the color. Writers can later move a stroke or erase part of it
without redrawing the rest.

## Operating Context

Writers can use a temporary sheet before choosing a name or storage
location. The first save creates a local library. Folio then autosaves
changes and reopens the last library on launch. Writers organize pages
into notes and notes into folders.

The stylus is the primary input. Keep everyday tasks usable with a mouse
and keyboard shortcuts, including switching tools, undoing an edit,
zooming and saving.

## Capabilities and Constraints

- A page can hold ink, text, pictures and shapes. Its PNG carries a
  visible preview and the data Folio needs to edit supported objects.
- Import older libraries into a separate copy. Preserve the source. When
  a page has a readable preview but unsupported ink data, keep the preview
  as a protected background and let writers add editable marks above it.
- PNG, JPEG and PDF exports share visible work. An editable `.wcanvas`
  archive can include a saved replay that reveals deleted content.
  Make that distinction clear before people share a note.

## Product Principles

1. **Let people write first.** Naming a note and choosing a folder can wait
   until the first save.
2. **Keep ink under the pen.** Check the first contact, the first stroke
   after a pause and long highlights with autosave and replay active.
3. **Protect existing work.** Keep local files recoverable when an import,
   edit or save fails. Preserve what the writer can still read.
4. **Keep all three desktops supported.** Verify the writing workflow on
   Linux, Windows and macOS before releasing changes.

## Evidence on Hand

- [Handwriting terminology](GLOSSARY.md) distinguishes pen width, stroke
  thickness, ink latency and stalls.
- [Stylus checks](docs/NATIVE.md#try-writing) cover the marks a writer
  sees at the pen tip. The [benchmark](app/benchmarks/ink_benchmark.cpp)
  measures time to frame submission. Use the [comparison procedure](docs/NATIVE.md#first-contact-and-highlighter-checks)
  to check first contact and long highlights on the same hardware.
- [Note format](docs/FORMAT.md) documents local storage, compatibility
  and what survives an export.
