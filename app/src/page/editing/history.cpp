#include "page/editing/history.h"
#include "page/page.h"

#include <utility>

PageEdit EditHistory::commit(PageEdit edit)
{
    if (edit.paper) {
        // Large paper images can otherwise consume 128 MiB per undo step.
        qsizetype bytes = edit.paper->background.sizeInBytes() + edit.paper->raster.size();
        for (auto i = past.size(); i > 0; --i) {
            const auto &paper = past.at(i - 1).paper;
            if (!paper)
                continue;
            bytes += paper->background.sizeInBytes() + paper->raster.size();
            if (bytes > 256 * 1024 * 1024) {
                past.remove(0, i);
                break;
            }
        }
    }
    past.append(std::move(edit));
    future.clear();
    return past.constLast();
}

PageEdit EditHistory::undo()
{
    future.append(past.takeLast());
    return future.constLast();
}

PageEdit EditHistory::redo()
{
    past.append(future.takeLast());
    return past.constLast();
}
