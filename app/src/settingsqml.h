#pragma once

#include "settings/settings.h"
#include <QQmlEngine>

struct SettingsQml {
    Q_GADGET
    QML_FOREIGN(Settings)
    QML_NAMED_ELEMENT(FolioSettings)
};
