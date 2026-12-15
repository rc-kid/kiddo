#include <kiddo/dolang/pretty_printer.h>

namespace kiddo::dolang::ast {

    void PrettyPrinter::spaces(uint32_t n) {
        for (uint32_t i = 0; i < n; ++i)
            w_.putChar(' ');
    }

    void PrettyPrinter::newLine(uint32_t indent) {
        w_.putChar('\n');
        spaces(indent);
    }

    void PrettyPrinter::listItems(List const * list, uint32_t indent) {
        if (list->multiLine) {
            for (uint32_t i = 0, e = list->size(); i < e; ++i) {
                newLine(indent + 2);
                visit(list->child(i), indent + 2);
            }
            newLine(indent);
        } else {
            for (uint32_t i = 0, e = list->size(); i < e; ++i) {
                if (i != 0)
                    w_ << ", ";
                visit(list->child(i), indent);
            }
        }
    }

    void PrettyPrinter::bracketed(List const * list, char open, char close, uint32_t indent) {
        w_.putChar(open);
        listItems(list, indent);
        w_.putChar(close);
    }

    void PrettyPrinter::signature(FunType const * node, uint32_t indent) {
        if (node->args != nullptr)
            bracketed(node->args.get(), '(', ')', indent);
        if (node->returnType != nullptr) {
            w_ << " -> ";
            if (node->optionalReturn())
                w_ << "optional ";
            visit(node->returnType.get(), indent);
        }
    }

    void PrettyPrinter::text(TextLiteral const & text) {
        w_ << "\"";
        for (char const * p = text.c_str(); *p != '\0'; ++p) {
            switch (*p) {
                case '\n':
                    w_ << "\\n";
                    break;
                case '\r':
                    w_ << "\\r";
                    break;
                case '\t':
                    w_ << "\\t";
                    break;
                case '"':
                    w_ << "\\\"";
                    break;
                case '\\':
                    w_ << "\\\\";
                    break;
                default:
                    w_.putChar(*p);
            }
        }
        w_ << "\"";
    }

