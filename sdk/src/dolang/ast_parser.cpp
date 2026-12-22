#include <kiddo/dolang/ast_parser.h>

#undef TRY 
/** Tries the given expression. Returns null immediately if it fails.
 */
#define TRY(EXPR) ({ auto kiddo_try_result = EXPR; if (root_.hasError()) return nullptr; std::move(kiddo_try_result); })

/** Pops the next token, which must be of the given kind, otherwise raises the error and returns nullptr from the enclosing function. 
 */
#define POP(TOKEN_KIND) ({ auto result = pop(); \
    if (result.kind != TOKEN_KIND) return unexpectedTokenError(result, STR("Expected " << TOKEN_KIND << ", got " << result.kind)); \
    std::move(result); })


namespace kiddo::dolang2::ast {

    void Parser::PROGRAM() {
        if (! eof()) {
            auto child = TOP_DECL();
            if (root_.hasError())
                return;
            root_.root()->addChild(std::move(child));
            while (condPop(TokenKind::Newline)) {
                child = TOP_DECL();
                if (root_.hasError())
                    return;
                root_.root()->addChild(std::move(child));
            }
        }
        // nothing but the end of file can follow the last declaration
        if (! eof()) {
            unexpectedTokenError(top(), STR("Expected end of line, got " << top().kind));
        }
    }

    unique_ptr<Block> Parser::BLOCK() {
        markBlockStart();
        auto result = std::make_unique<ast::Block>(top().loc);
        POP(TokenKind::Indent);
        result->addChild(TRY(STATEMENT()));
        while (condPop(TokenKind::Newline))
            result->addChild(TRY(STATEMENT()));
        POP(TokenKind::Dedent);
        return result;
    }

    unique_ptr<Node> Parser::TOP_DECL() {
        switch (top().kind) {
            case TokenKind::kwUse:
                return USE_DECL();
            case TokenKind::kwGlobal:
                return GLOBAL_DECL();
            case TokenKind::kwConst:
                return CONST_DECL();
            case TokenKind::kwFun:
                return FUN_DECL();
            case TokenKind::kwType:
                return TYPE_DECL();
            case TokenKind::kwEnum:
                return ENUM_DECL();
            default:
                return EXPR_STMT();
        }
    }

    unique_ptr<Node> Parser::USE_DECL() {
        Location l = POP(TokenKind::kwUse).loc;
        return std::make_unique<UseDecl>(l, POP(TokenKind::Identifier).asSymbol());
    }

    unique_ptr<GlobalDecl> Parser::GLOBAL_DECL() {
        POP(TokenKind::kwGlobal);
        auto result = std::make_unique<ast::GlobalDecl>(POP(TokenKind::Identifier));
        if (condPop(TokenKind::opColon))
            result->setTypeAst(TRY(TYPE()));
        if (condPop(TokenKind::opAssign))
            result->setValue(TRY(EXPR()));
        return result;
    }

    unique_ptr<ConstDecl> Parser::CONST_DECL() {
        POP(TokenKind::kwConst);
        auto result = std::make_unique<ast::ConstDecl>(POP(TokenKind::Identifier));
        if (condPop(TokenKind::opColon))
            result->setTypeAst(TRY(TYPE()));
        if (condPop(TokenKind::opAssign))
            result->setValue(TRY(EXPR()));
        return result;
    }

