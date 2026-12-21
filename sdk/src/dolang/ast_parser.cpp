#include <kiddo/dolang/ast_parser.h>

#undef TRY 
/** Tries the given expression. Returns null immediately if it fails.
 */
#define TRY(EXPR) ({ auto result = EXPR; if (root_.hasError()) return nullptr; std::move(result); })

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
            //return unexpected(top(), STR("Expected end of line, got " << top().kind));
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
        /*
        Location l = POP(TokenKind::kwFun).loc;
        auto result = std::make_unique<ast::FunDecl>(l, POP(TokenKind::Identifier).asSymbol());
        if (condPop(TokenKind::opDot))
            result->setChild(result->qualifier, std::make_unique<ast::SymbolName>(POP(TokenKind::Identifier)));
        result->setChild(result->signature, TRY(SIGNATURE()));
        result->setChild(result->body, TRY(BLOCK()));
        return result;
        */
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
        UNIMPLEMENTED;
        /*
        auto result = TRY(EXPR());
        if (root_.hasError())
            return nullptr;
        return result;
        */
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