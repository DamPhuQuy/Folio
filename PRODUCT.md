# Product

<!-- impeccable:product-schema 1 -->

## Platform

adaptive

Folio is a native Qt desktop app for Linux, Windows and macOS. The same
writing and document workflows run on all three systems, with platform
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

Writers start on a blank page. The first edit creates a local recovery
draft. Save lets them choose a name and folder for a standalone `.folio`
document. Subsequent edits save in the background. On launch Folio opens
the requested document or resumes the last one. Folders reflect the
writer’s actual files.

The stylus is the primary input. Keep everyday tasks usable with a mouse
and keyboard shortcuts, including switching tools, undoing an edit,
zooming and saving.

## Capabilities and Constraints

- A page can hold ink, text, pictures and shapes. A versioned SQLite file
  keeps editable objects, paper, referenced images and saved replay together.
- Import older libraries into a separate copy. Preserve the source. When
  a page has a readable preview but unsupported ink data, keep the preview
  as a protected background and let writers add editable marks above it.
- PNG, JPEG and PDF exports share visible work. An editable copy
  exposes covered objects. A full save can contain recorded edits.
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
