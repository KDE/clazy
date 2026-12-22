/*
    SPDX-FileCopyrightText: 2016 Sergio Martins <smartins@kde.org>

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "ContextUtils.h"
#include "TypeUtils.h"
#include "clazy_stl.h"

#include <clang/AST/ASTContext.h>
#include <clang/AST/Decl.h>
#include <clang/AST/DeclBase.h>
#include <clang/AST/DeclCXX.h>
#include <clang/AST/DeclFriend.h>
#include <clang/AST/ParentMapContext.h>
#include <clang/AST/Stmt.h>
#include <clang/Basic/LLVM.h>
#include <clang/Basic/SourceLocation.h>
#include <clang/Basic/SourceManager.h>
#include <clang/Basic/Specifiers.h>
#include <llvm/Support/raw_ostream.h>

using namespace clang;

std::vector<DeclContext *> clazy::contextsForDecl(DeclContext *currentScope)
{
    std::vector<DeclContext *> decls;
    decls.reserve(20); // jump-start
    while (currentScope) {
        decls.push_back(currentScope);
        currentScope = currentScope->getParent();
    }

    return decls;
}

static std::string nameForContext(DeclContext *context)
{
    if (auto *ns = dyn_cast<NamespaceDecl>(context)) {
        return ns->getNameAsString();
    }
    if (auto *rec = dyn_cast<CXXRecordDecl>(context)) {
        return rec->getNameAsString();
    } else if (auto *method = dyn_cast<CXXMethodDecl>(context)) {
        return method->getNameAsString();
    } else if (isa<TranslationUnitDecl>(context)) {
        return {};
    } else {
        llvm::errs() << "Unhandled kind: " << context->getDeclKindName() << "\n";
    }

    return {};
}

llvm::SmallVector<UsingDirectiveDecl *, 4> clazy::visibleUsingDirectives(const SourceManager &sm, const DeclContext *scope, SourceLocation usageLoc)
{
    llvm::SmallVector<UsingDirectiveDecl *, 4> result;
    for (; scope; scope = scope->getParent()) {
        for (UsingDirectiveDecl *directive : scope->using_directives()) {
            if (sm.isBeforeInTranslationUnit(directive->getBeginLoc(), usageLoc)) {
                result.push_back(directive);
            }
        }
    }
    return result;
}

llvm::SmallVector<UsingDirectiveDecl *, 4> clazy::visibleUsingDirectives(ASTContext &context, const Stmt *stmt, SourceLocation usageLoc)
{
    const SourceManager &sm = context.getSourceManager();
    llvm::SmallVector<UsingDirectiveDecl *, 4> result;
    const Decl *innermostDecl = nullptr;

    // Clang doesn't register block-scope directives in any DeclContext, so look for them in the enclosing blocks
    for (auto parents = context.getParents(*stmt); !parents.empty(); parents = context.getParents(parents[0])) {
        if (const auto *decl = parents[0].get<Decl>(); decl && !innermostDecl) {
            innermostDecl = decl;
        }
        const auto *block = parents[0].get<CompoundStmt>();
        if (!block) {
            continue;
        }
        for (const Stmt *child : block->body()) {
            const auto *declStmt = dyn_cast<DeclStmt>(child);
            auto *directive = declStmt && declStmt->isSingleDecl() ? dyn_cast<UsingDirectiveDecl>(const_cast<Decl *>(declStmt->getSingleDecl())) : nullptr;
            if (directive && sm.isBeforeInTranslationUnit(directive->getBeginLoc(), usageLoc)) {
                result.push_back(directive);
            }
        }
    }

    if (innermostDecl) {
        result.append(visibleUsingDirectives(sm, innermostDecl->getDeclContext(), usageLoc));
    }
    return result;
}

std::string clazy::getMostNeededQualifiedName(const SourceManager &sourceManager,
                                              CXXMethodDecl *method,
                                              DeclContext *currentScope,
                                              SourceLocation usageLoc,
                                              bool honourUsingDirectives)
{
    if (!currentScope) {
        return method->getQualifiedNameAsString();
    }

    // All namespaces, classes, inner class qualifications
    auto methodContexts = clazy::contextsForDecl(method->getDeclContext());

    // Visible scopes in current scope
    auto visibleContexts = clazy::contextsForDecl(currentScope);

    // Collect using directives
    if (honourUsingDirectives) {
        for (UsingDirectiveDecl *directive : visibleUsingDirectives(sourceManager, currentScope, usageLoc)) {
            if (NamespaceDecl *ns = directive->getNominatedNamespace()) {
                visibleContexts.push_back(ns->getFirstDecl());
            }
        }
    }

    for (DeclContext *context : visibleContexts) {
        if (context != method->getParent()) { // Don't remove the most immediate
            auto it = std::ranges::find_if(methodContexts, [context](DeclContext *c) {
                if (c == context) {
                    return true;
                }
                auto *ns1 = dyn_cast<NamespaceDecl>(c);
                auto *ns2 = dyn_cast<NamespaceDecl>(context);
                return ns1 && ns2 && ns1->getQualifiedNameAsString() == ns2->getQualifiedNameAsString();
            });
            if (it != methodContexts.end()) {
                methodContexts.erase(it, it + 1);
            }
        }
    }

    std::string neededContexts;
    for (DeclContext *context : methodContexts) {
        neededContexts = nameForContext(context) + "::" + neededContexts;
    }

    const std::string result = neededContexts + method->getNameAsString();
    return result;
}

bool clazy::canTakeAddressOf(CXXMethodDecl *method, DeclContext *context, bool &isSpecialProtectedCase)
{
    isSpecialProtectedCase = false;
    if (!method || !method->getParent()) {
        return false;
    }

    if (method->getAccess() == clang::AccessSpecifier::AS_public) {
        return true;
    }

    if (!context) {
        return false;
    }

    CXXRecordDecl *contextRecord = nullptr;

    do {
        contextRecord = dyn_cast<CXXRecordDecl>(context);
        context = context->getParent();
    } while (contextRecord == nullptr && context);

    if (!contextRecord) { // If we're not inside a class method we can't take the address of a private/protected method
        return false;
    }

    CXXRecordDecl *record = method->getParent();
    if (record == contextRecord) {
        return true;
    }

    // We're inside a method belonging to a class (contextRecord).
    // Is contextRecord a friend of record ? Lets check:

    for (auto *fr : record->friends()) {
        TypeSourceInfo *si = fr->getFriendType();
        if (si) {
            const Type *t = si->getType().getTypePtrOrNull();
            const CXXRecordDecl *friendClass = t ? t->getAsCXXRecordDecl() : nullptr;
            if (friendClass == contextRecord) {
                return true;
            }
        }
    }

    // There's still hope, lets see if the context is nested inside the class we're trying to access
    // Inner classes can access private members of outer classes.
    DeclContext *it = contextRecord;
    do {
        it = it->getParent();
        if (it == record) {
            return true;
        }
    } while (it);

    if (method->getAccess() == clang::AccessSpecifier::AS_private) {
        return false;
    }

    if (method->getAccess() != clang::AccessSpecifier::AS_protected) { // shouldn't happen, must be protected at this point.
        return false;
    }

    // For protected there's still hope, since record might be a derived or base class
    if (clazy::derivesFrom(record, contextRecord)) {
        return true;
    }

    if (clazy::derivesFrom(contextRecord, record)) {
        isSpecialProtectedCase = true;
        return true;
    }

    return false;
}
