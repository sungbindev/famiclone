; Floppy Emu 固件补丁：新增镜像类型 26（金字塔 PEC-9588 40 磁道 14 扇区 .dsk）
; 目标固件 femu.bin（250225A），AVR ATmega1284，flash 字节地址 = 文件偏移。
; 本文件只含蹦床，放在空闲 flash 0x12F00 起；原函数补丁点用 jmp 跳入。
;
; 设计：类型 26 完全镜像现有类型 17（160K DOS 3.3 顺序 .dsk）的扇区式读写流水线，
; 只把几何常量改成金字塔参数（每道 14 扇区、7 个 512 字节块、14 项交错表）。
; 扇区式路径不经过 NIB 的逐半字节捕获中断（0x4CB0），绕开原固件该处的实时时序缺陷。
; 顶层模式 9 复用为「金字塔 DSK」，菜单基建沿用；其余模式与镜像类型行为完全不变。
; 不再支持金字塔 .nib（旧模式 9 的 NIB 识别与写宽限补丁已移除）。

    .text
    .global patch_start

; 金字塔交错表（物理扇区 → 文件扇区号，14 项）放高 flash 0x13B00，
; 由 build.mjs 写入；蹦床用 elpm + RAMPZ=1 读取（低 16 位 0x3B00）。
    .equ PYR_ILV,    0x13B00
    .equ PYR_ILV_LO, 0x3B00

patch_start:

; ---- T_disp：模式名显示分发（补丁点 0x283A，原 cpi r24,4 ; brne 0x2840）----
; 模式 4 或 9 → 0x2C20（显示 "Apple II 5.25 Floppy"）；其余 → 0x2840 继续原分发。
T_disp:
    cpi   r24, 4
    breq  T_disp4
    cpi   r24, 9
    breq  T_disp4
    jmp   0x2840
T_disp4:
    jmp   0x2C20

; ---- T_emu：emumode.txt 数字范围（补丁点 0x3342，原 cpi r24,8 ; brcs 0x3352）----
T_emu:
    cpi   r24, 9
    breq  T_emu_acc
    cpi   r24, 8
    brcs  T_emu_acc
    jmp   0x3346
T_emu_acc:
    jmp   0x3352

; ---- T_compat：模式兼容检查（补丁点 0x5C34，原 cpi r24,7 ; breq 0x5C5C）----
; 模式 9 → 仅类型 26 合法；模式 7 → 0x5C5C；其余 → 0x5C38。
T_compat:
    cpi   r24, 9
    breq  T_compat9
    cpi   r24, 7
    breq  T_compat7
    jmp   0x5C38
T_compat9:
    lds   r24, 0x38B6
    cpi   r24, 26
    breq  T_compat_ok
    jmp   0x5C58            ; 返回 0（不合法）
T_compat_ok:
    jmp   0x5C4A            ; 返回 1
T_compat7:
    jmp   0x5C5C

; ---- T_init：磁盘初始化 5.25 标志（补丁点 0x6414，原 cpi r25,7 ; breq 0x641A）----
T_init:
    cpi   r25, 7
    breq  T_init_set
    cpi   r25, 9
    breq  T_init_set
    jmp   0x6418
T_init_set:
    jmp   0x641A

; ---- T_ident：143360 字节镜像识别（补丁点 0xC9D8，原 eor r31,r31 ; movw r26,r28）----
; 模式 9 → 类型 26（金字塔 DSK）；其余模式 → 原 140K 判定（15/16）。
T_ident:
    lds   r18, 0x33FE
    cpi   r18, 9
    breq  T_ident26
    eor   r31, r31
    movw  r26, r28
    jmp   0xC9DC
T_ident26:
    ldi   r17, 26
    jmp   0xC976            ; 返回类型号

; ---- T_wdisp：写中断扇区分发（补丁点 0x5038，原 cpi r18,0x14 ; brne）----
; 类型 26 或 20 → 0x5222（DOS 顺序扇区写）；其余 → 0x503E 继续原分发。
T_wdisp:
    cpi   r18, 26
    breq  T_wdisp_dsk
    cpi   r18, 20
    breq  T_wdisp_dsk
    jmp   0x503E
T_wdisp_dsk:
    jmp   0x5222

