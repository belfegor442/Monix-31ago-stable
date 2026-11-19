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
    mov  r8, rcx
    lfence
    rdtscp
    test r8, r8
    jz   tscp_noaux
    mov  [r8], ecx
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

    ; Zero the whole output. CpuInfo is 164 bytes with natural alignment
    ; (vendor[13]+brand[49] pad to offset 64, then 25 dwords = 164).
    xor  eax, eax
    mov  ecx, 41
    mov  rsi, rdi
    rep  stosd
    mov  rdi, rsi

    ; CPUID leaf 0: vendor + maximum basic leaf.
    xor  eax, eax
    xor  ecx, ecx
    cpuid
    mov  r10d, eax               ; maxBasic (kept through the basic phase)
    mov  r9d, eax                ; ...and carried into the extended phase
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
    mov  [rdi+84], edx              ; featuresEdx
    mov  [rdi+88], ecx              ; featuresEcx

    mov  eax, ebx
    shr  eax, 16
    and  eax, 0FFh
    mov  [rdi+80], eax              ; logicalCores = EBX[23:16]
    mov  [rdi+76], eax              ; physicalCores default (refined below)

    mov  eax, ebx
    shr  eax, 8
    and  eax, 0FFh
    shl  eax, 3
    mov  [rdi+96], eax              ; cacheLineSize = EBX[15:8] * 8

    mov  eax, ebx
    shr  eax, 24
    mov  [rdi+112], eax             ; apicId = EBX[31:24]

    ; family = base[11:8]; add extended family when the base is 0Fh.
    mov  eax, esi
    shr  eax, 8
    and  eax, 0Fh
    cmp  eax, 0Fh
    jne  identify_family_done
    mov  ecx, esi
    shr  ecx, 20
    and  ecx, 0FFh
    add  eax, ecx
identify_family_done:
    mov  [rdi+64], eax

    ; model = base[7:4]; merge extended model[19:16] for family 6 or 0Fh.
    mov  eax, esi
    shr  eax, 4
    and  eax, 0Fh
    mov  ecx, esi
    shr  ecx, 8
    and  ecx, 0Fh
    cmp  ecx, 6
    je   identify_model_ext
    cmp  ecx, 0Fh
    jne  identify_model_done
identify_model_ext:
    mov  edx, esi
    shr  edx, 16
    and  edx, 0Fh
    shl  edx, 4
    or   eax, edx
identify_model_done:
    mov  [rdi+68], eax

    mov  eax, esi
    and  eax, 0Fh
    mov  [rdi+72], eax              ; stepping

    ; CPUID leaf 7 only when advertised.
    cmp  r10d, 7
    jb   identify_cores
    mov  eax, 7
    xor  ecx, ecx
    cpuid
    mov  [rdi+92], ebx              ; extFeatures

identify_cores:
    ; physicalCores = logicalCores >> SMT shift (CPUID 0Bh subleaf 0).
    cmp  r10d, 0Bh
    jb   identify_extended
    mov  eax, 0Bh
    xor  ecx, ecx
    cpuid
    mov  ecx, eax
    and  ecx, 1Fh
    jz   identify_extended
    cmp  ecx, 3
    ja   identify_extended
    mov  eax, [rdi+80]
    shr  eax, cl
    test eax, eax
    jnz  identify_phys_done
    mov  eax, 1
identify_phys_done:
    mov  [rdi+76], eax

identify_extended:
    ; CPUID 0x80000000: discover supported extended leaves.
    mov  eax, 80000000h
    xor  ecx, ecx
    cpuid
    mov  r10d, eax               ; maxExtLeaf

    ; ---------------------------------------------------------------
    ; Cache sizes. Deterministic cache parameters (leaf 4 on Intel,
    ; leaf 0x8000001D on AMD) share one layout:
    ;   EAX[4:0]   cache type (1=L1d 2=L1i 3=L2 4=L3, 0=last)
    ;   EBX[11:0]  line size - 1
    ;   EBX[21:12] line partitions - 1
    ;   EBX[31:22] ways - 1
    ;   ECX        number of sets - 1
    ; size = line * partitions * ways * sets.
    ; Falls back to the legacy AMD leaves 0x80000005/06 (K8/K10)
    ; which report L1d/L2/L3 directly in KB / 512KB units.
    ; ---------------------------------------------------------------
    cmp  r9d, 4                  ; maxBasic (still valid here)
    jb   cache_try_amd
    mov  r8d, 4
    jmp  cache_run

cache_try_amd:
    cmp  r10d, 8000001Dh
    jb   cache_legacy
    mov  r8d, 8000001Dh

cache_run:
    xor  esi, esi                ; subleaf counter

