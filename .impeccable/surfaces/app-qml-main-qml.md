---
version: 1
slug: "app-qml-main-qml"
primary_target: "app/qml/Main.qml"
related_targets: ["app/qml/WritingTools.qml","app/qml/ActionButton.qml","app/qml/DocumentBar.qml","app/qml/Explorer.qml","app/qml/LibraryBar.qml","app/qml/PageControls.qml","app/qml/InkColorButton.qml","app/qml/PageView.qml","app/qml/PagesPanel.qml","app/qml/ExportDialog.qml","app/qml/FolioDialog.qml","app/qml/FolioMenu.qml","app/qml/PaperDialog.qml","app/qml/TextDialog.qml","app/qml/ReplayDialog.qml","app/qml/OrganizeDialog.qml"]
---

# Folio desktop workspace

Operate · Native Qt on Linux, Windows and macOS · Code-led

A writer jots down an idea and returns to mark or revise it. Preserve the ink, paper, keyboard shortcuts, document state and local recovery. Check an empty sheet, saved tabs, sidebar, tools, export and 750 × 480.

## Desktop layout

Keep the toolbar 52 px high at the minimum size of 750 × 480 and above. Group the three pens, color and width in that order. Keep erasing, selection, guides and insertion to their right. Show Export as an icon beside Save. Keep tooltips and accessible names. A 20 × 3 px wine line marks the active tool. Fill Save with wine while a change is pending or the file is read-only. From 1080 px, show three pen-specific colors beside the full palette. Keep the width slider and its millimetre value visible when writing.

Reserve 72 px at the right for page and zoom controls and 12 px above the sheet. Below 1000 px, reduce these gaps to 56 and 8 px. Hide page arrows for a single page. Keep the page counter clickable at all times.

## Direction contract

**THESIS** Use the space around the paper to make changing pens and navigating a note effortless.

**OWN-WORLD** In daylight at a desk, white paper sits on a quiet rose-grey ground. Soft Nunito labels, plum line icons and a small wine mark keep the emphasis on the writer’s ink.

**STORY** A single row stays put while the writer changes tools. The pen’s controls give way to selection and erasing in place. Files open on demand. The right margin holds page and zoom controls.

**FIRST VIEWPORT** Center the white Letter sheet beneath the slim toolbar. Put document access on the left, the writing tools and their settings together in the middle, and history, Save and Export at the right. Give every essential action a direct target at minimum width.

**FORM** Proofreader’s mark, grounded direction 5, seed:6de694254fc60698. Retain the chosen margin layout and rounded letterforms while simplifying the controls.

**FINISH** unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
