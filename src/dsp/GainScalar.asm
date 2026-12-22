; Handwritten Intel x64 scalar floating-point gain. No C++ calls.
; Leaf functions use only volatile RCX, EDX, XMM0, XMM2, XMM3.
; No stack frame or nonvolatile register modifications are needed.
.code
gain_scalar PROC
    test edx, edx
    jz constant_done
constant_loop:
    movss xmm0, DWORD PTR [rcx]
    mulss xmm0, xmm2
    movss DWORD PTR [rcx], xmm0
    add rcx, 4
    dec edx
    jnz constant_loop
constant_done:
    ret
gain_scalar ENDP

gain_ramp_scalar PROC
    test edx, edx
    jz ramp_done
ramp_loop:
    movss xmm0, DWORD PTR [rcx]
    mulss xmm0, xmm2
    movss DWORD PTR [rcx], xmm0
    addss xmm2, xmm3
    add rcx, 4
    dec edx
    jnz ramp_loop
ramp_done:
    ret
gain_ramp_scalar ENDP
END
