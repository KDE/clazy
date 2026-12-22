/*
    SPDX-FileCopyrightText: 2026 Waqar Ahmed <waqar.17a@gmail.com>
    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#ifndef CLAZY_USE_STRING_LITERAL_OPERATORS_H
#define CLAZY_USE_STRING_LITERAL_OPERATORS_H

#include "checkbase.h"

#include <llvm/ADT/DenseSet.h>

#include <optional>

/**
 * Suggests the literal operators from Qt::StringLiterals instead of QStringLiteral and friends.
 *
 * See README-use-string-literal-operators.md for more info.
 */
class UseStringLiteralOperators : public CheckBase
{
public:
    using CheckBase::CheckBase;
    void VisitStmt(clang::Stmt *stmt) override;

private:
    struct Conversion;
    static const Conversion *conversionFor(llvm::StringRef from);

    void checkMacro(const clang::StringLiteral *literal);
    void checkLatin1String(const clang::Expr *construction, const clang::TypeSourceInfo *writtenType, clang::SourceRange parens, const clang::Expr *arg);
    void checkDeprecatedSuffix(const clang::UserDefinedLiteral *literal);

    /// Suggests replacing range, which wraps literal, unless argumentText is anything but one plain string literal token
    void checkWrappedLiteral(const Conversion &conversion, const clang::StringLiteral *literal, clang::CharSourceRange range, llvm::StringRef argumentText);
    void warn(const Conversion &conversion, const clang::Stmt *stmt, clang::CharSourceRange range, const std::string &replacement);

    /// Where to add a using directive for the whole main file. Invalid if there's no safe place.
    clang::SourceLocation directiveInsertionLoc();

    // The directive must only be added once per file, clang-apply-replacements doesn't merge the insertions of different warnings
    std::optional<clang::SourceLocation> m_directiveInsertionLoc;
    bool m_directiveInserted = false;

    // Macro arguments can appear several times in the AST, QByteArrayLiteral for example uses its argument twice
    llvm::DenseSet<clang::SourceLocation> m_visitedLocations;
};

#endif