    void PrettyPrinter::visit(Node const * node, uint32_t indent) {
        switch (node->kind) {
#define CASE(TYPE, ...) case TYPE::KIND: { auto n = static_cast<TYPE const *>(node); (void)n; __VA_ARGS__ break; }
            CASE(Error,
                w_ << "ERROR at (" << n->loc.line << ":" << n->loc.col << "): " << n->msg.c_str();
            )
            CASE(Program,
                // program does not extra indent and puts each child on its own line
                for (Node const * child : *n) {
                    spaces(indent);
                    visit(child, indent);
                    w_.putChar('\n');
                }
                if (n->size() == 0)
                    w_.putChar('\n');
            )
            CASE(Block,
                for (Node const * child : *n) {
                    newLine(indent + 2);
                    visit(child, indent + 2);
                }
            )
            CASE(List,
                listItems(n, indent);
            )
            CASE(TupleType,
                bracketed(n, '(', ')', indent);
            )
            CASE(TupleLiteral,
                bracketed(n, '(', ')', indent);
            )
            CASE(TuplePattern,
                bracketed(n, '(', ')', indent);
            )
            CASE(ArrayPattern,
                bracketed(n, '[', ']', indent);
            )
            CASE(ArrayLiteral,
                bracketed(n, '[', ']', indent);
            )
            CASE(MapLiteral,
                bracketed(n, '{', '}', indent);
            )
            CASE(SymbolName,
                w_ << n->name.c_str();
            )
            CASE(Number,
                // literals are always decimal in the source, so they are printed as such (in their shortest form)
                w_ << n->num;
            )
            CASE(Text,
                text(n->text);
            )
            CASE(UseDecl,
                w_ << "use " << n->module.c_str();
            )
            CASE(VarDecl,
                switch (n->binding) {
                    case TokenKind::kwGlobal:
                        w_ << "global ";
                        break;
                    case TokenKind::kwConst:
                        w_ << "const ";
                        break;
                    case TokenKind::kwLet:
                        w_ << "let ";
                        break;
                    default:
                        UNREACHABLE;
                }
                w_ << n->name.c_str();
                if (n->type != nullptr) {
                    w_ << " : ";
                    visit(n->type.get(), indent);
                }
                if (n->value != nullptr) {
                    w_ << " = ";
                    visit(n->value.get(), indent);
                }
            )
            CASE(FunType,
                w_ << "fun";
                signature(n, indent);
            )
            CASE(EventType,
                w_ << "event";
                signature(n, indent);
            )
            CASE(Function,
                w_ << "fun";
                signature(n, indent);
                ASSERT(n->body != nullptr);
                visit(n->body.get(), indent);
            )
            CASE(NamedFunction,
                w_ << "fun ";
                if (n->isMethod())
                    w_ << n->className().c_str() << ".";
                w_ << n->name().c_str();
                signature(n, indent);
                ASSERT(n->body != nullptr);
                visit(n->body.get(), indent);
            )
            CASE(Arg,
                w_ << n->name().c_str();
                if (n->type != nullptr) {
                    w_ << " : ";
                    visit(n->type.get(), indent);
                }
                if (n->value != nullptr) {
                    w_ << " = ";
                    visit(n->value.get(), indent);
                }
                if (n->pattern != nullptr) {
                    w_ << " is ";
                    visit(n->pattern.get(), indent);
                }
            )
            CASE(TypeDecl,
                w_ << "type " << n->name().c_str();
                if (n->hasBase())
                    w_ << " extends " << n->base().c_str();
                w_ << " = ";
                bracketed(n->fields.get(), '(', ')', indent);
            )
            CASE(EnumDecl,
                // the values have no brackets, the multi-line form is a block of values, one per line
                w_ << "enum " << n->name().c_str() << " =";
                List const * values = n->values.get();
                if (values->multiLine) {
                    for (Node const * value : *values) {
                        newLine(indent + 2);
                        visit(value, indent + 2);
                    }
                } else {
                    w_ << " ";
                    listItems(values, indent);
                }
            )
            CASE(ArrayType,
                w_ << "[";
                visit(n->elementType.get(), indent);
                w_ << "]";
            )
            CASE(FieldType,
                w_ << n->name.c_str();
                if (n->type != nullptr) {
                    w_ << " : ";
                    visit(n->type.get(), indent);
                }
            )
            CASE(MapType,
                w_ << "{";
                visit(n->keyType.get(), indent);
                w_ << " -> ";
                visit(n->valueType.get(), indent);
                w_ << "}";
            )
            CASE(Assign,
                visit(n->left.get(), indent);
                w_ << " " << n->op() << " ";
                visit(n->right.get(), indent);
            )
            CASE(BinaryOp,
                visit(n->left.get(), indent);
                if (n->op() == TokenKind::opSquareOpen) {
                    w_ << "[";
                    visit(n->right.get(), indent);
                    w_ << "]";
                } else {
                    w_ << " " << n->op() << " ";
                    visit(n->right.get(), indent);
                }
            )
            CASE(UnaryOp,
                w_ << n->op();
                if (n->op() != TokenKind::opSub) // no space for minus sign
                    w_ << " ";
                visit(n->operand.get(), indent);
            )
            CASE(Member,
                visit(n->object.get(), indent);
                w_ << "." << n->memberName().c_str();
            )
            CASE(Call,
                visit(n->callee.get(), indent);
                bracketed(n, '(', ')', indent);
            )
            CASE(NamedValue,
                w_ << n->name().c_str() << " = ";
                visit(n->value.get(), indent);
            )
            CASE(Orelse,
                visit(n->call.get(), indent);
                w_ << " orelse ";
                visit(n->value.get(), indent);
            )
            CASE(Paren,
                w_ << "(";
                visit(n->value.get(), indent);
                w_ << ")";
            )
            CASE(Is,
                visit(n->value.get(), indent);
                w_ << " is ";
                visit(n->pattern.get(), indent);
            )
            CASE(As,
                visit(n->source.get(), indent);
                w_ << " as ";
                visit(n->targetType.get(), indent);
                if (n->orElse != nullptr) {
                    w_ << " orelse ";
                    visit(n->orElse.get(), indent);
                }
            )
            CASE(TypePattern,
                visit(n->typeName.get(), indent);
                visit(n->fields.get(), indent);
            )
            // the wildcard class is used for both patterns, so it has no single KIND
            case Kind::AnyPattern:
                w_ << "_";
                break;
            case Kind::RestPattern:
                w_ << "*";
                break;
            CASE(MapItem,
                visit(n->key.get(), indent);
                w_ << " -> ";
                visit(n->value.get(), indent);
            )
            CASE(Break,
                w_ << "break";
            )
            CASE(Continue,
                w_ << "continue";
            )
            CASE(Return,
                w_ << "return";
                if (n->value != nullptr) {
                    w_ << " ";
                    visit(n->value.get(), indent);
                }
            )
            CASE(If,
                w_ << "if ";
                visit(n->condition.get(), indent);
                w_ << " then";
                visit(n->thenCase.get(), indent);
                if (n->elseCase != nullptr) {
                    // else case is on a new line, indented same as the if
                    newLine(indent);
                    w_ << "else";
                    visit(n->elseCase.get(), indent);
                }
            )
            CASE(Match,
                w_ << "match ";
                visit(n->value.get(), indent);
                w_ << " when";
                for (uint32_t i = 0, e = n->numCases(); i < e; ++i)
                    visit(n->caseAt(i), indent);
                if (n->elseCase != nullptr) {
                    // match statement has the else case on its own line, at the indentation of the cases, while the expression is all on a single line
                    if (n->elseCase->kind == Kind::Block) {
                        newLine(indent + 2);
                        w_ << "else";
                        visit(n->elseCase.get(), indent + 2);
                    } else {
                        w_ << " else ";
                        visit(n->elseCase.get(), indent);
                    }
                }
            )
            CASE(MatchCase,
                // case of the match statement is on its own line, indented from the match, while the expression is all on a single line
                if (n->body->kind == Kind::Block) {
                    newLine(indent + 2);
                    w_ << "is ";
                    visit(n->pattern.get(), indent);
                    w_ << " then";
                    visit(n->body.get(), indent + 2);
                } else {
                    w_ << " is ";
                    visit(n->pattern.get(), indent);
                    w_ << " then ";
                    visit(n->body.get(), indent);
                }
            )
            CASE(While,
                w_ << "while ";
                visit(n->condition.get(), indent);
                w_ << " do";
                visit(n->body.get(), indent);
            )
            CASE(For,
                w_ << "for " << n->iter.c_str();
                if (n->iter2 != Symbol{})
                    w_ << ", " << n->iter2.c_str();
                w_ << " in ";
                visit(n->container.get(), indent);
                if (n->step != nullptr) {
                    w_ << " step ";
                    visit(n->step.get(), indent);
                }
                w_ << " do";
                visit(n->body.get(), indent);
            )
            CASE(Test,
                w_ << "test ";
                visit(n->value.get(), indent);
            )
            CASE(Write,
                w_ << "write ";
                visit(n->value.get(), indent);
            )
#undef CASE
            default:
                UNREACHABLE;
        }
    }

} // namespace kiddo::dolang::ast
