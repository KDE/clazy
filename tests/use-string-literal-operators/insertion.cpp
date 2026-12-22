#include "insertion.h"
#include <QtCore/QString> // The directive goes after this line
#ifdef __cplusplus
#include <QtCore/QByteArray>
#endif

// NOLINTNEXTLINE(clazy-use-string-literal-operators)
QString suppressed = QStringLiteral("x"); // OK, and the directive must not get lost with it

namespace Foo
{
QString first = QStringLiteral("x"); // Warn, this one adds the directive
#include "insertion_late.h"
}

void test()
{
    QString s = QStringLiteral("x"); // Warn
    QByteArray ba = QByteArrayLiteral("x"); // Warn
}

#include "insertion_late.h"