; ---- T_rdisp：主循环扇区服务分发（补丁点 0x86DC，原 cpi r24,0x14 ; brne）----
; 类型 26 或 20 → 0x8818（DOS 顺序）；其余 → 0x86E2 继续原分发。
T_rdisp:
    cpi   r24, 26
    breq  T_rdisp_dsk
    cpi   r24, 20
    breq  T_rdisp_dsk
    jmp   0x86E2
T_rdisp_dsk:
    jmp   0x8818

; ---- T_ilvW：写中断交错表选择（补丁点 0x5222，原 lds r30,0x380A 4 字节）----
; 物理扇区号在 0x380A。类型 26 查金字塔表（高 flash），其余查 DOS 表 0x19C7。
; 结果 r24 = 文件扇区号，跳 0x5052（>>1 得块号、&1 得半区）。中断里保存恢复 RAMPZ。
T_ilvW:
    lds   r30, 0x380A
    ldi   r31, 0
    lds   r18, 0x38B6
    cpi   r18, 26
    breq  T_ilvW_pyr
    subi  r30, 0x39         ; +0x19C7
    sbci  r31, 0xE6
    lpm   r24, Z
    jmp   0x5052
T_ilvW_pyr:
    subi  r30, lo8(0x10000 - PYR_ILV)   ; +0x13B00（低 16 位 0x3B00）
    sbci  r31, hi8(0x10000 - PYR_ILV)
    push  r18
    in    r18, 0x3B         ; 存 RAMPZ
    push  r18
    ldi   r18, 1
    out   0x3B, r18         ; RAMPZ=1
    elpm  r24, Z
    pop   r18
    out   0x3B, r18         ; 还原 RAMPZ
    pop   r18
    jmp   0x5052

; ---- T_ilvR：读合成/提交交错表选择（补丁点 0x8818，原 lds r30,0x380A 4 字节）----
; 结果 r30 = 文件扇区号，跳 0x8824（mov r13,r30 ; lsr ; andi 1）。
T_ilvR:
    lds   r30, 0x380A
    ldi   r31, 0
    lds   r18, 0x38B6
    cpi   r18, 26
    breq  T_ilvR_pyr
    subi  r30, 0x39
    sbci  r31, 0xE6
    lpm   r30, Z
    jmp   0x8824
T_ilvR_pyr:
    subi  r30, lo8(0x10000 - PYR_ILV)
    sbci  r31, hi8(0x10000 - PYR_ILV)
    push  r18
    in    r18, 0x3B
    push  r18
    ldi   r18, 1
    out   0x3B, r18
    elpm  r30, Z
    pop   r18
    out   0x3B, r18
    pop   r18
    jmp   0x8824

; ---- T_next：下一物理扇区号（补丁点 0x6530，原 cpi r22,0x0F ; breq 0x653A）----
; r22 = 当前扇区。类型 26 每道 14 扇区（cur==13 回 0），其余 16 扇区（cur==15 回 0）。
T_next:
    lds   r18, 0x38B6
    cpi   r18, 26
    breq  T_next_pyr
    cpi   r22, 15
    breq  T_next_zero
    jmp   0x6534            ; 返回 cur+1
T_next_pyr:
    cpi   r22, 13
    breq  T_next_zero
    jmp   0x6534
T_next_zero:
    jmp   0x653A            ; 返回 0

; ---- T_sinit：本圈待读扇区计数初值（补丁点 0x6DE8，原 ldi r24,0x0F ; sts 0x3409,r24）----
; 6 字节补丁（jmp 4 + nop 2）。类型 26 → 13，其余 → 15。
T_sinit:
    lds   r18, 0x38B6
    cpi   r18, 26
    breq  T_sinit_pyr
    ldi   r24, 15
    sts   0x3409, r24
    jmp   0x6DEE
T_sinit_pyr:
    ldi   r24, 13
    sts   0x3409, r24
    jmp   0x6DEE

; ---- T_mul8：磁道切换读载的 track×块数（补丁点 0x85F8，原 ldi r16,8 ; mul r24,r16）----
; r24 = 磁道号。类型 26 每道 7 块，其余 8 块。结果在 r0:r1，跳 0x85FC（movw r24,r0）。
T_mul8:
    lds   r18, 0x38B6
    cpi   r18, 26
    breq  T_mul8_pyr
    ldi   r16, 8
    mul   r24, r16
    jmp   0x85FC
