#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/pretty_printer.h>

namespace kiddo::dolang2::ast {

    void write(Writer & w, TokenKind kind) {
        switch (kind) {
            case TokenKind::EndOfFile: w << "EOF"; break;
            case TokenKind::Newline: w << "Newline"; break;
            case TokenKind::Indent: w << "Indent"; break;
            case TokenKind::Dedent: w << "Dedent"; break;
            case TokenKind::Invalid: w << "Invalid"; break;
            case TokenKind::Identifier: w << "Identifier"; break;
            case TokenKind::Number: w << "Number"; break;
            case TokenKind::Text: w << "Text"; break;
            case TokenKind::Comment: w << "Comment"; break;
            case TokenKind::opAdd: w << "+"; break;
            case TokenKind::opSub: w << "-"; break;
            case TokenKind::opMul: w << "*"; break;
            case TokenKind::opDiv: w << "/"; break;
            case TokenKind::opAssign: w << "="; break;
            case TokenKind::opAddAssign: w << "+="; break;
            case TokenKind::opSubAssign: w << "-="; break;
            case TokenKind::opMulAssign: w << "*="; break;
            case TokenKind::opDivAssign: w << "/="; break;
            case TokenKind::opColon: w << ":"; break;
            case TokenKind::opComma: w << ","; break;
            case TokenKind::opDot: w << "."; break;
            case TokenKind::opArrow: w << "->"; break;
            case TokenKind::opParOpen: w << "("; break;
            case TokenKind::opParClose: w << ")"; break;
            case TokenKind::opSquareOpen: w << "["; break;
            case TokenKind::opSquareClose: w << "]"; break;
            case TokenKind::opCurlyOpen: w << "{"; break;
            case TokenKind::opCurlyClose: w << "}"; break;
            case TokenKind::opEquals: w << "=="; break;
            case TokenKind::opNotEquals: w << "!="; break;
            case TokenKind::opLess: w << "<"; break;
            case TokenKind::opLessEquals: w << "<="; break;
            case TokenKind::opGreater: w << ">"; break;
            case TokenKind::opGreaterEquals: w << ">="; break;
            case TokenKind::opNot: w << "!"; break;
            case TokenKind::kwAnd: w << "and"; break;
            case TokenKind::kwAs: w << "as"; break;
            case TokenKind::kwBool: w << "bool"; break;
            case TokenKind::kwBreak: w << "break"; break;
            case TokenKind::kwClone: w << "clone"; break;
            case TokenKind::kwConst: w << "const"; break;
            case TokenKind::kwConstructor: w << "constructor"; break;
            case TokenKind::kwContinue: w << "continue"; break;
            case TokenKind::kwDiv: w << "div"; break;
            case TokenKind::kwDo: w << "do"; break;
            case TokenKind::kwElse: w << "else"; break;
            case TokenKind::kwEnum: w << "enum"; break;
            case TokenKind::kwEvent: w << "event"; break;
            case TokenKind::kwExtends: w << "extends"; break;
            case TokenKind::kwFalse: w << "false"; break;
            case TokenKind::kwFor: w << "for"; break;
            case TokenKind::kwFun: w << "fun"; break;
            case TokenKind::kwGlobal: w << "global"; break;
            case TokenKind::kwIf: w << "if"; break;
            case TokenKind::kwIn: w << "in"; break;
            case TokenKind::kwInt: w << "int"; break;
            case TokenKind::kwIs: w << "is"; break;
            case TokenKind::kwLet: w << "let"; break;
            case TokenKind::kwMatch: w << "match"; break;
            case TokenKind::kwMod: w << "mod"; break;
            case TokenKind::kwNone: w << "none"; break;
            case TokenKind::kwNot: w << "not"; break;
            case TokenKind::kwNum: w << "num"; break;
            case TokenKind::kwOptional: w << "optional"; break;
            case TokenKind::kwOr: w << "or"; break;
            case TokenKind::kwOrElse: w << "orelse"; break;
            case TokenKind::kwReturn: w << "return"; break;
            case TokenKind::kwSelf: w << "self"; break;
            case TokenKind::kwStep: w << "step"; break;
            case TokenKind::kwTest: w << "test"; break;
            case TokenKind::kwText: w << "text"; break;
            case TokenKind::kwThen: w << "then"; break;
            case TokenKind::kwTrue: w << "true"; break;
            case TokenKind::kwType: w << "type"; break;
            case TokenKind::kwUnderscore: w << "_"; break;
            case TokenKind::kwUse: w << "use"; break;
            case TokenKind::kwWhen: w << "when"; break;
            case TokenKind::kwWhile: w << "while"; break;
            case TokenKind::kwWrite: w << "write"; break;
            case TokenKind::kwXor: w << "xor"; break;
            default:
                UNREACHABLE;
        }
    }

