#include "document/names.h"

#include <QDir>
#include <QRegularExpression>
#include <QSet>

namespace Files {
static const QRegularExpression invalid(R"([\x00-\x1f<>:"/\\|?*])");

static bool reserved(const QString &name)
{
    static const QRegularExpression device(
        R"(^(CON|PRN|AUX|NUL|CONIN\$|CONOUT\$|COM[1-9¹²³]|LPT[1-9¹²³])$)",
        QRegularExpression::CaseInsensitiveOption);
    return name.startsWith('.') || device.match(name.section('.', 0, 0).trimmed()).hasMatch();
}

QString nameError(const QString &name)
{
    if (name.trimmed().isEmpty())
        return "Enter a name.";
    if (!name.isValidUtf16() || name.contains(invalid))
        return R"(Remove control characters and these symbols  < > : " / \ | ? *)";
    if (reserved(name))
        return "Choose a name without a leading dot or a reserved device name.";
    if (name.endsWith('.') || name != name.trimmed())
        return "Remove the final dot or surrounding spaces.";
    if (name.toUtf8().size() > 255)
        return "Shorten the name to fit 255 UTF-8 bytes.";
    return {};
}

static QString shorten(QString name, int bytes)
{
    auto utf8 = name.toUtf8();
    if (utf8.size() <= bytes)
        return name;
    while (bytes && (utf8.at(bytes) & 0xc0) == 0x80)
        --bytes;
    return QString::fromUtf8(utf8.constData(), bytes);
}

QString safeName(QString name)
{
    name = shorten(name.normalized(QString::NormalizationForm_C).trimmed().replace(invalid, "_"), 230);
    while (name.endsWith('.') || (!name.isEmpty() && name.back().isSpace()))
        name.chop(1);
    if (name.isEmpty())
        return "Untitled";
    return reserved(name) ? '_' + name : name;
}

static QString key(const QString &name)
{
    return name.normalized(QString::NormalizationForm_C).toCaseFolded();
}

static QSet<QString> taken(const QString &folder)
{
    QSet<QString> names;
    const auto entries = QDir(folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (const auto &entry : entries)
        names.insert(key(entry));
    return names;
}

bool exists(const QString &folder, const QString &name)
{
    return taken(folder).contains(key(name));
}

QString uniquePath(const QString &folder, const QString &name)
{
    const auto names = taken(folder);
    const int dot = name.lastIndexOf('.');
    const auto suffix = dot > 0 && name.mid(dot).toUtf8().size() < 128 ? name.mid(dot) : QString();
    const auto stem = name.chopped(suffix.size());
    auto candidate = name;
    for (int n = 1; names.contains(key(candidate)); ++n) {
        const auto tail = QString(" (%1)").arg(n) + suffix;
        candidate = shorten(stem, 255 - tail.toUtf8().size()) + tail;
    }
    return QDir(folder).filePath(candidate);
}
}
