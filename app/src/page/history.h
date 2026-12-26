#pragma once

#include "ink/stroke.h"
#include <QHash>
#include <memory>

struct Page;

struct PageEdit {
    QHash<int, Stroke> before, after;
    std::shared_ptr<Page> paper;
};

class EditHistory {
public:
    bool canUndo() const { return !past.isEmpty(); }
    bool canRedo() const { return !future.isEmpty(); }
    PageEdit commit(PageEdit edit);
    PageEdit undo();
    PageEdit redo();

private:
    QList<PageEdit> past, future;
};
