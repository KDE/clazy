// Conditional, so that there's no safe place to insert a directive
#ifdef __cplusplus
#include <QtCore/QString>
#endif

void noDirective()
{
    QString s = QStringLiteral("x"); // Warn, without fix-it
    s = u"x"_qs; // Warn, without fix-it
    QLatin1String l = QLatin1String("x"); // Warn, without fix-it
}

void functionLocal()
{
    QString s = QStringLiteral("before"); // Warn, without fix-it
    using namespace Qt::StringLiterals;
    s = QStringLiteral("x"); // Warn, with fix-it
    if (s.isEmpty()) {
        s = QStringLiteral("nested"); // Warn, with fix-it
    }
    auto lambda = [] {
        return QStringLiteral("lambda"); // Warn, with fix-it
    };
}

void siblingBlock()
{
    {
        using namespace Qt::StringLiterals;
        QString s = QStringLiteral("x"); // Warn, with fix-it
    }
    QString s = QStringLiteral("x"); // Warn, without fix-it
}

namespace Foo
{
QString before = QStringLiteral("x"); // Warn, without fix-it
using namespace Qt;
QString after = QStringLiteral("x"); // Warn, with fix-it

struct Bar {
    QString method();
    QString member = QStringLiteral("x"); // Warn, with fix-it
};
}

// Out of line, but names are looked up in Foo
QString Foo::Bar::method()
{
    return QStringLiteral("x"); // Warn, with fix-it
}

namespace Foo
{
QString reopened = QStringLiteral("x"); // Warn, with fix-it
}

QString outsideOfFoo = QStringLiteral("x"); // Warn, without fix-it

void literalsNamespace()
{
    using namespace Qt::Literals;
    QString s = QStringLiteral("x"); // Warn, with fix-it
}

void fullNamespace()
{
    using namespace Qt::Literals::StringLiterals;
    QString s = QStringLiteral("x"); // Warn, with fix-it
}

namespace Unrelated
{
namespace StringLiterals
{
}
}

void unrelatedNamespace()
{
    using namespace Unrelated::StringLiterals;
    QString s = QStringLiteral("x"); // Warn, without fix-it
}
