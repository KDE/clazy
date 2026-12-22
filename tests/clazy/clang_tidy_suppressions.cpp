#include <QtCore/QString>
#include <QtCore/QList>
#include <QtCore/QDateTime>

void testClangTidySuppressionsSameLine()
{
    QString s = "linting for line disabled"; // NOLINT 
    if (s == "supressed nonexistent") {} // NOLINT(clazy-bla)
    if (s == "supressed all clazy checks") {} // NOLINT(clazy-*)
    if (s == "suppressed this check by name" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {} // NOLINT(clazy-qstring-allocations)
}

void testClangTidySuppressionsNextLine()
{
    // NOLINTNEXTLINE
    QString s = "linting for line disabled";
    // NOLINTNEXTLINE(clazy-bla)
    if (s == "supressed nonexistent") {}
    // NOLINTNEXTLINE(clazy-*)
    if (s == "supressed all clazy checks") {}
    // NOLINTNEXTLINE(clazy-qstring-allocations)
    if (s == "suppressed this check by name" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {}
}

void testRegionSupression()
{
    // NOLINTBEGIN
    QString s = "linting disabled";
    QString s1 = "linting disabled";
    QDateTime::currentDateTime().toSecsSinceEpoch();
    // NOLINTEND

    // NOLINTBEGIN(clazy-qdatetime-utc)
    QString warnme = "";
    const int suppressMe = QDateTime::currentDateTime().toSecsSinceEpoch();
    // NOLINTEND(clazy-qdatetime-utc)
}

void testMultipleChecksInOneComment()
{
    QString s;
    if (s == "suppressed both checks" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {} // NOLINT(clazy-qstring-allocations,clazy-qdatetime-utc)
    // NOLINTNEXTLINE(clazy-qstring-allocations,clazy-qdatetime-utc)
    if (s == "suppressed both checks" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {}
}

void testAllWarningsOfLineSuppressed()
{
    if (QString("suppressed") == "both warnings") {} // NOLINT
    // NOLINTNEXTLINE
    if (QString("suppressed") == "both warnings") {}
}

void testNestedRegionSuppression()
{
    QString s;
    // NOLINTBEGIN(clazy-qdatetime-utc)
    // NOLINTBEGIN(clazy-qstring-allocations)
    if (s == "suppressed by inner region" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {}
    // NOLINTEND(clazy-qstring-allocations)
    // NOLINTEND(clazy-qdatetime-utc)
}

void testLineSuppressionInsideRegion()
{
    QString s;
    // NOLINTBEGIN(clazy-qdatetime-utc)
    if (s == "suppressed by line and region" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {} // NOLINT(clazy-qstring-allocations)
    // NOLINTEND(clazy-qdatetime-utc)
}

void testRegionSuppressionOfOtherTool()
{
    // NOLINTBEGIN(bugprone-unused-return-value)
    QString warnme = "not suppressed, region only names a check of another tool";
    // NOLINTEND(bugprone-unused-return-value)
}

void testWhitespaceInCheckList()
{
    QString s;
    if (s == "suppressed both checks" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {} // NOLINT( clazy-qstring-allocations , clazy-qdatetime-utc )
    // NOLINTNEXTLINE(clazy-qstring-allocations, clazy-qdatetime-utc)
    if (s == "suppressed both checks" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {}

    // Whitespace does not have to be the same for begin and end
    // NOLINTBEGIN(clazy-qstring-allocations, clazy-qdatetime-utc)
    if (s == "suppressed both checks" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {}
    // NOLINTEND( clazy-qstring-allocations,clazy-qdatetime-utc )

    // Whitespace before the parenthesis is not part of the syntax, this is a plain NOLINT
    if (s == "suppressed all checks" && QDateTime::currentDateTime().toSecsSinceEpoch() < 0) {} // NOLINT (clazy-bla)
}
