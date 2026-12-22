; Windows x64 ABI. RCX=data, EDX=count, R8=state (or XMM2=limit/gain).
; All functions are leaf functions and use only volatile registers.
.code
gain_simd PROC
    shufps xmm2,xmm2,0
g_vectors:
    cmp edx,4
    jb g_tail
    movups xmm0,XMMWORD PTR [rcx]
    mulps xmm0,xmm2
    movups XMMWORD PTR [rcx],xmm0
    add rcx,16
    sub edx,4
    jmp g_vectors
g_tail:
    test edx,edx
    jz g_done
    movss xmm0,DWORD PTR [rcx]
    mulss xmm0,xmm2
    movss DWORD PTR [rcx],xmm0
    add rcx,4
    dec edx
    jmp g_tail
g_done:
    ret
gain_simd ENDP

clip_scalar PROC
    xorps xmm3,xmm3
    subss xmm3,xmm2
cs_loop:
    test edx,edx
    jz cs_done
    movss xmm0,DWORD PTR [rcx]
    minss xmm0,xmm2
    maxss xmm0,xmm3
    movss DWORD PTR [rcx],xmm0
    add rcx,4
    dec edx
    jmp cs_loop
cs_done:
    ret
clip_scalar ENDP

clip_simd PROC
    shufps xmm2,xmm2,0
    xorps xmm3,xmm3
    subps xmm3,xmm2
cv_loop:
    cmp edx,4
    jb cv_tail
    movups xmm0,XMMWORD PTR [rcx]
    minps xmm0,xmm2
    maxps xmm0,xmm3
    movups XMMWORD PTR [rcx],xmm0
    add rcx,16
    sub edx,4
    jmp cv_loop
cv_tail:
    test edx,edx
    jz cv_done
    movss xmm0,DWORD PTR [rcx]
    minss xmm0,xmm2
    maxss xmm0,xmm3
    movss DWORD PTR [rcx],xmm0
    add rcx,4
    dec edx
    jmp cv_tail
cv_done:
    ret
clip_simd ENDP

; FilterState: b0,b1,b2,a1,a2,z1,z2 (float offsets 0..24).
filter_asm PROC
f_loop:
    test edx,edx
    jz f_done
    movss xmm0,DWORD PTR [rcx]
    movaps xmm1,xmm0
    mulss xmm1,DWORD PTR [r8]
    addss xmm1,DWORD PTR [r8+20]
    movaps xmm2,xmm0
    mulss xmm2,DWORD PTR [r8+4]
    movaps xmm3,xmm1
    mulss xmm3,DWORD PTR [r8+12]
    subss xmm2,xmm3
    addss xmm2,DWORD PTR [r8+24]
    movss DWORD PTR [r8+20],xmm2
    mulss xmm0,DWORD PTR [r8+8]
    movaps xmm3,xmm1
    mulss xmm3,DWORD PTR [r8+16]
    subss xmm0,xmm3
    movss DWORD PTR [r8+24],xmm0
    movss DWORD PTR [rcx],xmm1
    add rcx,4
    dec edx
    jmp f_loop
f_done:
    ret
filter_asm ENDP

; DelayState: buffer pointer 0, size 8, position 12, feedback 16, wet 20.
delay_asm PROC
    mov r9,QWORD PTR [r8]
    mov r10d,DWORD PTR [r8+12]
d_loop:
    test edx,edx
    jz d_done
    movss xmm0,DWORD PTR [rcx]
    movss xmm1,DWORD PTR [r9+r10*4]
    movaps xmm2,xmm1
    mulss xmm2,DWORD PTR [r8+16]
    addss xmm2,xmm0
    movss DWORD PTR [r9+r10*4],xmm2
    subss xmm1,xmm0
    mulss xmm1,DWORD PTR [r8+20]
    addss xmm0,xmm1
    movss DWORD PTR [rcx],xmm0
    inc r10d
    cmp r10d,DWORD PTR [r8+8]
    jb d_next
    xor r10d,r10d
d_next:
    add rcx,4
    dec edx
    jmp d_loop
d_done:
    mov DWORD PTR [r8+12],r10d
    ret
delay_asm ENDP
END
