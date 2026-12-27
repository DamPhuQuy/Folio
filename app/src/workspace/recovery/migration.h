#pragma once

#include <QStringList>
#include <stop_token>

namespace Migration {
struct Result {
    QString folder;
    QStringList paths;
    QStringList report;
    QString error;
};

Result convert(const QString &source, const QString &parent, std::stop_token stop = {});
}