    unique_ptr<Node> Parser::FUN_DECL() {
        UNIMPLEMENTED;
        Location l = POP(TokenKind::kwFun).loc;
        auto name = std::make_unique<ast::Identifier>(POP(TokenKind::Identifier));
        unique_ptr<ast::Lambda> result;
        if (condPop(TokenKind::opDot)) {
            auto name2 = std::make_unique<ast::Identifier>(POP(TokenKind::Identifier));
            result = std::make_unique<ast::Method>(l, std::move(name), std::move(name2));
        } else {
            result = std::make_unique<ast::Function>(l, std::move(name));
        }
        auto argParser = [this]() -> unique_ptr<Arg> { 
            auto result = std::make_unique<Arg>(POP(TokenKind::Identifier)); 
            if (condPop(TokenKind::opColon))
                result->setTypeAst(TRY(TYPE()));
            if (condPop(TokenKind::opAssign))
                result->setDefaultValue(TRY(EXPR()));
            return result;
        };
        POP(TokenKind::opParOpen);
        TRY(LIST<Arg>(result.get(), TokenKind::opParClose, argParser));
        POP(TokenKind::opParClose);
        if (condPop(TokenKind::opArrow)) {
            if (condPop(TokenKind::kwOptional))
                result->setReturnOptional(true);
            result->setReturnTypeAst(TRY(TYPE()));
        }
       return result;
    }

    unique_ptr<Node> Parser::TYPE_DECL() {
        UNIMPLEMENTED;
        /*
        Location l = POP(TokenKind::kwType).loc;
        auto result = std::make_unique<ast::TypeDecl>(l, POP(TokenKind::Identifier).asSymbol());
        if (condPop(TokenKind::kwExtends))
            result->setBase(POP(TokenKind::Identifier).asSymbol());
        POP(TokenKind::opAssign);
        auto fields = std::make_unique<ast::List>(POP(TokenKind::opParOpen).loc);
        if (! LIST(fields.get(), TokenKind::opParClose, &Parser::FIELD_DECL))
            return nullptr;
        POP(TokenKind::opParClose);
        result->setChild(result->fields, std::move(fields));
        return result;
        */
    }

    unique_ptr<Node> Parser::ENUM_DECL() {
        UNIMPLEMENTED;
        /*
        Location l = POP(TokenKind::kwEnum).loc;
        auto result = std::make_unique<ast::EnumDecl>(l, POP(TokenKind::Identifier).asSymbol());
        POP(TokenKind::opAssign);
        auto values = std::make_unique<ast::List>(POP(TokenKind::opParOpen).loc);
        if (! LIST(values.get(), TokenKind::opParClose, &Parser::ENUM_VALUE))
            return nullptr;
        POP(TokenKind::opParClose);
        result->setChild(result->values, std::move(values));
        return result;
        */
    }

    // statememts

    unique_ptr<Node> Parser::STATEMENT() {
        switch (top().kind) {
            case TokenKind::kwLet:
                return LET_DECL();
            case TokenKind::kwConst:
                return CONST_DECL();
            case TokenKind::kwIf:
                return IF_STMT();
            case TokenKind::kwMatch:
                return MATCH_STMT();
            case TokenKind::kwWhile:
                return WHILE_STMT();
            case TokenKind::kwFor:
                return FOR_STMT();
            case TokenKind::kwReturn:
                return RETURN_STMT();
            case TokenKind::kwBreak:
                return std::make_unique<Break>(POP(TokenKind::kwBreak).loc);
            case TokenKind::kwContinue:
                return std::make_unique<Continue>(POP(TokenKind::kwContinue).loc);
            case TokenKind::kwWrite: {
                auto result = std::make_unique<Write>(POP(TokenKind::kwWrite).loc);
                result->setValue(TRY(EXPR()));
                return result;
            }
            case TokenKind::kwTest: {
                auto result = std::make_unique<Test>(POP(TokenKind::kwTest).loc);
                result->setValue(TRY(EXPR()));
                return result;
            }
            default:
                return EXPR_STMT();
        }
    }

    unique_ptr<LetDecl> Parser::LET_DECL() {
        POP(TokenKind::kwLet);
        auto result = std::make_unique<ast::LetDecl>(POP(TokenKind::Identifier));
        if (condPop(TokenKind::opColon))
            result->setTypeAst(TRY(TYPE()));
        if (condPop(TokenKind::opAssign))
            result->setValue(TRY(EXPR()));
        return result;
    }

