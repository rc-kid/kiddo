#include <kiddo/dolang/ast_typechecker.h>

#undef TRY 
/** Tries the given expression. Returns null immediately if it fails.
 */
#define TRY(EXPR) ({ auto kiddo_try_result = EXPR; if (pgm_.hasError()) return nullptr; std::move(kiddo_try_result); })


namespace kiddo::dolang2::ast {

    // normal ast

    Type const * Typechecker::checkNode(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = check ## TYPE(static_cast<ast::TYPE *>(node)); break;
            CASE(Block)
            CASE(Function)

#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind());
                UNIMPLEMENTED;
        }
        node->type_ = t;
        return t;
    }

    Type const * Typechecker::checkBlock(Block * node) {
        for (Node * child : * node)
            TRY(checkNode(child));
        return pgm_.voidType();
    }

    Type const * Typechecker::checkFunction(Function * node) {
        // resolve the signature - first the return type, then the arguments
        Type const * returnType = pgm_.voidType();
        if (node->returnTypeAst() != nullptr)
            returnType = TRY(checkType(node->returnTypeAst()));
        // args
        std::vector<Type const *> args;
        for (Arg * arg : * node)
            args.push_back(TRY(checkType(arg->typeAst())));
        Type::Function const * fType = pgm_.functionType(returnType, std::move(args));
        // TODO enterthe function, typecheck the body
        // TODO 
        return fType;
    }

    // types 

    Type const * Typechecker::checkType(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = checkType ## TYPE(static_cast<ast::TYPE *>(node)); break;


#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind());
                UNIMPLEMENTED;
        }
        node->type_ = t;
        return t;
    }

    // patterns

    Type const * Typechecker::checkPattern(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = checkPattern ## TYPE(static_cast<ast::TYPE *>(node)); break;


#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind());
                UNIMPLEMENTED;
        }
        node->type_ = t;
        return t;
    }



} // namespace kiddo::dolang2::ast
