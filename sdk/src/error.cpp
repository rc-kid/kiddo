#include <cstdarg>

#include <kiddo/kiddo.h>

extern "C" {
    void debug_printf(char const * fmt, ...) {
        char buf[512]; // just to be sure
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        kiddo::debug::write() << buf;
    }
}

namespace {
    char const * error_ = nullptr;
}

namespace kiddo {

    char const * getError() {
        return error_;
    }

    void setError(char const * msg) {
        if (msg == error_)
            return;
        if (error_ != nullptr && Heap::contains(error_))
            Heap::free(const_cast<char *>(error_));
        error_ = msg;
    }

    void setError(String msg) {
        // release the buffer from the string (and from its immutable_ptr) so that the error system owns it
        setError(msg.release().release());
    }

}