    void write(Writer & w, Kind kind) {
        switch (kind) {
            case Kind::Block: w << "Block"; break;
            case Kind::Identifier: w << "Identifier"; break;
            case Kind::Number: w << "Number"; break;
            case Kind::Text: w << "Text"; break;
            case Kind::ArrayLiteral: w << "ArrayLiteral"; break;
            case Kind::TupleItem: w << "TupleItem"; break;
            case Kind::TupleLiteral: w << "TupleLiteral"; break;
            case Kind::MapItem: w << "MapItem"; break;
            case Kind::MapLiteral: w << "MapLiteral"; break;
            case Kind::LambdaArg: w << "LambdaArg"; break;
            case Kind::Lambda: w << "Lambda"; break;
            case Kind::Arg: w << "Arg"; break;
            case Kind::FunDecl: w << "FunDecl"; break;
            case Kind::Function: w << "Function"; break;
            case Kind::Method: w << "Method"; break;
            case Kind::UseDecl: w << "UseDecl"; break;
            case Kind::GlobalDecl: w << "GlobalDecl"; break;
            case Kind::ConstDecl: w << "ConstDecl"; break;
            case Kind::TypeField: w << "TypeField"; break;
            case Kind::TypeDecl: w << "TypeDecl"; break;
            case Kind::EnumDecl: w << "EnumDecl"; break;
            case Kind::LetDecl: w << "LetDecl"; break;
            case Kind::Break: w << "Break"; break;
            case Kind::Continue: w << "Continue"; break;
            case Kind::Return: w << "Return"; break;
            case Kind::If: w << "If"; break;
            case Kind::MatchCase: w << "MatchCase"; break;
            case Kind::Match: w << "Match"; break;
            case Kind::While: w << "While"; break;
            case Kind::For: w << "For"; break;
            case Kind::Assign: w << "Assign"; break;
            case Kind::Test: w << "Test"; break;
            case Kind::Write: w << "Write"; break;
            case Kind::BinaryOp: w << "BinaryOp"; break;
            case Kind::UnaryOp: w << "UnaryOp"; break;
            case Kind::Is: w << "Is"; break;
            case Kind::As: w << "As"; break;
            case Kind::Member: w << "Member"; break;
            case Kind::CallArg: w << "CallArg"; break;
            case Kind::Call: w << "Call"; break;
            case Kind::OrElse: w << "OrElse"; break;
            case Kind::ArrayPattern: w << "ArrayPattern"; break;
            case Kind::TuplePattern: w << "TuplePattern"; break;
            case Kind::ArrayType: w << "ArrayType"; break;
            case Kind::TupleFieldType: w << "TupleFieldType"; break;
            case Kind::TupleType: w << "TupleType"; break;
            case Kind::MapType: w << "MapType"; break;
            case Kind::EventType: w << "EventType"; break;
            default:
                UNREACHABLE;
        }
    }
}


namespace kiddo::dolang::ast {

    Arg const * FunType::getArg(Symbol name) const {
        if (args == nullptr)
            return nullptr;
        for (Node * child : *args) {
            Arg * arg = child->as<Arg>();
            ASSERT(arg != nullptr);
            if (arg->name() == name)
                return arg;
        }
        return nullptr;
    }

    Arg const * FunType::getArg(uint32_t i) const {
        if (args == nullptr)
            return nullptr;
        Node * child = args->child(i);
        Arg * arg = child->as<Arg>();
        ASSERT(arg != nullptr);
        return arg;
    }

    void DebugPrinter::header(Node const * node, uint32_t indent) {
        for (uint32_t i = 0; i < indent; ++i)
            w_.putChar(' ');
        w_ << node->kind << "@" << node->loc;
    }

    void DebugPrinter::child(Node const * node, uint32_t indent) {
        w_ << "\n";
        visit(node, indent + 2);
    }