T_mul8_pyr:
    ldi   r16, 7
    mul   r24, r16
    jmp   0x85FC

; ---- T_x8a：提交扫描的 track×8（补丁点 0x6C78，原 3 组 add/adc 移位×8 的前 6 字节）----
; 入口 r24:r25 = 磁道号（0x6C76 movw r24,r16）。类型 26 → ×7，其余 ×8。跳 0x6C84。
; 补丁只覆盖前 6 字节（jmp 4 + nop 2），其后 6 字节原移位指令被跳过、保持原样。
T_x8a:
    lds   r18, 0x38B6
    cpi   r18, 26
    breq  T_x8a_pyr
    add   r24, r24
    adc   r25, r25
    add   r24, r24
    adc   r25, r25
    add   r24, r24
    adc   r25, r25
    jmp   0x6C84
T_x8a_pyr:
    movw  r18, r24          ; 存磁道号
    add   r24, r24          ; ×8
    adc   r25, r25
    add   r24, r24
    adc   r25, r25
    add   r24, r24
    adc   r25, r25
    sub   r24, r18          ; −磁道号 → ×7
    sbc   r25, r19
    jmp   0x6C84

; ---- T_x8b：提交写回的 track×8（补丁点 0x6ED6，原 3 组 add/adc 的前 6 字节）----
; 入口 r16:r17 = 磁道号。类型 26 → ×7，其余 ×8。跳 0x6EE2。
T_x8b:
    lds   r18, 0x38B6
    cpi   r18, 26
    breq  T_x8b_pyr
    add   r16, r16
    adc   r17, r17
    add   r16, r16
    adc   r17, r17
    add   r16, r16
    adc   r17, r17
    jmp   0x6EE2
T_x8b_pyr:
    movw  r18, r16
    add   r16, r16
    adc   r17, r17
    add   r16, r16
    adc   r17, r17
    add   r16, r16
    adc   r17, r17
    sub   r16, r18
    sbc   r17, r19
    jmp   0x6EE2

; ---- T_clampA：主循环读头限幅的类型分发（补丁点 0x8C78，原 subi r18,0x11 ; cpi r18,2）----
; r18 = 类型号。17/18/26 → 0x937E（160/159 即 40 道限幅）；其余 → 0x8C80（写 139）。
T_clampA:
    cpi   r18, 26
    breq  T_clampA_160
    subi  r18, 0x11
    cpi   r18, 0x02
    brcs  T_clampA_160      ; 17/18
    jmp   0x8C80
T_clampA_160:
    jmp   0x937E

; ---- T_clampB：定时器中断读头限幅的类型分发（补丁点 0x47D8，原 subi r19,0x11 ; cpi r19,2）----
; r19 = 类型号。17/18/26 → 0x4820（40 道限幅）；其余 → 0x47DE（写 139）。
T_clampB:
    cpi   r19, 26
    breq  T_clampB_160
    subi  r19, 0x11
    cpi   r19, 0x02
    brcs  T_clampB_160
    jmp   0x47DE
T_clampB_160:
    jmp   0x4820

; ================= 菜单扩第 7 项（模式 9 = 金字塔 DSK）=================
; 第 7 项名称与字库放高 flash（RAMPZ=1），用克隆的远地址绘制器显示。
; 名称 "9 Pyramid DSK" 在 0x13400，绘制用 +1 处 0x13401（低 16 位 0x3401）。
; 克隆绘制器在 0x13900（由 build.mjs 从 0xE902 变换生成）。
; 菜单项数计数器从 RAM 0x3D9 迁到 0x3B06（0x3D9 让给第 7 项的数组槽）。
; 槽位新基址：槽(行) = 0x3D2+行（行 1–7 → 0x3D3–0x3D9）。原循环存行 1、2（0x3114）与
; PREV（0x31C8）/NEXT（0x31FC）读槽的 subi 立即数在 build.mjs 里同步改基址。
    .equ ITEM7_NAME, 0x3401
    .equ CLONE,      0x13900
    .equ COUNT_RAM,  0x3B06

