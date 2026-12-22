# use-string-literal-operators

Suggests the string literal operators from `Qt::StringLiterals` instead of the older macros, classes and operators.
They are shorter, aren't macros and create the same objects. This check requires Qt 6.4 or later.

| From | To |
|---|---|
| `QStringLiteral("x")` | `u"x"_s` |
| `QByteArrayLiteral("x")` | `"x"_ba` |
| `QLatin1String("x")`, `QLatin1StringView("x")` | `"x"_L1` |
| `u"x"_qs` (deprecated in Qt 6.8) | `u"x"_s` |
| `"x"_qba` (deprecated in Qt 6.8) | `"x"_ba` |

#### Fixits

This check supports a fixit to rewrite your code. See the README.md on how to enable it.

The operators need a using directive. If none is visible, the fixit adds this one after the includes of the `.cpp` file:

    using namespace Qt::StringLiterals;

It's only added once per file, by the fixit of the first warning. If you apply fixits one by one, for example in an IDE,
apply that one too.

You only get the warning, without a fixit, if there's no visible directive and no safe place to add one:

- In headers, since the directive would affect every file that includes them. Add it yourself if you want to port them,
  for example inside of a function. The directive has to be in the header itself, one from another file doesn't count.
- If the file has no `#include` before its first declaration, or only ones inside of an `#if`
- If the Qt headers are only included after that place

An existing `using namespace` with `Qt`, `Qt::Literals` or `Qt::Literals::StringLiterals` is recognized too, at file scope,
in a namespace around the code or in a block around it. Individual using declarations
(`using Qt::StringLiterals::operator""_s;`) and directives that are only reachable through another namespace aren't.
If the file has its own `operator""_s`, `operator""_ba` or `operator""_L1`, the result can be ambiguous.

#### Left alone

- Concatenated literals: `QStringLiteral("a" "b")`
- Arguments that are or contain another macro: `QStringLiteral(PROJECT_NAME)`
- Literals that already have an encoding prefix: `QStringLiteral(u"x")`
- Arguments with a comment: `QStringLiteral("x" /* comment */)`
- Code that comes from a macro body: `#define NAME QStringLiteral("x")`
- `QLatin1String`, `QLatin1StringView`, `_qs` and `_qba` inside of macro arguments. `QStringLiteral` and
  `QByteArrayLiteral` are supported there, for example in `QCOMPARE(s, QStringLiteral("x"))`.
- `QLatin1String` literals with an embedded NUL: `QLatin1String("a\0b")` stops at the NUL and has size 1, while
  `"a\0b"_L1` has size 3
- Declarations: `QLatin1String s("x");`
