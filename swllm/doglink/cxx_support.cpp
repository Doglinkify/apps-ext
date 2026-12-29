#include <cstdlib>
#include <cstdio>
#include <new>

#include "syscall.h"

namespace {
constexpr std::size_t alignment = alignof(std::max_align_t);
struct alignas(std::max_align_t) Block {
    std::size_t size;
    Block* next;
};
Block* free_blocks;
std::uintptr_t heap_end;

[[noreturn]] void fail(const char* message) {
    constexpr char prefix[] = "swllm: ";
    doglink::write(0, prefix, sizeof(prefix) - 1);
    const char* end = message;
    while (*end) ++end;
    doglink::write(0, message, end - message);
    doglink::write(0, "\n", 1);
    doglink::exit();
}
}

extern "C" void* malloc(std::size_t size) noexcept {
    if (size == 0) size = 1;
    if (size > SIZE_MAX - alignment - sizeof(Block)) return nullptr;
    size = (size + alignment - 1) & ~(alignment - 1);
    for (Block** link = &free_blocks; *link; link = &(*link)->next) {
        Block* block = *link;
        if (block->size < size) continue;
        const auto excess = block->size - size;
        if (excess >= sizeof(Block) + alignment) {
            auto* tail = new (reinterpret_cast<char*>(block + 1) + size)
                Block{excess - sizeof(Block), block->next};
            *link = tail;
            block->size = size;
        } else {
            *link = block->next;
        }
        return block + 1;
    }

    if (heap_end == 0) {
        heap_end = (doglink::program_break() + alignment - 1) & ~(alignment - 1);
        if (heap_end == 0) return nullptr;
    }
    constexpr std::uintptr_t user_limit = std::uintptr_t{1} << 46;
    if (heap_end >= user_limit || size + sizeof(Block) >= user_limit - heap_end) return nullptr;
    const auto start = heap_end;
    heap_end += sizeof(Block) + size;
    doglink::program_break(heap_end);
    auto* block = new (reinterpret_cast<void*>(start)) Block{size, nullptr};
    return block + 1;
}

extern "C" void free(void* pointer) noexcept {
    if (!pointer) return;
    auto* block = static_cast<Block*>(pointer) - 1;
    auto addr = reinterpret_cast<std::uintptr_t>(block);
    Block* prev = nullptr;
    Block** link = &free_blocks;
    while (*link && reinterpret_cast<std::uintptr_t>(*link) < addr) {
        prev = *link;
        link = &prev->next;
    }
    block->next = *link;
    *link = block;
    if (block->next && addr + sizeof(Block) + block->size == reinterpret_cast<std::uintptr_t>(block->next)) {
        block->size += sizeof(Block) + block->next->size;
        block->next = block->next->next;
    }
    if (prev && reinterpret_cast<std::uintptr_t>(prev) + sizeof(Block) + prev->size == addr) {
        prev->size += sizeof(Block) + block->size;
        prev->next = block->next;
    }
}

void* operator new(std::size_t size) {
    if (void* result = malloc(size)) return result;
    fail("out of memory");
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* ptr) noexcept { free(ptr); }
void operator delete[](void* ptr) noexcept { free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { free(ptr); }

extern "C" char* getenv(const char*) noexcept { return nullptr; }
extern "C" [[noreturn]] void abort() noexcept { fail("aborted"); }

namespace std {
void __throw_bad_alloc() { fail("out of memory"); }
void __throw_bad_array_new_length() { fail("array size overflow"); }
void __throw_logic_error(const char* message) { fail(message); }
void __throw_length_error(const char* message) { fail(message); }
void __throw_out_of_range_fmt(const char*, ...) { fail("index out of range"); }
}
