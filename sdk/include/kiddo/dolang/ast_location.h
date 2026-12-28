#pragma once

#include <kiddo/kiddo.h>

namespace kiddo::dolang2::ast {

    class Location {
    public:
        uint16_t line;
        uint16_t col;

        bool operator == (Location const & other) const { 
            return line == other.line && col == other.col; 
        }
        bool operator != (Location const & other) const { 
            return line != other.line || col != other.col; 
        }
        
    } __attribute__((packed)); // kiddo::dolang2::ast::Location

    static_assert(sizeof(Location) == 4, "Location should be 4 bytes");

    inline void write(Writer & w, Location const & loc) {
        w << "(" << loc.line << ":" << loc.col << ")";
    }

} // namespace kiddo::dolang2::ast