cache_next:
    mov  eax, r8d
    mov  ecx, esi
    cpuid
    mov  r9d, ecx                ; sets (r9 no longer carries maxBasic)
    mov  edx, eax
    and  edx, 1Fh                ; type
    jz   cache_leaf_done

    mov  r11d, ebx
    and  r11d, 0FFFh
    inc  r11d                    ; line bytes
    mov  eax, ebx
    shr  eax, 12
    and  eax, 03FFh
    inc  eax                     ; partitions
    imul r11, rax
    mov  eax, ebx
    shr  eax, 22
    inc  eax                     ; ways
    imul r11, rax
    mov  eax, r9d
    inc  eax                     ; sets
    imul r11, rax                ; total bytes
    add  r11, 1023
    shr  r11, 10                 ; KB, rounded up

    cmp  edx, 1
    je   cache_store_l1
    cmp  edx, 2
    je   cache_store_l1i
    cmp  edx, 3
    je   cache_store_l2
    cmp  edx, 4
    je   cache_store_l3
    jmp  cache_advance

cache_store_l1:
    mov  [rdi+100], r11d         ; l1CacheKB (data cache wins)
    jmp  cache_advance
cache_store_l1i:
    ; Only fill L1 from the instruction cache when no data cache was seen.
    cmp  dword ptr [rdi+100], 0
    jne  cache_advance
    mov  [rdi+100], r11d
    jmp  cache_advance
cache_store_l2:
    mov  [rdi+104], r11d         ; l2CacheKB
    jmp  cache_advance
cache_store_l3:
    mov  [rdi+108], r11d         ; l3CacheKB

cache_advance:
    inc  esi
    cmp  esi, 10                 ; never more than 10 cache levels
    jb   cache_next

cache_leaf_done:
    cmp  dword ptr [rdi+100], 0  ; L1 already known: nothing more to try
    jne  identify_caches_done
    cmp  r8d, 4
    je   cache_try_amd           ; leaf 4 unsupported -> try 0x8000001D
    cmp  r8d, 8000001Dh
    je   cache_legacy            ; 0x8000001D unsupported -> legacy leaves
    jmp  identify_caches_done

cache_legacy:
    cmp  r10d, 80000005h
    jb   identify_caches_done
    mov  eax, 80000005h
    xor  ecx, ecx
    cpuid
    mov  eax, ecx
    shr  eax, 24                 ; L1d size in KB
    mov  [rdi+100], eax
    cmp  r10d, 80000006h
    jb   identify_caches_done
    mov  eax, 80000006h
    xor  ecx, ecx
    cpuid
    mov  eax, ecx
    and  eax, 0FFFFh             ; L2 size in KB
    mov  [rdi+104], eax
    mov  eax, edx
    shr  eax, 18                 ; L3 size in 512KB units
    mov  ecx, 512
    mul  ecx
    mov  [rdi+108], eax

identify_caches_done:

    ; Invariant TSC: CPUID 80000007h EDX[8].
    cmp  r10d, 80000007h
    jb   identify_no_invariant
    mov  eax, 80000007h
    xor  ecx, ecx
    cpuid
    xor  eax, eax
    bt   edx, 8
    setc al
    mov  [rdi+124], eax          ; invariantTscSupported
identify_no_invariant:

    ; Virtualization: AMD SVM (80000001h ECX[2], vendor 2) takes
    ; priority; Intel VMX (leaf 1 ECX[5], vendor 1) is the fallback.
    xor  eax, eax                 ; supported = 0
    xor  edx, edx                 ; vendor = 0
    cmp  r10d, 80000001h
    jb   identify_virt_leaf1
    mov  eax, 80000001h
    xor  ecx, ecx
    cpuid
    bt   ecx, 2                   ; SVM
    jc   identify_virt_svm

identify_virt_leaf1:
    mov  eax, [rdi+88]            ; leaf 1 ECX
    bt   eax, 5                   ; VMX
    jnc  identify_virt_done
    mov  dword ptr [rdi+140], 1   ; virtualizationSupported
    mov  dword ptr [rdi+128], 1   ; virtualizationVendor = Intel
    jmp  identify_virt_done

identify_virt_svm:
    mov  dword ptr [rdi+140], 1   ; virtualizationSupported
    mov  dword ptr [rdi+128], 2   ; virtualizationVendor = AMD

identify_virt_done:

    ; Brand string only when all three brand leaves exist.
    cmp  r10d, 80000004h
    jb   identify_features

    xor  ecx, ecx
    mov  eax, 80000002h
    cpuid
    mov  [rdi+13], eax
    mov  [rdi+17], ebx
    mov  [rdi+21], ecx
    mov  [rdi+25], edx

    xor  ecx, ecx
    mov  eax, 80000003h
    cpuid
    mov  [rdi+29], eax
    mov  [rdi+33], ebx
    mov  [rdi+37], ecx
    mov  [rdi+41], edx

    xor  ecx, ecx
    mov  eax, 80000004h
    cpuid
    mov  [rdi+45], eax
    mov  [rdi+49], ebx
    mov  [rdi+53], ecx
    mov  [rdi+57], edx
    mov  byte ptr [rdi+61], 0

