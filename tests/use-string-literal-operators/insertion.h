#pragma once

#include <QtCore/QString>

inline QString fromHeader()
{
    return QStringLiteral("x"); // Warn, without fix-it. The directive isn't added to headers
}
