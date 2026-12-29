#include <kiddo/dolang/ast.h>

namespace kiddo::dolang::ast {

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
            case Kind::Boolean: w << "Boolean"; break;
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