; ---- T_menu：菜单构建循环（补丁点 0x3142，原 cp/cpc/brne）----
; 把模式 9 插到菜单第 3 位：原循环绘前 2 项（行 1、2）后 r29==3，插入模式 9（行 3），
; 再把表项 2..5 绘于行 4..7，共 7 项。循环变量只用绘制函数保留的寄存器。
T_menu:
    cpi   r29, 3
    brne  T_menu_norm
    rjmp  T_menu_ins
T_menu_norm:
    cp    r14, r16
    cpc   r15, r17
    brne  T_menu_back
    jmp   0x3148
T_menu_back:
    jmp   0x30FA
T_menu_ins:
    ldi   r28, 9
    sts   0x3D5, r28        ; array[3] = 9
    ldi   r22, 3
    ldi   r24, 0
    call  0xE4C2            ; 光标行 3 列 0
    ldi   r22, 1
    lds   r24, 0x33FE
    cpi   r24, 9
    breq  T_menu_sel9
    ldi   r22, 0
T_menu_sel9:
    ldi   r24, lo8(ITEM7_NAME)
    ldi   r25, hi8(ITEM7_NAME)
    call  draw_far
    lds   r24, 0x33FE
    cpi   r24, 9
    brne  T_menu_shift
    ldi   r24, 3
    sts   0x3D2, r24        ; 当前模式 9 → 选中下标 3
T_menu_shift:
    ldi   r29, 4            ; 行 4
T_menu_sl:
    movw  r30, r16
    lpm   r28, Z            ; 表项首字符 = 模式号 ASCII
    subi  r28, 0x30
    cpi   r28, 7
    breq  T_menu_g7
    cpi   r28, 8
    breq  T_menu_g8
T_menu_draw:
    mov   r30, r29
    ldi   r31, 0
    subi  r30, 0x2E         ; Z = 0x3D2 + 行
    sbci  r31, 0xFC
    st    Z, r28            ; array[行] = 模式号
    mov   r22, r29
    ldi   r24, 0
    call  0xE4C2
    ldi   r22, 1
    lds   r24, 0x33FE
    cp    r24, r28
    breq  T_menu_shsel
    ldi   r22, 0
T_menu_shsel:
    movw  r24, r16
    adiw  r24, 1
    call  0xE902            ; 原绘制器（低 flash）
    lds   r24, 0x33FE
    cp    r24, r28
    brne  T_menu_rowinc
    sts   0x3D2, r29
T_menu_rowinc:
    subi  r29, 0xFF         ; 行++
T_menu_shnext:
    subi  r16, 0xE9         ; 表指针 +23
    sbci  r17, 0xFF
    cp    r16, r14
    cpc   r17, r15
    brne  T_menu_sl
    subi  r29, 0x01
    sts   COUNT_RAM, r29
    jmp   0x314E
T_menu_g7:
    lds   r24, 0x3413
    and   r24, r24
    brne  T_menu_draw
    rjmp  T_menu_shnext
T_menu_g8:
    lds   r24, 0x3413
    cpi   r24, 2
    brcc  T_menu_draw
    rjmp  T_menu_shnext

; ---- T_lookup：选模式后状态栏名称查找循环尾（补丁点 0x32B4）----
T_lookup:
    subi  r18, 0xFF
    sbci  r19, 0xFF
    adiw  r30, 0x17
    cpi   r18, 6
    cpc   r19, r1
    brne  T_lookup_cont
    lds   r24, 0x33FE
    cpi   r24, 9
    brne  T_lookup_miss
    ldi   r22, 0
    ldi   r24, lo8(ITEM7_NAME)
    ldi   r25, hi8(ITEM7_NAME)
    call  draw_far
    jmp   0x32C0
T_lookup_cont:
    jmp   0x32A6
T_lookup_miss:
    jmp   0x32C0

; ---- draw_far：远地址字符串绘制包装 ----
; 入参 r24:r25 = 高 flash 地址低 16 位（RAMPZ=1 区），r22 = 选中标志。
draw_far:
    push  r16
    in    r16, 0x3B
    push  r16
    ldi   r16, 1
    out   0x3B, r16
    call  CLONE
    pop   r16
    out   0x3B, r16
    pop   r16
    ret

patch_end: