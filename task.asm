    .section .text
    .globl _start
_start:
    addi x10, x0, 64
    lw   x11, 0(x10)     

    addi x10, x10, 1024
    lw   x11, 0(x10)     

    addi x10, x10, 1024
    lw   x11, 0(x10)      

    addi x10, x10, 1024
    lw   x11, 0(x10)     

    addi x10, x10, 1024
    lw   x11, 0(x10)      

    addi x10, x0, 96
    addi x12, x0, 11     

loop:
    lw   x11, 0(x10)      
    addi x12, x12, -1
    bne  x12, x0, loop

    ecall
