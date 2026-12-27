#pragma once

#include <QFileInfo>
#include <QTemporaryFile>

namespace Output {
QString saveNewFile(const QString &destination, auto write)
{
    const QFileInfo target(destination);
    QTemporaryFile file(target.absolutePath() + "/.writecanvas-XXXXXX");
    if (destination.isEmpty() || target.exists() || target.isSymLink() || !file.open())
        return "Choose a new file in a writable folder.";
    const auto error = write(file);
    if (!error.isEmpty())
        return error;
    if (file.error() != QFile::NoError || !file.flush() || !file.rename(destination))
        return "Cannot finish the export. Check available space and choose a new file.";
    file.setAutoRemove(false);
    return {};
}
}
