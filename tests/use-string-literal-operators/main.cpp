#include <QtCore/QByteArray>
#include <QtCore/QString>
#include <QtCore/QStringList>

using namespace Qt::StringLiterals;

#define CHECK(x) (void)(x)
#define CHECK_TWICE(x) (void)(x), (void)(x)
#define OUTER_CHECK(x) CHECK(x)
#define SOME_MACRO "x"
#define LIT QStringLiteral("x")
#define BYTES QByteArrayLiteral("x")
#define WRAPPER(x) QStringLiteral(x)
#define ALIAS QStringLiteral
#define L1_LIT QLatin1String("x")
#define QS_LIT u"x"_qs

void takesString(const QString &, int = 0);
void takesLatin1(QLatin1String);

struct Members {
    QString member = QStringLiteral("member"); // Warn
};

void testWarn(QString s = QStringLiteral("default argument"))
{
    // Every conversion
    s = QStringLiteral("x");
    QByteArray ba = QByteArrayLiteral("x");
    takesLatin1(QLatin1String("x"));
    takesLatin1(QLatin1StringView("x"));
    takesLatin1(QLatin1String{"x"});
    takesLatin1(QLatin1StringView{"x"});
    s = u"x"_qs;
    ba = "x"_qba;

    // Empty literals and whitespace
    s = QStringLiteral("");
    s = QStringLiteral( "x" );
    s = QStringLiteral(
        "x");

    // Raw strings, also with parentheses
    s = QStringLiteral(R"(a "quoted" (x))");
    ba = QByteArrayLiteral(R"x(a)")x");
    takesLatin1(QLatin1String(R"(raw)"));
    s = uR"(raw)"_qs;

    // Escapes and non-ASCII characters
    s = QStringLiteral("\xff");
    s = QStringLiteral("a\n\"%1\"").arg(1);
    s = QStringLiteral("é\u20ac");
    takesLatin1(QLatin1String("\xe9"));

    // Embedded NUL, both sides use the size of the literal
    s = QStringLiteral("a\0b");
    ba = QByteArrayLiteral("a\0b");

    // Arguments of other macros, only one warning each
    CHECK(QStringLiteral("x"));
    CHECK(QByteArrayLiteral("x"));
    CHECK_TWICE(QStringLiteral("x"));
    OUTER_CHECK(QStringLiteral("x"));

    // Nested in other expressions
    takesString(QStringLiteral("x"), 1);
    static const auto str = QStringLiteral("x");
    const QStringList list{QStringLiteral("a"), QStringLiteral("b")};
    auto lambda = [] {
        return QStringLiteral("x");
    };
    QLatin1String v = QLatin1String("x");
}

template<typename T>
QString testTemplate(T)
{
    return QStringLiteral("x"); // Warn once
}

void instantiate()
{
    testTemplate(1);
    testTemplate('c');
}

void testDontWarn()
{
    // Already modern
    QString s = u"x"_s;
    QByteArray ba = "x"_ba;
    takesLatin1("x"_L1);

    // Concatenated literals
    s = QStringLiteral("a" "b");
    takesLatin1(QLatin1String("a" "b"));
    s = u"a" u"b"_qs;

    // Other macros as argument
    s = QStringLiteral(SOME_MACRO);
    s = QStringLiteral("a" SOME_MACRO);
    ba = QByteArrayLiteral(SOME_MACRO);
    takesLatin1(QLatin1String(SOME_MACRO));

    // Already has an encoding prefix
    s = QStringLiteral(u"x");
    ba = QByteArrayLiteral(u8"x");

    // The fix-it would drop the comment
    s = QStringLiteral(/* comment */ "x");
    s = QStringLiteral("x" /* comment */);
    takesLatin1(QLatin1String("x" /* comment */));

    // Comes from a macro body
    s = LIT;
    CHECK(LIT);
    ba = BYTES;
    s = WRAPPER("x");
    s = ALIAS("x");
    takesLatin1(L1_LIT);
    s = QS_LIT;

    // Only the two macros are supported inside of other macros
    CHECK(QLatin1String("x"));
    CHECK(u"x"_qs);

    // QLatin1String stops at the NUL, _L1 doesn't
    takesLatin1(QLatin1String("a\0b"));

    // Declarations and other constructors
    QLatin1String v("x");
    QLatin1String v2{"x"};
    takesLatin1(QLatin1String("x", 1));
    takesLatin1(QLatin1String(ba));
}

namespace OtherLibrary
{
int operator""_qba(const char *, size_t);
}

void testOtherOperator()
{
    using OtherLibrary::operator""_qba;
    int i = "x"_qba; // OK, not from Qt
}