    unique_ptr<If> Parser::IF_STMT() {
        UNIMPLEMENTED;
        auto result = std::make_unique<ast::If>(POP(TokenKind::kwIf).loc);
        result->setCondition(TRY(EXPR()));
        POP(TokenKind::kwThen);
        result->setThenCase(TRY(BLOCK()));
        if (condPop(TokenKind::kwElse)) {
            if (top().kind == TokenKind::kwIf) {
                result->setElseCase(TRY(IF_STMT()));
            } else {
                result->setElseCase(TRY(BLOCK()));
            }
        }
        return result;
    }

    unique_ptr<Match> Parser::MATCH_STMT() {
        UNIMPLEMENTED;
        /*
        Location l = POP(TokenKind::kwMatch).loc;
        auto result = std::make_unique<ast::Match>(l);
        result->setChild(result->value, TRY(EXPR()));
        if (! LIST(result.get(), TokenKind::kwElse, &Parser::MATCH_CASE))
            return nullptr;
        if (condPop(TokenKind::kwElse)) {
            result->setChild(result->elseCase, TRY(BLOCK()));
        }
        return result;
        */
    }

    unique_ptr<While> Parser::WHILE_STMT() {
        auto result = std::make_unique<ast::While>(POP(TokenKind::kwWhile).loc);
        result->setCondition(TRY(EXPR()));
        result->setBody(TRY(BLOCK()));
        return result;
    }

    unique_ptr<For> Parser::FOR_STMT() {
        UNIMPLEMENTED;
        /*
        Location l = POP(TokenKind::kwFor).loc;
        auto result = std::make_unique<ast::For>(l);
        result->setChild(result->iterator, TRY(LET_DECL()));
        POP(TokenKind::kwIn);
        result->setChild(result->iterable, TRY(EXPR()));
        result->setChild(result->body, TRY(BLOCK()));
        return result;
        */
    }

    unique_ptr<Return> Parser::RETURN_STMT() {
        Location l = POP(TokenKind::kwReturn).loc;
        auto result = std::make_unique<ast::Return>(l);
        if (! eof() && top().kind != TokenKind::Newline && top().kind != TokenKind::Dedent)
            result->setValue(TRY(EXPR()));
        return result;
    }

    unique_ptr<Node> Parser::EXPR_STMT() {
        auto result = TRY(EXPR());
        switch (top().kind) {
            case TokenKind::opAssign:
            case TokenKind::opAddAssign:
            case TokenKind::opSubAssign:
            case TokenKind::opMulAssign:
            case TokenKind::opDivAssign: {
                auto assign = std::make_unique<ast::BinaryOp>(pop(), std::move(result));
                assign->setRight(TRY(EXPR()));
                return assign;
            }
            default:
                return result;
        }
    }

    unique_ptr<Node> Parser::EXPR() {
        auto result = TRY(OR_EXPR());
        if (top() == TokenKind::kwIs) {
            UNIMPLEMENTED;
        }

        return result;
    }

    unique_ptr<Node> Parser::OR_EXPR() {
        auto result = TRY(AND_EXPR());
        while (top() == TokenKind::kwOr) {
            auto bop = std::make_unique<BinaryOp>(pop(), std::move(result));
            bop->setRight(TRY(AND_EXPR()));
            result = std::move(bop);
        }
        return result;
    }

    unique_ptr<Node> Parser::AND_EXPR() {
        auto result = TRY(NOT_EXPR());
        while (top() == TokenKind::kwAnd) {
            auto bop = std::make_unique<BinaryOp>(pop(), std::move(result));
            bop->setRight(TRY(NOT_EXPR()));
            result = std::move(bop);
        }
        return result;
    }

    unique_ptr<Node> Parser::NOT_EXPR() {
        if (top() == TokenKind::kwNot) {
            auto result = std::make_unique<UnaryOp>(pop());
            result->setOperand(TRY(NOT_EXPR()));
            return result;
        } else {
            return EQ_EXPR();
        }
    }

