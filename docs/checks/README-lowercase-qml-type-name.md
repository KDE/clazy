# lowercase-qml-type-name

Warns when the QML name of a `QObject`-derived type registered with `qmlRegisterType()`
or `qmlRegisterUncreatableType()` does not start with an uppercase letter.

QML value types, such as classes declared with `Q_GADGET`, are exempt from this
check because Qt requires their names to start with a lowercase letter. See Qt's
[Registering Value Types](https://doc.qt.io/qt-6/qtqml-cppintegration-definetypes.html#registering-value-types).
