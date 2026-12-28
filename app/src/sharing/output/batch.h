#pragma once

#include "document/document.h"
#include "sharing/output/export.h"

namespace Output {
struct Source {
    Document::File file;
    QString folder, name, error;
    QList<int> pages;
    int current = -1;
    Page live;
    QString read(int index, Page &page) const;
    void refresh();
};

enum Collision { KeepBoth, Skip, Replace };
struct Target {
    QString name;
    struct Part { int source, page; };
    QList<Part> pages;
};
struct Batch {
    QList<Source> sources;
    QString destination;
    QString format = "pdf";
    QString mergedName;
    Collision collision = KeepBoth;
    Paper paper;
    bool numbered = false;
    QList<Target> targets() const;
};

struct Report {
    QStringList written, skipped, errors;
    QList<Source> failed;
    bool canceled = false;
};

QList<Source> collect(const QStringList &paths);
QList<int> range(QString text, int count);
Report run(const Batch &job, FunctionRef<bool(int, const QString &)> progress = [](int, const QString &) { return true; });
}