identify_features:
    ; ---------------------------------------------------------------
    ; Instruction-set capability flags.
    ; AVX/AVX2/AVX512 additionally require OS support: OSXSAVE enables
    ; XGETBV, and XCR0 must expose the matching register state
    ; (bits 1:2 for XMM/YMM, bits 5:7 for opmask/ZMM hi256/hi16).
    ; AES and SHA need no OS state and depend only on CPUID bits.
    ; ---------------------------------------------------------------
    mov  esi, [rdi+88]            ; leaf 1 ECX

    xor  r11d, r11d               ; xcr0
    bt   esi, 27                  ; OSXSAVE
    jnc  feature_no_xcr0
    xor  ecx, ecx
    xgetbv
    mov  r11d, eax
feature_no_xcr0:

    xor  eax, eax                 ; AES, leaf 1 ECX[25]
    bt   esi, 25
    setc al
    mov  [rdi+156], eax           ; aesSupported

    mov  edx, r11d
    and  edx, 6                   ; XMM + YMM state enabled?
    cmp  edx, 6
    sete dl
    xor  eax, eax                 ; AVX, leaf 1 ECX[28]
    bt   esi, 28
    setc al
    and  eax, edx
    mov  [rdi+144], eax           ; avxSupported

    mov  esi, [rdi+92]            ; leaf 7 EBX (0 when leaf 7 is absent)
    xor  eax, eax                 ; AVX2, leaf 7 EBX[5]
    bt   esi, 5
    setc al
    and  eax, edx
    mov  [rdi+148], eax           ; avx2Supported

    mov  edx, r11d
    and  edx, 0E0h                ; opmask + ZMM hi256 + hi16 state
    cmp  edx, 0E0h
    sete dl
    xor  eax, eax                 ; AVX512F, leaf 7 EBX[16]
    bt   esi, 16
    setc al
    and  eax, edx
    mov  [rdi+152], eax           ; avx512Supported

    xor  eax, eax                 ; SHA, leaf 7 EBX[29]
    bt   esi, 29
    setc al
    mov  [rdi+160], eax           ; shaSupported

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
    ; Dedicated shadow space for the calls below. The saved registers must
    ; not sit in it: Sleep may spill arguments into its home area and would
    ; corrupt rbx/rsi/rdi (non-volatile for our caller).
    sub  rsp, 32

    mov  esi, ecx
    call cpu_read_tsc
    mov  rdi, rax

    mov  ecx, esi
    call Sleep

    call cpu_read_tsc
    sub  rax, rdi

    add  rsp, 32
    pop  rdi
    pop  rsi
    pop  rbx
    ret
cpu_read_tsc_delta ENDP

; XCR0: OS-enabled extended register state. Returns 0 when OSXSAVE is
; absent so callers can treat "no bits" as "nothing queryable" without
; risking a #UD.
cpu_read_xcr0 PROC
    push rbx

    mov  eax, 1
    xor  ecx, ecx
    cpuid
    bt   ecx, 27                  ; OSXSAVE
    jnc  xcr0_unavailable

    xor  ecx, ecx
    xgetbv
    shl  rdx, 32
    or   rax, rdx
    pop  rbx
    ret

xcr0_unavailable:
    xor  eax, eax
    xor  edx, edx
    pop  rbx
    ret
cpu_read_xcr0 ENDP

; Invariant TSC: CPUID 80000007h EDX[8]. True means the counter runs
; at a fixed rate across P-states, C-states and virtualisation.
cpu_supports_invariant_tsc PROC
    push rbx

    mov  eax, 80000000h
    xor  ecx, ecx
    cpuid
    cmp  eax, 80000007h
    jb   invtsc_unavailable

    mov  eax, 80000007h
    xor  ecx, ecx
    cpuid
    bt   edx, 8
    setc al
    movzx eax, al
    pop  rbx
    ret

invtsc_unavailable:
    xor  eax, eax
    pop  rbx
    ret
cpu_supports_invariant_tsc ENDP

; CPUID leaf 1 ECX[31]: a hypervisor is present. Reported honestly so
; telemetry can qualify readings taken inside a virtual machine.
cpu_hypervisor_present PROC
    push rbx

    mov  eax, 1
    xor  ecx, ecx
    cpuid
    bt   ecx, 31
    setc al
    movzx eax, al
    pop  rbx
    ret
cpu_hypervisor_present ENDP

END
