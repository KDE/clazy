/*
    SPDX-FileCopyrightText: 2026 Waqar Ahmed <waqar.17a@gmail.com>
    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "use-string-literal-operators.h"
#include "ContextUtils.h"
#include "FixItUtils.h"
#include "MacroUtils.h"
#include "PreProcessorVisitor.h"
#include "StringUtils.h"

#include <clang/AST/AST.h>
#include <clang/Lex/Lexer.h>
#include <llvm/ADT/STLExtras.h>

using namespace clang;

struct UseStringLiteralOperators::Conversion {
    StringRef from; // The name of a macro or class, or a literal suffix
    StringRef suffix;
    bool isUtf16; // Whether the operator takes a u"" literal
    bool sizeFromStrlen; // Whether the original stops at the first NUL, while the operator uses the whole literal
};

const UseStringLiteralOperators::Conversion *UseStringLiteralOperators::conversionFor(StringRef from)
{
    static const Conversion conversions[] = {
        {"QStringLiteral", "_s", true, false},
        {"QByteArrayLiteral", "_ba", false, false},
        {"QLatin1String", "_L1", false, true},
        {"QLatin1StringView", "_L1", false, true},
        {"_qs", "_s", true, false},
        {"_qba", "_ba", false, false},
    };
    const auto *it = llvm::find_if(conversions, [from](const Conversion &conversion) {
        return conversion.from == from;
    });
    return it == std::end(conversions) ? nullptr : it;
}

namespace
{
const NamespaceDecl *parentNamespace(const NamespaceDecl *ns)
{
    return dyn_cast<NamespaceDecl>(ns->getParent());
}

// Whether ns is Qt, Qt::Literals or Qt::Literals::StringLiterals. Whatever is around Qt is ignored, to support QT_NAMESPACE.
bool isQtStringLiteralsNamespace(const NamespaceDecl *ns)
{
    for (const StringRef inlineNamespace : {"StringLiterals", "Literals"}) {
        if (ns && ns->getName() == inlineNamespace) {
            ns = parentNamespace(ns);
        }
    }
    return ns && ns->getName() == "Qt";
}

const NamespaceDecl *lookupNamespace(const DeclContext *scope, StringRef name, ASTContext &context)
{
    for (const NamedDecl *decl : scope->lookup(&context.Idents.get(name))) {
        if (const auto *ns = dyn_cast<NamespaceDecl>(decl)) {
            return ns;
        }
    }
    return nullptr;
}

// Whether `using namespace Qt::StringLiterals;` compiles at loc, which must be at file scope
bool canNameStringLiteralsAt(SourceLocation loc, ASTContext &context)
{
    const TranslationUnitDecl *tu = context.getTranslationUnitDecl();
    const NamespaceDecl *ns = lookupNamespace(tu, "Qt", context);
    for (const UsingDirectiveDecl *directive : tu->using_directives()) {
        if (!ns) { // With QT_NAMESPACE, qglobal.h has a using directive for it
            ns = lookupNamespace(directive->getNominatedNamespace(), "Qt", context);
        }
    }
    for (const StringRef inlineNamespace : {"Literals", "StringLiterals"}) {
        ns = ns ? lookupNamespace(ns, inlineNamespace, context) : nullptr;
    }
    return ns && llvm::any_of(ns->redecls(), [&](const NamespaceDecl *redecl) {
               return context.getSourceManager().isBeforeInTranslationUnit(redecl->getBeginLoc(), loc);
           });
}

// Whether text consists of just the string literal token at loc, without encoding prefix or suffix.
// This excludes concatenated literals, other macros and comments, which the replacement would drop.
bool isPlainLiteralToken(StringRef text, SourceLocation loc, const SourceManager &sm, const LangOptions &lo)
{
    Token token;
    if (text.empty() || Lexer::getRawToken(loc, token, sm, lo)) {
        return false;
    }
    return token.is(tok::string_literal) && !token.hasUDSuffix() && sm.getCharacterData(loc) == text.data() && token.getLength() == text.size();
}
}

void UseStringLiteralOperators::VisitStmt(Stmt *stmt)
{
    const PreProcessorVisitor *preProcessorVisitor = m_context->preprocessorVisitor;
    if (!preProcessorVisitor || preProcessorVisitor->qtVersion() < 60400) {
        return; // The operators were introduced in Qt 6.4
    }

    // Plain constructor calls, like the one in `QLatin1String s("x")`, are declarations or implicit conversions
    if (const auto *literal = dyn_cast<StringLiteral>(stmt)) {
        checkMacro(literal);
    } else if (const auto *cast = dyn_cast<CXXFunctionalCastExpr>(stmt)) {
        checkLatin1String(cast, cast->getTypeInfoAsWritten(), {cast->getLParenLoc(), cast->getRParenLoc()}, cast->getSubExprAsWritten());
    } else if (const auto *temporary = dyn_cast<CXXTemporaryObjectExpr>(stmt); temporary && temporary->getNumArgs() == 1) {
        checkLatin1String(temporary, temporary->getTypeSourceInfo(), temporary->getParenOrBraceRange(), temporary->getArg(0));
    } else if (const auto *userDefinedLiteral = dyn_cast<UserDefinedLiteral>(stmt)) {
        checkDeprecatedSuffix(userDefinedLiteral);
    }
}

void UseStringLiteralOperators::checkMacro(const StringLiteral *literal)
{
    // Walk from the innermost macro outwards, e.g. QT_UNICODE_LITERAL -> QStringLiteral
    for (SourceLocation loc = literal->getBeginLoc(); loc.isMacroID(); loc = sm().getImmediateMacroCallerLoc(loc)) {
        const SourceLocation bodyLoc = sm().isMacroArgExpansion(loc) ? sm().getImmediateExpansionRange(loc).getBegin() : loc;
        const CharSourceRange invocation = sm().getImmediateExpansionRange(bodyLoc);
        const StringRef macroName = getSourceText(CharSourceRange::getTokenRange(sm().getSpellingLoc(invocation.getBegin())));
        if (const Conversion *conversion = conversionFor(macroName)) {
            checkWrappedLiteral(*conversion, literal, invocation, clazy::macroArgumentsText(invocation, sm(), lo()));
            return;
        }
    }
}

void UseStringLiteralOperators::checkLatin1String(const Expr *construction, const TypeSourceInfo *writtenType, SourceRange parens, const Expr *arg)
{
    const auto *literal = dyn_cast<StringLiteral>(arg->IgnoreParenImpCasts());
    if (!literal || parens.isInvalid()) {
        return;
    }

    // One of the two names is a typedef for the other one, depending on the Qt version
    const auto *typedefType = writtenType->getType()->getAs<TypedefType>();
    const NamedDecl *type = typedefType ? typedefType->getDecl() : static_cast<const NamedDecl *>(writtenType->getType()->getAsCXXRecordDecl());
    const Conversion *conversion = type ? conversionFor(clazy::name(type)) : nullptr;
    if (!conversion) {
        return;
    }

    const auto argumentRange = CharSourceRange::getCharRange(parens.getBegin().getLocWithOffset(1), parens.getEnd());
    checkWrappedLiteral(*conversion, literal, CharSourceRange::getTokenRange(construction->getSourceRange()), getSourceText(argumentRange).trim());
}

void UseStringLiteralOperators::checkDeprecatedSuffix(const UserDefinedLiteral *literal)
{
    const Conversion *conversion = literal->getUDSuffix() ? conversionFor(literal->getUDSuffix()->getName()) : nullptr;
    if (!conversion) {
        return;
    }

    // Other libraries can have operators with the same name
    const FunctionDecl *literalOperator = literal->getDirectCallee();
    const auto *ns = literalOperator ? dyn_cast<NamespaceDecl>(literalOperator->getDeclContext()) : nullptr;
    if (!ns || ns->getName() != "QtLiterals") {
        return;
    }

    // In concatenated literals each token can have the suffix
    const auto *cooked = dyn_cast<StringLiteral>(literal->getCookedLiteral()->IgnoreImpCasts());
    if (!cooked || cooked->getNumConcatenated() != 1) {
        return;
    }

    const SourceLocation suffixLoc = literal->getUDSuffixLoc();
    const auto suffixRange = CharSourceRange::getCharRange(suffixLoc, suffixLoc.getLocWithOffset(conversion->from.size()));
    warn(*conversion, literal, suffixRange, conversion->suffix.str());
}

void UseStringLiteralOperators::checkWrappedLiteral(const Conversion &conversion, const StringLiteral *literal, CharSourceRange range, StringRef argumentText)
{
    // QStringLiteral prepends an empty u"" literal, so the user's token is the last one
    const SourceLocation tokenLoc = sm().getSpellingLoc(literal->getStrTokenLoc(literal->getNumConcatenated() - 1));
    if (!isPlainLiteralToken(argumentText, tokenLoc, sm(), lo())) {
        return;
    }

    if (conversion.sizeFromStrlen && literal->getBytes().contains('\0')) {
        return; // The operator would return a longer string
    }

    warn(conversion, literal, range, ((conversion.isUtf16 ? "u" : "") + argumentText + conversion.suffix).str());
}

SourceLocation UseStringLiteralOperators::directiveInsertionLoc()
{
    if (!m_directiveInsertionLoc) {
        m_directiveInsertionLoc = SourceLocation();
        // Includes after the first declaration can be inside of a namespace, or be a moc file at the end
        for (const Decl *decl : astContext()->getTranslationUnitDecl()->decls()) {
            const SourceLocation declLoc = sm().getExpansionLoc(decl->getBeginLoc());
            if (declLoc.isValid() && sm().isInMainFile(declLoc)) {
                const SourceLocation loc = m_context->preprocessorVisitor->endOfLastUnconditionalIncludeBefore(declLoc);
                if (loc.isValid() && canNameStringLiteralsAt(loc, *astContext())) {
                    m_directiveInsertionLoc = loc;
                }
                break;
            }
        }
    }
    return *m_directiveInsertionLoc;
}

void UseStringLiteralOperators::warn(const Conversion &conversion, const Stmt *stmt, CharSourceRange range, const std::string &replacement)
{
    // Inside a macro body the fix-it would change the #define
    if (range.getBegin().isMacroID() || range.getEnd().isMacroID()) {
        return;
    }

    if (!m_visitedLocations.insert(range.getBegin()).second) {
        return;
    }

    std::string message = ((conversion.isUtf16 ? "Use u\"...\"" : "Use \"...\"") + conversion.suffix + " instead of " + conversion.from).str();
    std::vector<FixItHint> fixits;
    bool insertsDirective = false;
    const bool isInMainFile = sm().isInMainFile(range.getBegin());
    const auto directives = clazy::visibleUsingDirectives(*astContext(), stmt, range.getBegin());
    if (llvm::any_of(directives, [&](const UsingDirectiveDecl *directive) {
            // A header can't rely on directives from other files, they might not be there in the next file that includes it
            return isQtStringLiteralsNamespace(directive->getNominatedNamespace())
                && (isInMainFile || sm().isWrittenInSameFile(sm().getExpansionLoc(directive->getBeginLoc()), range.getBegin()));
        })) {
        fixits.push_back(FixItHint::CreateReplacement(range, replacement));
    } else if (isInMainFile && directiveInsertionLoc().isValid()) {
        fixits.push_back(FixItHint::CreateReplacement(range, replacement));
        if (!m_directiveInserted) {
            fixits.push_back(clazy::createInsertion(directiveInsertionLoc(), "\n\nusing namespace Qt::StringLiterals;"));
            insertsDirective = true;
        }
    } else {
        // Not added to headers, it would affect every file that includes them
        message += " (add 'using namespace Qt::StringLiterals;' to enable the fix-it)";
    }
    // A suppressed warning doesn't insert anything
    if (emitWarning(range.getBegin(), message, fixits) && insertsDirective) {
        m_directiveInserted = true;
    }
}
