#include <stddef.h>
#include <stdint.h>

void* memcpy(void* dst, const void* src, size_t count) {
    void* result = dst;
    __asm__ volatile("rep movsb" : "+D"(dst), "+S"(src), "+c"(count) : : "memory");
    return result;
}

void* memset(void* dst, int value, size_t count) {
    void* result = dst;
    __asm__ volatile("rep stosb" : "+D"(dst), "+c"(count) : "a"((unsigned char)value) : "memory");
    return result;
}

void* memmove(void* dst, const void* src, size_t count) {
    uintptr_t d = (uintptr_t)dst, s = (uintptr_t)src;
    if (d <= s || d - s >= count) return memcpy(dst, src, count);
    unsigned char* out = dst;
    const unsigned char* in = src;
    while (count) {
        --count;
        out[count] = in[count];
    }
    return dst;
}

int memcmp(const void* a, const void* b, size_t count) {
    const unsigned char* left = a;
    const unsigned char* right = b;
    for (size_t i = 0; i < count; ++i) {
        if (left[i] != right[i]) return (int)left[i] - (int)right[i];
    }
    return 0;
}

void* memchr(const void* ptr, int c, size_t count) {
    const unsigned char* data = ptr;
    for (size_t i = 0; i < count; ++i) {
        if (data[i] == (unsigned char)c) return (void*)(data + i);
    }
    return NULL;
}

size_t strlen(const char* ptr) {
    const char* end = ptr;
    while (*end) ++end;
    return (size_t)(end - ptr);
}
