//
// Created by xyc on 23-2-12.
//

#ifndef ASPECTC_ASPECTMAPCONTEXT_H
#define ASPECTC_ASPECTMAPCONTEXT_H
#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTTypeTraits.h"
#include "clang/AST/ParentMapContext.h"
namespace clang {
    class DynTypedNodeList;

class AspectMapContext {
public:
    AspectMapContext(ASTContext &Ctx);

    ~ AspectMapContext();

    /// Returns the parents of the given node (within the traversal scope).
    ///
    /// Note that this will lazily compute the parents of all nodes
    /// and store them for later retrieval. Thus, the first call is O(n)
    /// in the number of AST nodes.
    ///
    /// Caveats and FIXMEs:
    /// Calculating the parent map over all AST nodes will need to load the
    /// full AST. This can be undesirable in the case where the full AST is
    /// expensive to create (for example, when using precompiled header
    /// preambles). Thus, there are good opportunities for optimization here.
    /// One idea is to walk the given node downwards, looking for references
    /// to declaration contexts - once a declaration context is found, compute
    /// the parent map for the declaration context; if that can satisfy the
    /// request, loading the whole AST can be avoided. Note that this is made
    /// more complex by statements in templates having multiple parents - those
    /// problems can be solved by building closure over the templated parts of
    /// the AST, which also avoids touching large parts of the AST.
    /// Additionally, we will want to add an interface to already give a hint
    /// where to search for the parents, for example when looking at a statement
    /// inside a certain function.
    ///
    /// 'NodeT' can be one of Decl, Stmt, Type, TypeLoc,
    /// NestedNameSpecifier or NestedNameSpecifierLoc.
    template <typename NodeT> DynTypedNodeList getParents(const NodeT &Node);

    DynTypedNodeList getParents(const DynTypedNode &Node);

    /// Clear parent maps.
    void clear();

    TraversalKind getTraversalKind() const { return Traversal; }
    void setTraversalKind(TraversalKind TK) { Traversal = TK; }

    const Expr *traverseIgnored(const Expr *E) const;
    Expr *traverseIgnored(Expr *E) const;
    DynTypedNode traverseIgnored(const DynTypedNode &N) const;

    class ParentMap;

private:
    ASTContext &ASTCtx;
    TraversalKind Traversal = TK_AsIs;
    std::unique_ptr<ParentMap> Parents;
    /// Set when the AST has been mutated since Parents was built (rewrites
    /// orphan subtrees and add new nodes the map does not know about).
    bool MutatedSinceBuild = false;
    class parentMap;
public:
     bool updateParentMap(Stmt* , DynTypedNode ParentNode );
    void traverseDecl();
};


template <typename NodeT>
inline DynTypedNodeList AspectMapContext::getParents(const NodeT &Node) {
  return getParents(DynTypedNode::create(Node));
}



} // namespace clang

#endif //ASPECTC_ASPECTMAPCONTEXT_H
