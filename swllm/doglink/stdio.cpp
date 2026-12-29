#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "syscall.h"

FILE* stdout = reinterpret_cast<FILE*>(1);
FILE* stderr = reinterpret_cast<FILE*>(2);

namespace {
std::size_t fd(FILE* stream) { return stream == stdout ? 1 : 0; }

struct Output {
    FILE* stream;
    char buffer[512];
    std::size_t used = 0;
    int count = 0;

    void flush() {
        if (used) doglink::write(fd(stream), buffer, used);
        used = 0;
    }
    void put(char c) {
        if (used == sizeof(buffer)) flush();
        buffer[used++] = c;
        ++count;
    }
    void text(const char* s) {
        while (*s) put(*s++);
    }
    void number(unsigned long long value, unsigned base = 10,
                bool upper = false, unsigned min_width = 0, char pad = ' ') {
        char reversed[24];
        const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
        unsigned n = 0;
        do {
            reversed[n++] = digits[value % base];
            value /= base;
        } while (value);
        for (unsigned i = n; i < min_width; ++i) put(pad);
        while (n) put(reversed[--n]);
    }
    void signed_number(long long value) {
        if (value < 0) {
            put('-');
            number(0ull - static_cast<unsigned long long>(value));
        } else {
            number(static_cast<unsigned long long>(value));
        }
    }
    void fixed(double value, unsigned precision) {
        if (value != value) { text("nan"); return; }
        if (value < 0) { put('-'); value = -value; }
        if (value >= 0x1p64) { text("inf"); return; }
        auto whole = static_cast<unsigned long long>(value);
        unsigned long long scale = 1;
        for (unsigned i = 0; i < precision; ++i) scale *= 10;
        auto fraction = static_cast<unsigned long long>((value - whole) * scale + 0.5);
        if (fraction == scale) { ++whole; fraction = 0; }
        number(whole);
        if (precision) { put('.'); number(fraction, 10, false, precision, '0'); }
    }
};
}

extern "C" int vfprintf(FILE* stream, const char* format, va_list args) {
    Output out{stream, {}};
    for (const char* p = format; *p; ++p) {
        if (*p != '%') { out.put(*p); continue; }
        if (!*++p) break;
        const bool left = *p == '-';
        if (left) ++p;
        const char pad = *p == '0' ? '0' : ' ';
        unsigned width = 0;
        while (*p >= '0' && *p <= '9') width = width * 10 + *p++ - '0';
        unsigned precision = 6;
        if (*p == '.') {
            precision = 0;
            ++p;
            while (*p >= '0' && *p <= '9') precision = precision * 10 + *p++ - '0';
            if (precision > 9) precision = 9;
        }
        enum Length { integer, long_int, long_long, size } length = integer;
        if (*p == 'z') { length = size; ++p; }
        if (*p == 'l') {
            length = long_int;
            if (*++p == 'l') { length = long_long; ++p; }
        }
        if (!*p) break;
        switch (*p) {
            case '%': out.put('%'); break;
            case 's': {
                const char* value = va_arg(args, const char*);
                if (!value) value = "(null)";
                const auto n = strlen(value);
                if (!left) for (auto i = n; i < width; ++i) out.put(' ');
                out.text(value);
                if (left) for (auto i = n; i < width; ++i) out.put(' ');
                break;
            }
            case 'c': out.put(static_cast<char>(va_arg(args, int))); break;
            case 'd':
            case 'i':
                if (length == long_long) out.signed_number(va_arg(args, long long));
                else if (length == long_int) out.signed_number(va_arg(args, long));
                else if (length == size) out.signed_number(va_arg(args, std::ptrdiff_t));
                else out.signed_number(va_arg(args, int));
                break;
            case 'u':
            case 'x':
            case 'X': {
                unsigned long long value;
                if (length == long_long) value = va_arg(args, unsigned long long);
                else if (length == long_int) value = va_arg(args, unsigned long);
                else if (length == size) value = va_arg(args, std::size_t);
                else value = va_arg(args, unsigned);
                out.number(value, *p == 'u' ? 10 : 16, *p == 'X', width, pad);
                break;
            }
            case 'p':
                out.text("0x");
                out.number(reinterpret_cast<std::uintptr_t>(va_arg(args, void*)), 16);
                break;
            case 'f': out.fixed(va_arg(args, double), precision); break;
            default: out.put('%'); out.put(*p); break;
        }
    }
    out.flush();
    return out.count;
}

extern "C" int fprintf(FILE* stream, const char* format, ...) {
    va_list args;
    va_start(args, format);
    const int result = vfprintf(stream, format, args);
    va_end(args);
    return result;
}

extern "C" int printf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    const int result = vfprintf(stdout, format, args);
    va_end(args);
    return result;
}

extern "C" int fputs(const char* text, FILE* stream) {
    const auto count = strlen(text);
    if (count) doglink::write(fd(stream), text, count);
    return 0;
}

extern "C" int fputc(int value, FILE* stream) {
    const auto c = static_cast<unsigned char>(value);
    doglink::write(fd(stream), &c, 1);
    return c;
}

extern "C" int puts(const char* text) {
    fputs(text, stdout);
    fputc('\n', stdout);
    return 0;
}

extern "C" std::size_t fwrite(const void* data, std::size_t size, std::size_t count, FILE* stream) {
    if (!size || !count || count > SIZE_MAX / size) return 0;
    doglink::write(fd(stream), data, size * count);
    return count;
}

extern "C" int fflush(FILE*) { return 0; }
