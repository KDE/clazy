#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtQml/QQmlEngine>

struct Foo : public QObject {};

void test()
{
     qmlRegisterType<Foo>("App", 1, 0, "Foo"); // OK
     qmlRegisterType<Foo>("App", 1, 0, "foo"); // Warn
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
struct Value { Q_GADGET };
void testValueType()
{
    qmlRegisterUncreatableType<Value>("App", 1, 0, "value", QStringLiteral("Provided by the model"));
}
#endif
