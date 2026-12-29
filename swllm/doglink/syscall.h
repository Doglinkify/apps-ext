#ifndef SWLLM_DOGLinkOS_SYSCALL_H
#define SWLLM_DOGLinkOS_SYSCALL_H

#include <cstddef>
#include <cstdint>

namespace doglink {

inline bool open(const char* path, std::size_t length, bool create, std::size_t& fd) {
    std::uint64_t result;
    register std::uintptr_t create_reg asm("r10") = create ? 1u : 0u;
    asm volatile("int $0x80"
                 : "=S"(result)
                 : "a"(12), "D"(path), "c"(length), "r"(create_reg)
                 : "memory");
    if (result == UINT64_MAX) return false;
    fd = static_cast<std::size_t>(result);
    return true;
}

inline bool open(const char* path, std::size_t& fd) {
    std::size_t length = 0;
    while (path[length] != '\0') ++length;
    return open(path, length, false, fd);
}

inline void read_exact(std::size_t fd, void* buffer, std::size_t length) {
    asm volatile("int $0x80" : : "a"(13), "S"(fd), "D"(buffer), "c"(length) : "memory");
}

inline std::uintptr_t program_break(std::uintptr_t address = 0) {
    std::uintptr_t previous;
    asm volatile("int $0x80" : "=S"(previous) : "a"(7), "D"(address) : "memory");
    return previous;
}

[[noreturn]] inline void exit() {
    asm volatile("int $0x80" : : "a"(4) : "memory");
    __builtin_trap();
}

inline bool seek(std::size_t fd, std::int64_t offset, std::size_t origin,
                 std::size_t& position) {
    register std::uint64_t result asm("r10");
    asm volatile("int $0x80"
                 : "=r"(result)
                 : "a"(14), "S"(fd), "D"(origin), "c"(offset)
                 : "memory");
    if (result == UINT64_MAX) return false;
    position = static_cast<std::size_t>(result);
    return true;
}

inline void close(std::size_t fd) {
    asm volatile("int $0x80" : : "a"(15), "S"(fd) : "memory");
}

inline void write(std::size_t fd, const void* buffer, std::size_t length) {
    asm volatile("int $0x80"
                 :
                 : "a"(1), "D"(fd), "S"(buffer), "c"(length)
                 : "memory");
}

inline int getchar() {
    std::uint64_t result;
    do {
        asm volatile("int $0x80" : "=c"(result) : "a"(5));
    } while (result == 0xffu);
    return static_cast<int>(result & 0xffu);
}

inline std::uint64_t ticks() {
    std::uint64_t result;
    asm volatile("int $0x80" : "=c"(result) : "a"(10));
    return result;
}

}  // namespace doglink

#endif
