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


namespace kiddo::dolang::ast {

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
        return std::make_unique<UseDecl>(l, POP(TokenKind::Identifier));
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
        // add the constant to the current function's list of variables
        if (f_ != nullptr)
            f_->addVariable(result.get());
        return result;
    }

    unique_ptr<Node> Parser::FUN_DECL() {
        Location l = POP(TokenKind::kwFun).loc;
        auto name = std::make_unique<ast::Identifier>(POP(TokenKind::Identifier));
        unique_ptr<ast::Function> result;
        if (condPop(TokenKind::opDot)) {
            // the first identifier is the object type, the method name follows the dot
            auto methodName = std::make_unique<ast::Identifier>(POP(TokenKind::Identifier));
            result = std::make_unique<ast::Method>(l, std::move(methodName), std::move(name));
        } else {
            result = std::make_unique<ast::Function>(l, std::move(name));
        }
        TRY(SIGNATURE(result.get()));
        {
            FunctionGuard _{*this, result.get()};
            result->setBody(TRY(BLOCK()));
        }
        return result;
    }

    FunDecl * Parser::SIGNATURE(FunDecl * fun) {
        TRY(ARGS(fun));
        if (condPop(TokenKind::opArrow)) {
            if (condPop(TokenKind::kwOptional))
                fun->setReturnOptional(true);
            fun->setReturnTypeAst(TRY(TYPE()));
        }
        return fun;
    }

    List<Arg> * Parser::ARGS(List<Arg> * list) {
        POP(TokenKind::opParOpen);
        TRY(LIST<Arg>(list, TokenKind::opParClose, [this]() -> unique_ptr<Arg> { 
            auto result = std::make_unique<Arg>(POP(TokenKind::Identifier)); 
            POP(TokenKind::opColon);
            result->setTypeAst(TRY(TYPE()));
            if (condPop(TokenKind::opAssign))
                result->setDefaultValue(TRY(EXPR()));
            return result;
        }));
        POP(TokenKind::opParClose);
        return list;
    }

    unique_ptr<Node> Parser::TYPE_DECL() {
        POP(TokenKind::kwType);
        auto result = std::make_unique<ast::TypeDecl>(POP(TokenKind::Identifier));
        if (condPop(TokenKind::kwExtends))
            result->setExtends(std::make_unique<ast::Identifier>(POP(TokenKind::Identifier)));
        POP(TokenKind::opAssign);
        POP(TokenKind::opParOpen);
        TRY(LIST<ast::TypeField>(result.get(), TokenKind::opParClose,
            [this, & typeDecl = *result]() -> unique_ptr<ast::TypeField> {
                // the constructor is the last item of the list, but it is not a field, so it is stored in the type itself
                if (top() == TokenKind::kwConstructor) {
                    if (typeDecl.constructor() != nullptr)
                        return unexpectedTokenError(top(), "Type can only have one constructor");
                    pop();
                    POP(TokenKind::opAssign);
                    typeDecl.setConstructor(TRY(LAMBDA()));
                    return nullptr;
                } else if (typeDecl.constructor() != nullptr) {
                    return unexpectedTokenError(top(), "Constructor must be last in the type declaration");
                }
                auto result = std::make_unique<ast::TypeField>(POP(TokenKind::Identifier));
                if (condPop(TokenKind::opColon))
                    result->setTypeAst(TRY(TYPE()));
                if (condPop(TokenKind::opAssign))
                    result->setDefaultValue(TRY(EXPR()));
                return result;
        }));
        POP(TokenKind::opParClose);
        return result;
    }

    unique_ptr<Node> Parser::ENUM_DECL() {
        POP(TokenKind::kwEnum);
        auto name = POP(TokenKind::Identifier);
        auto result = std::make_unique<ast::EnumDecl>(name);
        POP(TokenKind::opAssign);
        TRY(LIST<ast::Identifier>(
            result.get(), 
            [](TokenKind k) { return k == TokenKind::EndOfFile || k == TokenKind::Newline; }, 
            [this]() -> unique_ptr<ast::Identifier> {
                return std::make_unique<ast::Identifier>(POP(TokenKind::Identifier));
        }));
        if (result->numChildren() == 0)
            return unexpectedTokenError(name, "Enum must have at least one value");
        return result;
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
        // add the variable to the current function's list of variables
        if (f_ != nullptr)
            f_->addVariable(result.get());

        return result;
    }

    unique_ptr<If> Parser::IF_STMT() {
        auto result = std::make_unique<ast::If>(POP(TokenKind::kwIf).loc);
        result->setCondition(TRY(EXPR()));
        POP(TokenKind::kwThen);
        result->setThenCase(TRY(BLOCK()));
        if (condPop(TokenKind::kwElse)) {
            // must be set before we look for the `else if`, otherwise an if statement on the next line would be its continuation
            markBlockStart();
            if (top().kind == TokenKind::kwIf) {
                result->setElseCase(TRY(IF_STMT()));
            } else {
                result->setElseCase(TRY(BLOCK()));
            }
        }
        return result;
    }

    unique_ptr<Match> Parser::MATCH_STMT() {
        auto result = std::make_unique<ast::Match>(POP(TokenKind::kwMatch).loc);
        result->setValue(TRY(EXPR()));
        POP(TokenKind::kwWhen);
        // the cases are not a LIST, there are no commas and the else case is inside the indented block
        markBlockStart();
        POP(TokenKind::Indent);
        if (top() != TokenKind::kwElse) {
            do {
                auto matchCase = std::make_unique<ast::MatchCase>(POP(TokenKind::kwIs).loc);
                matchCase->setPattern(TRY(PATTERN()));
                POP(TokenKind::kwThen);
                matchCase->setBody(TRY(BLOCK()));
                result->addChild(std::move(matchCase));
            } while (condPop(TokenKind::Newline));
        }
        if (condPop(TokenKind::kwElse))
            result->setElseCase(TRY(BLOCK()));
        POP(TokenKind::Dedent);
        return result;
    }

    unique_ptr<While> Parser::WHILE_STMT() {
        auto result = std::make_unique<ast::While>(POP(TokenKind::kwWhile).loc);
        result->setCondition(TRY(EXPR()));
        POP(TokenKind::kwDo);
        result->setBody(TRY(BLOCK()));
        return result;
    }

    unique_ptr<For> Parser::FOR_STMT() {
        auto result = std::make_unique<For>(POP(TokenKind::kwFor).loc);
        result->setIter(std::make_unique<Identifier>(POP(TokenKind::Identifier)));
        if (condPop(TokenKind::opComma))
            result->setIter2(std::make_unique<Identifier>(POP(TokenKind::Identifier)));
        POP(TokenKind::kwIn);
        result->setContainer(TRY(EXPR()));
        if (condPop(TokenKind::kwStep))
            result->setStep(TRY(EXPR()));
        POP(TokenKind::kwDo);
        result->setBody(TRY(BLOCK()));
        return result;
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
                auto assign = std::make_unique<ast::Assign>(pop(), std::move(result));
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
            auto isExpr = std::make_unique<ast::Is>(pop().loc, std::move(result));
            isExpr->setPattern(TRY(PATTERN()));
            result = std::move(isExpr);
        }
        if (top() == TokenKind::kwAs) {
            auto asExpr = std::make_unique<ast::As>(pop().loc, std::move(result));
            asExpr->setTypeAst(TRY(TYPE()));
            result = std::move(asExpr);
            if (top() == TokenKind::kwOrElse) {
                auto orelse = std::make_unique<ast::OrElse>(pop().loc, std::move(result));
                orelse->setOrElse(TRY(OR_EXPR()));
                result = std::move(orelse);
            }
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
                    auto call = std::make_unique<ast::Call>(pop().loc, std::move(result));
                    TRY(LIST<CallArg>(call.get(), TokenKind::opParClose, [this]() -> unique_ptr<CallArg> {
                        auto t = top();
                        auto value = TRY(EXPR());
                        if (condPop(TokenKind::opAssign)) {
                            // both the token *and* the actual ast must be a simple identifier, see PAREN_OR_TUPLE
                            if (t != TokenKind::Identifier || value->kind() != Kind::Identifier) {
                                return unexpectedTokenError(t, "Expected simple identifier");
                            }
                            auto name = std::unique_ptr<Identifier>(static_cast<Identifier *>(value.release()));
                            value = TRY(EXPR());
                            return std::make_unique<CallArg>(value->loc(), std::move(value), std::move(name));
                        } else {
                            return std::make_unique<CallArg>(value->loc(), std::move(value), nullptr);
                        }
                    }));
                    POP(TokenKind::opParClose);
                    if (top() == TokenKind::kwOrElse) {
                        auto orelse = std::make_unique<ast::OrElse>(pop().loc, std::move(call));
                        // not EXPR, so that `is` tests the result of the whole call, and starts the next case in match expressions
                        orelse->setOrElse(TRY(OR_EXPR()));
                        // there can only be one orElse, so return immediately after parsing it
                        return orelse;
                    }
                   result = std::move(call);
                   break;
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
                    return std::make_unique<Boolean>(pop());
                case TokenKind::kwNone:
                case TokenKind::kwSelf:
                case TokenKind::Identifier:
                    return std::make_unique<Identifier>(pop());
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
                    return std::make_unique<ast::Break>(pop().loc);
                case TokenKind::kwContinue:
                    return std::make_unique<ast::Continue>(pop().loc);
                case TokenKind::kwFun:
                    return LAMBDA();
                default:
                    return unexpectedTokenError(top(), STR("Expected primary expression, got " << top().kind));
            }
    }

    /** PAREN_OR_TUPLE := '(' EXPR ')'
                         |= '(' LIST(TUPLE_FIELD) ')'
        TUPLE_FIELD = ident '=' EXPR
        */
    unique_ptr<Node> Parser::PAREN_OR_TUPLE() {
        POP(TokenKind::opParOpen);
        if (top() == TokenKind::opParClose)
            return unexpectedTokenError(top(), "Tuple must have at least one field");
        auto t = top();
        auto x = TRY(EXPR());
        if (top() == TokenKind::opParClose) {
            POP(TokenKind::opParClose);
            return x;
        } else if (top() == TokenKind::opAssign) {
            // both the token *and* the actual ast must be a simple identifier. This prevents things like a.b and true from passing
            if (t.kind != TokenKind::Identifier || x->kind() != Kind::Identifier)
                return unexpectedTokenError(t, "Expected simple identifier");
            pop(); // the '='
            auto firstItem = std::make_unique<TupleItem>(t);
            firstItem->setValue(TRY(EXPR()));
            auto result = std::make_unique<TupleLiteral>(t.loc);
            result->addChild(std::move(firstItem));
            if (! condPop(TokenKind::opComma)) {
                // The comma can be omitted at the end of line, same as in LIST. But the first item is parsed before we know this is a tuple, i.e. outside of LIST and without its indent being opened, so the newline after it is a mere continuation, which top() skips. We therefore have to look at the raw token to see it. LIST below then opens the indent from that newline and parses the remaining items.
                if (raw(0) != TokenKind::Newline && top() != TokenKind::opParClose)
                    return unexpectedTokenError(top(), STR("Expected ',' or ')', got " << top().kind));
            }
            TRY(LIST<TupleItem>(result.get(), TokenKind::opParClose, [this]() -> unique_ptr<TupleItem> {
                auto result = std::make_unique<TupleItem>(POP(TokenKind::Identifier));
                POP(TokenKind::opAssign);
                result->setValue(TRY(EXPR()));
                return result;
            }));
            POP(TokenKind::opParClose);
            return result;
        } else {
            return unexpectedTokenError(top(), STR("Expected ')' or '=', got " << top().kind));
        }
    }

    unique_ptr<Node> Parser::ARRAY_LITERAL() {
        auto result = std::make_unique<ast::ArrayLiteral>(POP(TokenKind::opSquareOpen).loc);
        TRY(LIST<Node>(result.get(), TokenKind::opSquareClose, [this]() -> unique_ptr<Node> {
            return EXPR();
        }));
        POP(TokenKind::opSquareClose);
        return result;
    }

    unique_ptr<Node> Parser::MAP_LITERAL() {
        auto result = std::make_unique<ast::MapLiteral>(POP(TokenKind::opCurlyOpen).loc);
        TRY(LIST<MapItem>(result.get(), TokenKind::opCurlyClose, [this]() -> unique_ptr<MapItem> {
            auto result = std::make_unique<MapItem>(top().loc);
            result->setKey(TRY(EXPR()));
            POP(TokenKind::opArrow);
            result->setValue(TRY(EXPR()));
            return result;
        }));
        POP(TokenKind::opCurlyClose);
        return result;
    }

    unique_ptr<Lambda> Parser::LAMBDA() {
        auto result = std::make_unique<ast::Lambda>(POP(TokenKind::kwFun).loc);
        auto argParser = [this]() -> unique_ptr<LambdaArg> { 
            auto result = std::make_unique<LambdaArg>(POP(TokenKind::Identifier)); 
            if (condPop(TokenKind::opColon))
                result->setTypeAst(TRY(TYPE()));
            if (condPop(TokenKind::kwIs))
                result->setPattern(TRY(PATTERN()));
            return result;
        };
        if (condPop(TokenKind::opParOpen)) {
            result->setExplicitSignature(true);
            TRY(LIST<LambdaArg>(result.get(), TokenKind::opParClose, argParser));
            POP(TokenKind::opParClose);
            if (condPop(TokenKind::opArrow)) {
                if (condPop(TokenKind::kwOptional))
                    result->setReturnOptional(true);
                result->setReturnTypeAst(TRY(TYPE()));
            }
        }
        result->setBody(TRY(BLOCK()));
        return result;
    }

    unique_ptr<Node> Parser::IF_EXPR() {
        auto result = std::make_unique<ast::If>(POP(TokenKind::kwIf).loc);
        result->setCondition(TRY(EXPR()));
        POP(TokenKind::kwThen);
        result->setThenCase(TRY(EXPR()));
        POP(TokenKind::kwElse);
        result->setElseCase(TRY(EXPR()));
        return result;
    }

    unique_ptr<Node> Parser::MATCH_EXPR() {
        auto result = std::make_unique<ast::Match>(POP(TokenKind::kwMatch).loc);
        result->setValue(TRY(EXPR()));
        POP(TokenKind::kwWhen);
        if (top() != TokenKind::kwElse) {
            do {
                auto matchCase = std::make_unique<ast::MatchCase>(POP(TokenKind::kwIs).loc);
                matchCase->setPattern(TRY(PATTERN()));
                POP(TokenKind::kwThen);
                // not EXPR, so that the next `is` starts the next case
                matchCase->setBody(TRY(OR_EXPR()));
                result->addChild(std::move(matchCase));
            } while (top() == TokenKind::kwIs);
        }
        if (condPop(TokenKind::kwElse))
            result->setElseCase(TRY(EXPR()));
        return result;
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
            case TokenKind::kwFun:
                return FUN_TYPE();
            case TokenKind::kwEvent:
                return EVENT_TYPE();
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
        auto result = std::make_unique<TupleType>(POP(TokenKind::opParOpen).loc);
        if (top() == TokenKind::opParClose)
            return unexpectedTokenError(top(), "Tuple must have at least one field");
        TRY(LIST<TupleFieldType>(result.get(), TokenKind::opParClose, [this]() -> unique_ptr<TupleFieldType> {
            auto result = std::make_unique<TupleFieldType>(POP(TokenKind::Identifier));
            POP(TokenKind::opColon);
            result->setTypeAst(TRY(TYPE()));
            return result;
        }));
        POP(TokenKind::opParClose);
        return result;
    }

    unique_ptr<MapType> Parser::MAP_TYPE() {
        auto result = std::make_unique<MapType>(POP(TokenKind::opCurlyOpen).loc);
        result->setKeyType(TRY(POD_TYPE()));
        POP(TokenKind::opArrow);
        result->setValueType(TRY(TYPE()));
        POP(TokenKind::opCurlyClose);
        return result;
    }

    unique_ptr<FunDecl> Parser::FUN_TYPE() {
        auto result = std::make_unique<FunDecl>(POP(TokenKind::kwFun).loc);
        TRY(SIGNATURE(result.get()));
        return result;
    }

    unique_ptr<EventType> Parser::EVENT_TYPE() {
        auto result = std::make_unique<EventType>(POP(TokenKind::kwEvent).loc);
        TRY(ARGS(result.get()));
        return result;
    }

    // patterns

    unique_ptr<Node> Parser::PATTERN() {
        auto result = TRY(NOT_PATTERN());
        while (top() == TokenKind::kwOr) {
            auto bop = std::make_unique<BinaryOp>(pop(), std::move(result));
            bop->setRight(TRY(NOT_PATTERN()));
            result = std::move(bop);
        }
        return result;
    }

    unique_ptr<Node> Parser::NOT_PATTERN() {
        if (top() == TokenKind::kwNot) {
            auto result = std::make_unique<UnaryOp>(pop());
            result->setOperand(TRY(NOT_PATTERN()));
            return result;
        } else {
            return PATTERN_ITEM();
        }
    }

    unique_ptr<Node> Parser::PATTERN_ITEM() {
        switch (top().kind) {
            case TokenKind::kwTrue:
            case TokenKind::kwFalse:
                return std::make_unique<Boolean>(pop());
            case TokenKind::Text:
                return std::make_unique<Text>(pop());
            case TokenKind::opParOpen:
                // it's either tuple pattern, or pattern group, or numeric pattern 
                return PAREN_PATTERN();
            case TokenKind::opSquareOpen:
                return ARRAY_PATTERN();
            case TokenKind::Number:
            case TokenKind::opSub:
                return NUM_PATTERN();
            case TokenKind::Identifier: {
                // it's either type pattern, or a value, which can be the first operand of numeric pattern
                auto name = TRY(NAME());
                if (top() != TokenKind::opParOpen)
                    return NUM_PATTERN(std::move(name));
                // types cannot be qualified
                if (name->kind() != Kind::Identifier)
                    return unexpectedTokenError(top(), "Type name in pattern must be simple identifier");
                pop(); // the '('
                auto result = TRY(TUPLE_PATTERN(name->loc()));
                result->setTypeName(unique_ptr<Identifier>(static_cast<Identifier *>(name.release())));
                return result;
            }
            default:
                return unexpectedTokenError(top(), STR("Expected pattern, got " << top().kind));
        }
    }

    unique_ptr<Node> Parser::PATTERN_OR_ANY() {
        if (top() == TokenKind::kwUnderscore)
            return std::make_unique<Identifier>(pop());
        return PATTERN();
    }

    unique_ptr<Node> Parser::PAREN_PATTERN() {
        Location l = POP(TokenKind::opParOpen).loc;
        if (top() == TokenKind::opParClose)
            return unexpectedTokenError(top(), "Tuple pattern must have at least one field");
        // tuple starts with either `*`, or `ident is`, neither of which can start a group. We have to know before the first item is parsed, so that LIST can open the indent of multi-line tuples. Otherwise a `*` on the line after the first item would be a continuation, i.e. multiplication
        uint32_t i = raw(0) == TokenKind::Newline ? 1 : 0;
        if (raw(i) == TokenKind::opMul || (raw(i) == TokenKind::Identifier && raw(i + 1) == TokenKind::kwIs))
            return TUPLE_PATTERN(l);
        auto result = TRY(PATTERN());
        POP(TokenKind::opParClose);
        // only numeric group can be followed by an operator. For anything else the operator is left for the caller, where it is an error
        if (isNumPattern(result.get()))
            return NUM_PATTERN(std::move(result));
        return result;
    }

    unique_ptr<TuplePattern> Parser::TUPLE_PATTERN(Location l) {
        auto result = std::make_unique<TuplePattern>(l);
        TRY(LIST<TupleItem>(result.get(), TokenKind::opParClose, 
            [this, & tuple = *result]() -> unique_ptr<TupleItem> {
                if (tuple.hasRest())
                    return unexpectedTokenError(top(), "* must be last in the tuple pattern");
                // the rest is not a field, so it is stored in the tuple itself
                if (condPop(TokenKind::opMul)) {
                    tuple.setHasRest(true);
                    return nullptr;
                }
                auto result = std::make_unique<TupleItem>(POP(TokenKind::Identifier));
                POP(TokenKind::kwIs);
                result->setValue(TRY(PATTERN_OR_ANY()));
                return result;
        }));
        POP(TokenKind::opParClose);
        return result;
    }

    unique_ptr<ArrayPattern> Parser::ARRAY_PATTERN() {
        auto result = std::make_unique<ArrayPattern>(POP(TokenKind::opSquareOpen).loc);
        TRY(LIST<Node>(result.get(), TokenKind::opSquareClose, 
            [this, & array = *result]() -> unique_ptr<Node> {
                if (array.hasRest())
                    return unexpectedTokenError(top(), "* must be last in the array pattern");
                // the rest is not an element, so it is stored in the array itself
                if (condPop(TokenKind::opMul)) {
                    array.setHasRest(true);
                    return nullptr;
                }
                return PATTERN_OR_ANY();
        }));
        POP(TokenKind::opSquareClose);
        return result;
    }

    unique_ptr<Node> Parser::NUM_PATTERN(unique_ptr<Node> first) {
        auto result = TRY(MUL_PATTERN(std::move(first)));
        while (top() == TokenKind::opAdd || top() == TokenKind::opSub) {
            auto bop = std::make_unique<BinaryOp>(pop(), std::move(result));
            bop->setRight(TRY(MUL_PATTERN()));
            result = std::move(bop);
        }
        return result;
    }

    unique_ptr<Node> Parser::MUL_PATTERN(unique_ptr<Node> first) {
        auto result = first != nullptr ? std::move(first) : TRY(UNARY_PATTERN());
        while (true) {
            switch (top().kind) {
                case TokenKind::opMul:
                case TokenKind::opDiv:
                case TokenKind::kwDiv:
                case TokenKind::kwMod: { 
                    auto bop = std::make_unique<BinaryOp>(pop(), std::move(result));
                    bop->setRight(TRY(UNARY_PATTERN()));
                    result = std::move(bop);
                    break;
                }
                default:
                    return result;
            }
        }
    }

    unique_ptr<Node> Parser::UNARY_PATTERN() {
        switch (top().kind) {
            case TokenKind::opSub: {
                auto result = std::make_unique<UnaryOp>(pop());
                result->setOperand(TRY(UNARY_PATTERN()));
                return result;
            }
            case TokenKind::Number:
                return std::make_unique<Number>(pop());
            case TokenKind::Identifier:
                return NAME();
            case TokenKind::opParOpen: {
                // we are inside arithmetics already, so this can only be a numeric group
                pop();
                auto result = TRY(NUM_PATTERN());
                POP(TokenKind::opParClose);
                return result;
            }
            default:
                return unexpectedTokenError(top(), STR("Expected number, or constant, got " << top().kind));
        }
    }

    unique_ptr<Node> Parser::NAME() {
        unique_ptr<Node> result = std::make_unique<Identifier>(POP(TokenKind::Identifier));
        while (condPop(TokenKind::opDot))
            result = std::make_unique<Member>(std::move(result), POP(TokenKind::Identifier));
        return result;
    }

    bool Parser::isNumPattern(Node const * node) {
        switch (node->kind()) {
            case Kind::Number:
            case Kind::Identifier:
            case Kind::Member:
                return true;
            case Kind::UnaryOp:
                return static_cast<UnaryOp const *>(node)->op() == TokenKind::opSub;
            case Kind::BinaryOp:
                return static_cast<BinaryOp const *>(node)->op() != TokenKind::kwOr;
            default:
                return false;
        }
    }
}
