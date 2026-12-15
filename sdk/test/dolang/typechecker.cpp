#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/parser.h>
#include <kiddo/dolang/metadata.h>
#include <kiddo/dolang/typechecker.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    /** Parses the source
     */
    unique_ptr<ast::Node> parse(char const * source) {
        MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source), static_cast<uint32_t>(std::strlen(source))}};
        Parser parser{stream};
        return parser.parse();
    }

    /** Parses and typechecks the source, returning the typechecked ast.
     */
    unique_ptr<ast::Node> typecheck(char const * source) {
        auto result = parse(source);
        Typechecker::check(result.get());
        return result;
    }

    /** Clears the interning pools and type singletons at the end of each test. Types are cleared first, as the named types are keyed by symbols.
     */
    class ClearPools {
    public:
        ~ClearPools() {
            meta::NamedType::clear();
            Symbol::clear();
            TextLiteral::clear();
        }
    };

} // anonymous namespace

TEST(dolang, typechecker_empty) {
    /*
    ClearPools clear_;
    auto program = typecheck("\n");
    EXPECT(program->type == meta::Type::Void());
    */
}