    void DebugPrinter::children(SequenceNode const * node, uint32_t indent) {
        for (uint32_t i = 0, e = node->size(); i < e; ++i)
            child(node->child(i), indent);
    }

    void DebugPrinter::signature(FunType const * node, uint32_t indent) {
        if (node->optionalReturn())
            w_ << " optional";
        if (node->args != nullptr)
            child(node->args.get(), indent);
        if (node->returnType != nullptr)
            child(node->returnType.get(), indent);
    }

    void DebugPrinter::visit(Node const * node, uint32_t indent) {
        header(node, indent);
        switch (node->kind) {
            // nodes that only print the header
            case Kind::AnyPattern:
            case Kind::RestPattern:
            case Kind::Break:
            case Kind::Continue:
                break;
            case Kind::UseDecl: {
                w_ << " " << static_cast<UseDecl const *>(node)->module.c_str();
                break;
            }
            case Kind::ArrayType: {
                child(static_cast<ArrayType const *>(node)->elementType.get(), indent);
                break;
            }
            case Kind::MapType: {
                auto n = static_cast<MapType const *>(node);
                child(n->keyType.get(), indent);
                child(n->valueType.get(), indent);
                break;
            }
            case Kind::Test: {
                child(static_cast<Test const *>(node)->value.get(), indent);
                break;
            }
            case Kind::Write: {
                child(static_cast<Write const *>(node)->value.get(), indent);
                break;
            }
            case Kind::Program: {
                // the whole program ends with a newline, as it is the root
                children(static_cast<Program const *>(node), indent);
                w_ << "\n";
                break;
            }
            case Kind::Block: {
                children(static_cast<Block const *>(node), indent);
                break;
            }
            case Kind::List:
            case Kind::TupleType:
            case Kind::TupleLiteral:
            case Kind::TuplePattern:
            case Kind::ArrayPattern:
            case Kind::ArrayLiteral:
            case Kind::MapLiteral: {
                auto n = static_cast<List const *>(node);
                if (n->multiLine)
                    w_ << " multi-line";
                children(n, indent);
                break;
            }
            case Kind::Call: {
                // the callee is the first child, followed by the arguments
                auto n = static_cast<Call const *>(node);
                if (n->multiLine)
                    w_ << " multi-line";
                child(n->callee.get(), indent);
                children(n, indent);
                break;
            }
            case Kind::SymbolName: {
                w_ << " " << static_cast<SymbolName const *>(node)->name.c_str();
                break;
            }
            case Kind::Number: {
                auto n = static_cast<Number const *>(node);
                w_ << " ";
                w_ << n->num;
                break;
            }
            case Kind::Text: {
                w_ << " ";
                PrettyPrinter::print(w_, node, indent);
                break;
            }
            case Kind::VarDecl: {
                auto n = static_cast<VarDecl const *>(node);
                w_ << " " << n->binding << " " << n->name.c_str();
                if (n->typeAst != nullptr)
                    child(n->typeAst.get(), indent);
                if (n->value != nullptr)
                    child(n->value.get(), indent);
                break;
            }
            case Kind::FunType:
            case Kind::EventType: {
                signature(static_cast<FunType const *>(node), indent);
                break;
            }
            case Kind::Function: {
                auto n = static_cast<Function const *>(node);
                signature(n, indent);
                child(n->body.get(), indent);
                break;
            }
            case Kind::NamedFunction: {
                auto n = static_cast<NamedFunction const *>(node);
                w_ << " ";
                if (n->isMethod())
                    w_ << n->className().c_str() << ".";
                w_ << n->name().c_str();
                signature(n, indent);
                child(n->body.get(), indent);
                break;
            }
            case Kind::Arg: {
                auto n = static_cast<Arg const *>(node);
                w_ << " " << n->name().c_str();
                if (n->typeAst != nullptr)
                    child(n->typeAst.get(), indent);
                if (n->value != nullptr)
                    child(n->value.get(), indent);
                if (n->pattern != nullptr)
                    child(n->pattern.get(), indent);
                break;
            }
            case Kind::TypeDecl: {
                auto n = static_cast<TypeDecl const *>(node);
                w_ << " " << n->name().c_str();
                if (n->hasBase())
                    w_ << " extends " << n->base().c_str();
                child(n->fields.get(), indent);
                break;
            }
            case Kind::EnumDecl: {
                auto n = static_cast<EnumDecl const *>(node);
                w_ << " " << n->name().c_str();
                child(n->values.get(), indent);
                break;
            }
            case Kind::FieldType: {
                auto n = static_cast<FieldType const *>(node);
                w_ << " " << n->name.c_str();
                if (n->typeAst != nullptr)
                    child(n->typeAst.get(), indent);
                break;
            }
            case Kind::Assign: {
                auto n = static_cast<Assign const *>(node);
                w_ << " " << n->op();
                child(n->left.get(), indent);
                child(n->right.get(), indent);
                break;
            }
            case Kind::BinaryOp: {
                auto n = static_cast<BinaryOp const *>(node);
                w_ << " " << n->op();
                child(n->left.get(), indent);
                child(n->right.get(), indent);
                break;
            }
            case Kind::UnaryOp: {
                auto n = static_cast<UnaryOp const *>(node);
                w_ << " " << n->op();
                child(n->operand.get(), indent);
                break;
            }
            case Kind::Member: {
                auto n = static_cast<Member const *>(node);
                child(n->object.get(), indent);
                w_ << "\n";
                for (uint32_t i = 0; i < indent + 2; ++i)
                    w_.putChar(' ');
                w_ << "member: " << n->memberName().c_str();
                break;
            }
            case Kind::NamedValue: {
                auto n = static_cast<NamedValue const *>(node);
                w_ << " " << n->name().c_str();
                child(n->value.get(), indent);
                break;
            }
            case Kind::Orelse: {
                auto n = static_cast<Orelse const *>(node);
                child(n->call.get(), indent);
                child(n->value.get(), indent);
                break;
            }
            case Kind::Paren: {
                child(static_cast<Paren const *>(node)->value.get(), indent);
                break;
            }
            case Kind::Is: {
                auto n = static_cast<Is const *>(node);
                child(n->value.get(), indent);
                child(n->pattern.get(), indent);
                break;
            }
            case Kind::As: {
                auto n = static_cast<As const *>(node);
                child(n->source.get(), indent);
                child(n->targetType.get(), indent);
                if (n->orElse != nullptr)
                    child(n->orElse.get(), indent);
                break;
            }
            case Kind::TypePattern: {
                auto n = static_cast<TypePattern const *>(node);
                child(n->typeName.get(), indent);
                child(n->fields.get(), indent);
                break;
            }
            case Kind::MapItem: {
                auto n = static_cast<MapItem const *>(node);
                child(n->key.get(), indent);
                child(n->value.get(), indent);
                break;
            }
            case Kind::Return: {
                auto n = static_cast<Return const *>(node);
                if (n->value != nullptr)
                    child(n->value.get(), indent);
                break;
            }
            case Kind::If: {
                auto n = static_cast<If const *>(node);
                if (n->condition != nullptr)
                    child(n->condition.get(), indent);
                if (n->thenCase != nullptr)
                    child(n->thenCase.get(), indent);
                if (n->elseCase != nullptr)
                    child(n->elseCase.get(), indent);
                break;
            }
            case Kind::While: {
                auto n = static_cast<While const *>(node);
                child(n->condition.get(), indent);
                child(n->body.get(), indent);
                break;
            }
            case Kind::For: {
                auto n = static_cast<For const *>(node);
                w_ << " " << n->iter.c_str();
                if (n->iter2 != Symbol{})
                    w_ << ", " << n->iter2.c_str();
                child(n->container.get(), indent);
                if (n->step != nullptr)
                    child(n->step.get(), indent);
                child(n->body.get(), indent);
                break;
            }
            case Kind::Match: {
                auto n = static_cast<Match const *>(node);
                if (n->value != nullptr)
                    child(n->value.get(), indent);
                for (uint32_t i = 0, e = n->numCases(); i < e; ++i)
                    child(n->caseAt(i), indent);
                if (n->elseCase != nullptr)
                    child(n->elseCase.get(), indent);
                break;
            }
            case Kind::MatchCase: {
                auto n = static_cast<MatchCase const *>(node);
                child(n->pattern.get(), indent);
                child(n->body.get(), indent);
                break;
            }
            default:
                UNREACHABLE;
        }
    }

} // namespace kiddo::dolang::ast
