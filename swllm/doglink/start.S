.text
.globl _start
.type _start, @function
_start:
    cld
    xor %ebp, %ebp
    and $-16, %rsp
    call doglink_main
    mov $4, %eax
    int $0x80
    ud2
.size _start, .-_start
.section .note.GNU-stack,"",@progbits
