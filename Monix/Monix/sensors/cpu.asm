; cpu.asm - CPU low-level sensor primitives (MASM x64)
; User-mode safe subset: RDTSC/RDTSCP/CPUID.
; Privileged instructions are deliberately rejected instead of faulting.

.code

EXTERN Sleep:PROC

cpu_read_tsc PROC
    lfence
    rdtsc
    shl rdx, 32
    or  rax, rdx
    lfence
    ret
cpu_read_tsc ENDP

cpu_read_tscp PROC
    lfence
    rdtscp
    test rcx, rcx
    jz   tscp_noaux
    mov  [rcx], ecx
tscp_noaux:
    shl rdx, 32
    or   rax, rdx
    lfence
    ret
cpu_read_tscp ENDP

cpu_cpuid PROC
    push rbx
    push rsi
    push rdi

    mov  r10d, ecx
    mov  esi, edx
    mov  r11, r8
    mov  rdi, r9
    mov  r8,  [rsp+64]
    mov  r9,  [rsp+72]

    mov  eax, r10d
    mov  ecx, esi
    cpuid

    test r11, r11
    jz   cpuid_no_eax
    mov  [r11], eax
cpuid_no_eax:
    test rdi, rdi
    jz   cpuid_no_ebx
    mov  [rdi], ebx
cpuid_no_ebx:
    test r8, r8
    jz   cpuid_no_ecx
    mov  [r8], ecx
cpuid_no_ecx:
    test r9, r9
    jz   cpuid_done
    mov  [r9], edx
cpuid_done:
    pop  rdi
    pop  rsi
    pop  rbx
    ret
cpu_cpuid ENDP

cpu_identify PROC
    push rbx
    push rsi
    push rdi

    mov  rdi, rcx
    test rdi, rdi
    jz   identify_done

    ; Zero the fixed-size output. CpuInfo is 94 bytes.
    xor  eax, eax
    mov  ecx, 94 / 8
    mov  rsi, rdi
    rep stosq
    mov  byte ptr [rdi+92], 0
    mov  rdi, rsi

    ; CPUID leaf 0: vendor + maximum basic leaf.
    xor  eax, eax
    xor  ecx, ecx
    cpuid
    mov  r10d, eax
    mov  [rdi+0], ebx
    mov  [rdi+4], edx
    mov  [rdi+8], ecx
    mov  byte ptr [rdi+12], 0

    ; CPUID leaf 1: family/model/stepping + feature flags.
    cmp  r10d, 1
    jb   identify_extended

    mov  eax, 1
    xor  ecx, ecx
    cpuid
    mov  esi, eax

    mov  eax, esi
    and  eax, 0Fh
    mov  [rdi+70], eax

    mov  eax, esi
    shr  eax, 4
    and  eax, 0Fh
    mov  [rdi+66], eax

    mov  eax, esi
    shr  eax, 8
    and  eax, 0Fh
    mov  [rdi+62], eax

    mov  [rdi+82], edx
    mov  [rdi+86], ecx

    mov  eax, ebx
    shr  eax, 16
    and  eax, 0FFh
    mov  [rdi+74], eax
    mov  [rdi+78], eax

    ; CPUID leaf 7 only when advertised.
    cmp  r10d, 7
    jb   identify_extended
    mov  eax, 7
    xor  ecx, ecx
    cpuid
    mov  [rdi+90], ebx

identify_extended:
    ; CPUID 0x80000000: discover supported extended leaves.
    mov  eax, 80000000h
    xor  ecx, ecx
    cpuid
    mov  r10d, eax

    ; Brand string only when all three brand leaves exist.
    cmp  r10d, 80000004h
    jb   identify_done

    mov  eax, 80000002h
    cpuid
    mov  [rdi+13], eax
    mov  [rdi+17], ebx
    mov  [rdi+21], ecx
    mov  [rdi+25], edx

    mov  eax, 80000003h
    cpuid
    mov  [rdi+29], eax
    mov  [rdi+33], ebx
    mov  [rdi+37], ecx
    mov  [rdi+41], edx

    mov  eax, 80000004h
    cpuid
    mov  [rdi+45], eax
    mov  [rdi+49], ebx
    mov  [rdi+53], ecx
    mov  [rdi+57], edx
    mov  byte ptr [rdi+61], 0

identify_done:
    pop  rdi
    pop  rsi
    pop  rbx
    ret
cpu_identify ENDP

; RDPMC is permission-controlled in user mode. There is no portable
; exception recovery mechanism in this leaf, so report unavailable.
cpu_read_perf_counter PROC
    xor eax, eax
    xor edx, edx
    ret
cpu_read_perf_counter ENDP

cpu_supports_rdtscp PROC
    push rbx

    mov  eax, 80000000h
    xor  ecx, ecx
    cpuid
    cmp  eax, 80000001h
    jb   no_rdtscp

    mov  eax, 80000001h
    xor  ecx, ecx
    cpuid
    bt   edx, 27
    setc al
    movzx eax, al
    pop  rbx
    ret

no_rdtscp:
    xor eax, eax
    pop rbx
    ret
cpu_supports_rdtscp ENDP

; RDMSR is privileged in user mode and faults at CPL>0.
; Keep the ABI but return failure without executing it.
cpu_read_msr PROC
    xor eax, eax
    test rdx, rdx
    jz   msr_done
    mov qword ptr [rdx], 0
msr_done:
    ret
cpu_read_msr ENDP

; Measure TSC ticks across an OS sleep. This avoids the old fixed
; 3.5 GHz assumption and therefore works across CPU frequencies.
cpu_read_tsc_delta PROC
    push rbx
    push rsi
    push rdi

    mov  esi, ecx
    call cpu_read_tsc
    mov  rdi, rax

    mov  ecx, esi
    call Sleep

    call cpu_read_tsc
    sub  rax, rdi

    pop  rdi
    pop  rsi
    pop  rbx
    ret
cpu_read_tsc_delta ENDP

END
