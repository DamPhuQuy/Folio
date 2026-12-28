#pragma once

#include "ink/stroke.h"
#include <QMap>
#include <QSet>
#include <memory>

struct Page;

struct PageEdit {
    QMap<int, Stroke> before, after;
    std::shared_ptr<Page> paper;
    qsizetype memoryCost(QSet<qint64> &surfaces) const;
};

class EditHistory {
public:
    bool canUndo() const { return !past.isEmpty(); }
    bool canRedo() const { return !future.isEmpty(); }
    static constexpr qsizetype limit = 256 * 1024 * 1024;
    static qsizetype pageCost(const Page &page, QSet<qint64> &surfaces);
    bool commit(PageEdit edit, const Page &current);
    PageEdit undo();
    PageEdit redo();

private:
    struct Entry {
        PageEdit edit;
        qsizetype cost;
    };
    QList<Entry> past, future;
    qsizetype used = 0;
};