    unique_ptr<Node> Parser::EQ_EXPR() {
        auto result = TRY(CMP_EXPR());
        if (top() == TokenKind::opEquals) {
            do {
                auto eqExpr = std::make_unique<BinaryOp>(pop(), std::move(result));
                eqExpr->setRight(TRY(CMP_EXPR()));
                result = std::move(eqExpr);
            } while (top() == TokenKind::opEquals);
        } else if (top() == TokenKind::opNotEquals) {
            do {
                auto eqExpr = std::make_unique<BinaryOp>(pop(), std::move(result));
                eqExpr->setRight(TRY(CMP_EXPR()));
                result = std::move(eqExpr);
            } while (top() == TokenKind::opNotEquals);
        }
        return result;
    }

    unique_ptr<Node> Parser::CMP_EXPR() {
        auto result = TRY(ADD_EXPR());
        while (true) {
            switch (top().kind) {
                case TokenKind::opLess:
                case TokenKind::opLessEquals:
                case TokenKind::opGreater:
                case TokenKind::opGreaterEquals: {
                    auto cmpExpr = std::make_unique<BinaryOp>(pop(), std::move(result));
                    cmpExpr->setRight(TRY(ADD_EXPR()));
                    result = std::move(cmpExpr);
                    break;
                }
                default:
                    return result;
            }
        }
    }

    unique_ptr<Node> Parser::ADD_EXPR() {
        auto result = TRY(MUL_EXPR());
        while (true) {
            switch (top().kind) {
                case TokenKind::opAdd:
                case TokenKind::opSub: { 
                    auto cmpExpr = std::make_unique<ast::BinaryOp>(pop(), std::move(result));
                    cmpExpr->setRight(TRY(MUL_EXPR()));
                    result = std::move(cmpExpr);
                    break;
                }
                default:
                    return result;
            }
        }
    }

    unique_ptr<Node> Parser::MUL_EXPR() {
        auto result = TRY(UNARY_EXPR());
        while (true) {
            switch (top().kind) {
                case TokenKind::opMul:
                case TokenKind::opDiv:
                case TokenKind::kwDiv:
                case TokenKind::kwMod: { 
                    auto cmpExpr = std::make_unique<ast::BinaryOp>(pop(), std::move(result));
                    cmpExpr->setRight(TRY(UNARY_EXPR()));
                    result = std::move(cmpExpr);
                    break;
                }
                default:
                    return result;
            }
        }
    }

    unique_ptr<Node> Parser::UNARY_EXPR() {
        switch (top().kind) {
            case TokenKind::opSub:
            case TokenKind::kwClone: {
                auto unaryExpr = std::make_unique<ast::UnaryOp>(pop());
                unaryExpr->setOperand(TRY(UNARY_EXPR()));
                return unaryExpr;
            }
            default:
                return POSTFIX_EXPR();
        }
    }

    unique_ptr<Node> Parser::POSTFIX_EXPR() {
        auto result = TRY(PRIMARY());
        while (true) {
            switch (top().kind) {
                // member operator
                case TokenKind::opDot:{
                    pop(); // the dot
                    result = std::make_unique<ast::Member>(std::move(result), POP(TokenKind::Identifier));
                    break;
                }
                // index operator
                case TokenKind::opSquareOpen: {
                    auto index = std::make_unique<ast::BinaryOp>(pop(), std::move(result));
                    index->setRight(TRY(EXPR()));
                    POP(TokenKind::opSquareClose);
                    result = std::move(index);
                    break;
                }
                case TokenKind::opParOpen: {
                    UNIMPLEMENTED;
                    /*
                    auto call = std::make_unique<ast::Call>(pop().loc, std::move(result));
                    if (! LIST(call.get(), TokenKind::opParClose, &Parser::CALL_ARG))
                        return nullptr;
                    POP(TokenKind::opParClose);
                    // the EXPR eats everything so no need to recurse, we can return the orelse immediately
                    if (top() == TokenKind::kwOrElse) {
                        auto orelse = std::make_unique<ast::Orelse>(pop().loc, std::move(call));
                        orelse->setChild(orelse->value, TRY_ORELSE(EXPR(), return nullptr));
                        return orelse;
                    } 
                    result = std::move(call);
                    break;
                    */
                }
                default:
                    return result;
            }
        }

    }

    unique_ptr<Node> Parser::PRIMARY() {
            switch (top().kind) {
                case TokenKind::Number:
                    return std::make_unique<Number>(pop());
                case TokenKind::Text:
                    return std::make_unique<Text>(pop());
                case TokenKind::kwTrue:
                case TokenKind::kwFalse:
                case TokenKind::kwNone:
                case TokenKind::kwSelf:
                case TokenKind::Identifier:
                    return std::make_unique<Identifier>(pop());
                /*
                case TokenKind::opParOpen:
                    return PAREN_OR_TUPLE();
                case TokenKind::opSquareOpen:
                    return ARRAY_LITERAL();
                case TokenKind::opCurlyOpen:
                    return MAP_LITERAL();
                case TokenKind::kwIf:
                    return IF_EXPR();
                case TokenKind::kwMatch:
                    return MATCH_EXPR();
                case TokenKind::kwReturn:
                    return RETURN_STMT();
                case TokenKind::kwBreak:
                    return std::make_unique<ast::Break>(pop());
                case TokenKind::kwContinue:
                    return std::make_unique<ast::Continue>(pop());
                case TokenKind::kwFun:
                    return FUN_LITERAL();
                */
                default:
                    return unexpectedTokenError(top(), STR("Expected primary expression, got " << top().kind));
            }
    }





    unique_ptr<Node> Parser::TYPE() {
        switch (top().kind) {
            case TokenKind::kwNum:
            case TokenKind::kwInt:
            case TokenKind::kwBool:
            case TokenKind::kwText:
            case TokenKind::Identifier:
                return POD_TYPE();
            case TokenKind::opSquareOpen:
                return ARRAY_TYPE();
            case TokenKind::opParOpen:
                return TUPLE_TYPE();
            case TokenKind::opCurlyOpen:
                return MAP_TYPE();
            default:
                return unexpectedTokenError(top(), STR("Expected type, got " << top().kind));
        }
    }

    unique_ptr<Identifier> Parser::POD_TYPE() {
        switch (top().kind) {
            case TokenKind::kwNum:
            case TokenKind::kwInt:
            case TokenKind::kwBool:
            case TokenKind::kwText:
            case TokenKind::Identifier:
                return std::make_unique<Identifier>(pop());
            default:
                return unexpectedTokenError(top(), STR("Expected POD type, got " << top().kind));
        }
    }

    unique_ptr<ArrayType> Parser::ARRAY_TYPE() {
        auto result = std::make_unique<ArrayType>(POP(TokenKind::opSquareOpen).loc);
        result->setElementType(TRY(TYPE()));
        POP(TokenKind::opSquareClose);
        return result;
    }

    unique_ptr<TupleType> Parser::TUPLE_TYPE() {
        UNIMPLEMENTED;
        /*
        auto result = std::make_unique<TupleType>(POP(TokenKind::opParOpen).loc);
        if (! LIST(result.get(), TokenKind::opParClose, &Parser::FIELD_TYPE))
            return nullptr;
        POP(TokenKind::opParClose);
        return result;
        */
    }

    unique_ptr<MapType> Parser::MAP_TYPE() {
        auto result = std::make_unique<MapType>(POP(TokenKind::opCurlyOpen).loc);
        result->setKeyType(TRY(POD_TYPE()));
        POP(TokenKind::opArrow);
        result->setValueType(TRY(TYPE()));
        POP(TokenKind::opCurlyClose);
        return result;
    }
}