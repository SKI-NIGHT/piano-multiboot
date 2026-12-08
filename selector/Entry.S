/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Unified Entry-Table Bare-metal MultiBoot v2 Pre-UEFI Entry for Xiaomi Pad 8 Pro (piano)
 * Dispatches uniformly on PIANO_BOOT_ENTRY.Kind (ANDROID / UEFI_SUNUEFI / UEFI_RAW / AUXOS). */
.section .text.entry,"ax",%progbits
.global _start
.type _start,%function
_start:
  mov x22, x0
  mov x23, x1
  mov x24, x2
  mov x25, x3
  mov x26, sp
  mrs x27, daif
  msr daifset, #15
  mrs x9, CurrentEL
  cmp x9, #4
  b.eq .Lel_ok
  cmp x9, #8
  b.ne .Lstop
.Lel_ok:
  adr x19, _start
  adr x20, multiboot_metadata
  ldr x9, [x20, #24]              /* SelectorOffset */
  mov x10, #0x08000000
  cmp x9, x10
  b.hs .Lstop
  cmp x19, x9
  b.lo .Lstop
  sub x19, x19, x9                /* x19 = ImageBase */
  adr x9, __stack_end
  mov sp, x9
  mrs x9, CurrentEL
  cmp x9, #4
  b.ne .Ltrace_entered_done
  mov w0, #1
  mov x1, x19
  mov x2, x22
  bl PianoBootSelectTrace
.Ltrace_entered_done:
  mov x0, x20
  mov x1, x22
  mov x2, x19
  adr x3, __image_end
  adr x9, _start
  sub x3, x3, x9
  bl PianoBootSelectEntry
  tbnz w0, #31, .Lstop            /* negative = invalid metadata */
  uxtw x8, w0
  add x21, x20, #256              /* &Meta->Entries[0] */
  add x21, x21, x8, lsl #7        /* x21 = &Meta->Entries[ChosenIdx] (128B each) */
  ldr w8, [x21, #4]               /* Entry->Kind */
  cmp w8, #2
  b.eq .Luefi_sunuefi
  cmp w8, #3
  b.eq .Luefi_raw
  cmp w8, #4
  b.eq .Lauxos
.Landroid:
  mrs x9, CurrentEL
  cmp x9, #4
  b.ne .Ltrace_stock_done
  mov w0, #6
  mov x1, x19
  mov x2, x22
  bl PianoBootSelectTrace
.Ltrace_stock_done:
  ldr w8, [x20, #44]              /* OriginalCode1 */
  sbfx x8, x8, #0, #26
  add x4, x19, #4
  add x4, x4, x8, lsl #2
  mov x3, x25
  b .Lrestore
.Luefi_raw:
  /* Generic BootShim + UEFI FD (+ optional DTB): UniXNU macOS, EDK2 WoA, UEFI Shell, etc.
   * If Entry->Flags & PIANO_EF_ZERO_X0 (bit 2), pass x0 = 0 (UniXNU skips Android ramdisk),
   * otherwise pass x0 = x22 (ABL FDT). */
  ldr x8, [x21, #56]              /* Entry->Param0 = EntryOff */
  add x4, x19, x8
  ldr w9, [x21, #8]               /* Entry->Flags */
  mov x0, x22
  tst w9, #4
  csel x0, xzr, x0, ne
  mov sp, x26
  mov x1, x23
  mov x2, x24
  mov x3, x25
  msr daif, x27
  isb
  br x4
.Lauxos:
  /* AuxiliaryOS (Windows 11): pass chosen PIANO_BOOT_ENTRY* in x0 */
  mov x0, x21
  mov x1, x22
  mov x2, x19
  adr x3, _start
  adr x4, __image_end
  sub x4, x4, x3
  bl PianoAuxPrepare
  cbz x0, .Lstop
  mov x1, x26
  mov x2, x27
  movz x4, #0x0000
  movk x4, #0xC320, lsl #16
  br x4
.Luefi_sunuefi:
  /* SunUEFI BootShim + PianoUEFI.fd + SimpleInit APPv1 */
  mrs x9, CurrentEL
  cmp x9, #4
  b.ne .Ltrace_uefi_done
  mov w0, #5
  mov x1, x19
  mov x2, x22
  bl PianoBootSelectTrace
.Ltrace_uefi_done:
  mov x0, x22
  bl PianoEarlyDrawSplash
  movz x28, #0xf100
  movk x28, #0xa7ff, lsl #16      /* 0xA7FFF100 = SUNUEFI-EMBEDv1 handoff record */
  adr x10, .Lrecord_magic
  ldp x8, x9, [x10]
  stp x8, x9, [x28]
  mov w8, #2
  mov w9, #64
  stp w8, w9, [x28, #16]
  ldr x8, [x21, #80]              /* Entry->Param3 = AppOff */
  add x8, x19, x8
  ldr x9, [x21, #88]              /* Entry->Param4 = AppBytes */
  stp x8, x9, [x28, #24]
  ldr x9, [x20, #56]              /* Meta->ContainerBytes */
  stp x19, x9, [x28, #40]
  mov x8, #1                      /* Action = 1 (SunUEFI SimpleInit Linux menu) */
  str x8, [x28, #56]
  mov x0, x28
  mov x1, #64
  bl PianoBootSelectCleanPoC
  ldr x4, [x21, #56]              /* Entry->Param0 = BootShimOff */
  add x4, x19, x4
  mov x3, x28
.Lrestore:
  mov sp, x26
  mov x0, x22
  mov x1, x23
  mov x2, x24
  msr daif, x27
  isb
  br x4
.Lstop:
  wfe
  b .Lstop
.size _start, .-_start

/* Placed inside first 4 KiB immediately after .text.entry so Android tools always find it fast. */
.section .text.meta,"a",%progbits
.global multiboot_metadata
.type multiboot_metadata,%object
.balign 16
multiboot_metadata:
  .zero 1024
.size multiboot_metadata, 1024
.balign 16
.Lrecord_magic:
  .ascii "SUNUEFI-EMBEDv1\0"

.section .text,"ax",%progbits

.global PianoBootSelectCleanPoC
.type PianoBootSelectCleanPoC,%function
PianoBootSelectCleanPoC:
  mrs x9, ctr_el0
  ubfx x10, x9, #16, #4
  mov x11, #4
  lsl x11, x11, x10
  sub x10, x11, #1
  bic x10, x0, x10
  add x12, x0, x1
1:
  dc cvac, x10
  add x10, x10, x11
  cmp x10, x12
  b.lo 1b
  dsb sy
  ret
.size PianoBootSelectCleanPoC, .-PianoBootSelectCleanPoC

.global PianoBootSelectCleanInvalPoC
.type PianoBootSelectCleanInvalPoC,%function
PianoBootSelectCleanInvalPoC:
  mrs x9, ctr_el0
  ubfx x10, x9, #16, #4
  mov x11, #4
  lsl x11, x11, x10
  sub x10, x11, #1
  bic x10, x0, x10
  add x12, x0, x1
1:
  dc civac, x10
  add x10, x10, x11
  cmp x10, x12
  b.lo 1b
  dsb sy
  ret
.size PianoBootSelectCleanInvalPoC, .-PianoBootSelectCleanInvalPoC

.global PianoEarlyMmuDisable
.type PianoEarlyMmuDisable,%function
PianoEarlyMmuDisable:
  ldr x9,  [x0, #0]
  ldr x10, [x0, #8]
  ldr x11, [x0, #16]
  ldr x12, [x0, #24]
  ldr x15, [x0, #32]
  cbz x15, .Lmmdis_done

  mrs x13, ctr_el0
  ubfx x14, x13, #16, #4
  mov x13, #4
  lsl x13, x13, x14
  sub x14, x13, #1

  cbz x2, .Lmmdis_b
  bic x15, x1, x14
  add x16, x1, x2
1:
  dc civac, x15
  add x15, x15, x13
  cmp x15, x16
  b.lo 1b

.Lmmdis_b:
  cbz x4, .Lmmdis_off
  bic x15, x3, x14
  add x16, x3, x4
2:
  dc civac, x15
  add x15, x15, x13
  cmp x15, x16
  b.lo 2b

.Lmmdis_off:
  dsb sy
  msr sctlr_el1, x9
  isb
  msr tcr_el1, x10
  msr mair_el1, x11
  msr ttbr0_el1, x12

  mrs x0, clidr_el1
  and x3, x0, #0x07000000
  lsr x3, x3, #23
  cbz x3, .Lcisw_done
  mrs x17, id_aa64mmfr2_el1
  ubfx x17, x17, #20, #4
  mov x10, #0
.Lcisw_level:
  add x2, x10, x10, lsr #1
  lsr x1, x0, x2
  and x1, x1, #7
  cmp x1, #2
  b.lt .Lcisw_next_level
  msr csselr_el1, x10
  isb
  mrs x1, ccsidr_el1
  and x2, x1, #7
  add x2, x2, #4
  cbnz x17, .Lcisw_ccidx1
  ubfx x4, x1, #3, #10
  ubfx x7, x1, #13, #15
  b .Lcisw_geom_ok
.Lcisw_ccidx1:
  ubfx x4, x1, #3, #21
  ubfx x7, x1, #32, #24
.Lcisw_geom_ok:
  clz w5, w4
.Lcisw_way:
  mov x6, x7
.Lcisw_set:
  lsl x11, x4, x5
  orr x11, x10, x11
  lsl x12, x6, x2
  orr x11, x11, x12
  dc cisw, x11
  subs x6, x6, #1
  b.ge .Lcisw_set
  subs x4, x4, #1
  b.ge .Lcisw_way
.Lcisw_next_level:
  add x10, x10, #2
  cmp x3, x10
  b.gt .Lcisw_level
.Lcisw_done:
  mov x10, #0
  msr csselr_el1, x10
  dsb sy
  tlbi vmalle1
  dsb sy
  ic iallu
  dsb sy
  isb
.Lmmdis_done:
  ret
.size PianoEarlyMmuDisable, .-PianoEarlyMmuDisable

.global PianoEarlyBlitRect64
.type PianoEarlyBlitRect64,%function
PianoEarlyBlitRect64:
  cbz w4, .Lblit_ret
  cbz w5, .Lblit_ret
  uxtw x2, w2
  uxtw x3, w3
  uxtw x4, w4
  uxtw x5, w5
  sub x6, x2, x4
  lsl x6, x6, #2
  sub x7, x3, x4
  lsl x7, x7, #2
.Lblit_row:
  mov x8, x4
.Lblit_16:
  cmp x8, #16
  b.lo .Lblit_4
  ldp x9,  x10, [x1], #16
  ldp x11, x12, [x1], #16
  ldp x13, x14, [x1], #16
  ldp x15, x16, [x1], #16
  stp x9,  x10, [x0], #16
  stp x11, x12, [x0], #16
  stp x13, x14, [x0], #16
  stp x15, x16, [x0], #16
  sub x8, x8, #16
  b .Lblit_16
.Lblit_4:
  cmp x8, #4
  b.lo .Lblit_1
  ldp x9, x10, [x1], #16
  stp x9, x10, [x0], #16
  sub x8, x8, #4
  b .Lblit_4
.Lblit_1:
  cbz x8, .Lblit_next
  ldr w9, [x1], #4
  str w9, [x0], #4
  sub x8, x8, #1
  b .Lblit_1
.Lblit_next:
  add x0, x0, x6
  add x1, x1, x7
  subs x5, x5, #1
  b.ne .Lblit_row
  dsb sy
.Lblit_ret:
  ret
.size PianoEarlyBlitRect64, .-PianoEarlyBlitRect64

.global PianoAuxRelocTrampoline
.type PianoAuxRelocTrampoline,%function
.balign 16
PianoAuxRelocTrampoline:
  mov x19, x0
  mov x26, x1
  mov x27, x2
  mrs x9, ctr_el0
  ubfx x10, x9, #16, #4
  mov x25, #4
  lsl x25, x25, x10
  sub x24, x25, #1

  ldr x0, [x19, #8]
  ldr x1, [x19, #0]
  ldr x2, [x19, #16]
  bl .Ltramp_copy

  ldr x0, [x19, #32]
  ldr x1, [x19, #24]
  ldr x2, [x19, #40]
  bl .Ltramp_copy

  ldr x0, [x19, #56]
  ldr x1, [x19, #48]
  ldr x2, [x19, #64]
  bl .Ltramp_copy

  ldr x0, [x19, #8]
  ldr x1, [x19, #16]
  bl .Ltramp_civac
  ldr x0, [x19, #32]
  ldr x1, [x19, #40]
  bl .Ltramp_civac
  ldr x0, [x19, #56]
  ldr x1, [x19, #64]
  bl .Ltramp_civac

  ldr x28, [x19, #120]
  cbz x28, .Ltramp_load_final
  ldr x0, [x19, #0]
  ldr x1, [x19, #16]
  bl .Ltramp_civac
  ldr x0, [x19, #24]
  mov x1, #0x80000
  bl .Ltramp_civac
  ldr x0, [x19, #48]
  ldr x1, [x19, #64]
  bl .Ltramp_civac
  ldr x0, [x19, #72]
  ldr x1, [x19, #80]
  bl .Ltramp_civac

.Ltramp_load_final:
  ldr x20, [x19, #8]
  ldr x21, [x19, #32]
  ldr x22, [x19, #88]
  ldr x23, [x19, #96]
  ldr x14, [x19, #104]
  ldr x15, [x19, #112]
  cbz x28, .Ltramp_jump

  movz x0, #0x0000
  movk x0, #0xC321, lsl #16
  mov x1, #0x80000
  bl .Ltramp_civac

  dsb sy
  msr sctlr_el1, x22
  isb
  msr tcr_el1, x23
  msr mair_el1, x14
  msr ttbr0_el1, x15
  tlbi vmalle1
  dsb sy

.Ltramp_jump:
  dsb sy
  ic iallu
  dsb sy
  isb
  mov sp, x26
  mov x0, x21
  mov x1, xzr
  mov x2, xzr
  mov x3, xzr
  msr daif, x27
  isb
  br x20

.Ltramp_copy:
  cmp x2, #16
  b.lo 2f
1:
  ldp x9, x10, [x1], #16
  stp x9, x10, [x0], #16
  sub x2, x2, #16
  cmp x2, #16
  b.hs 1b
2:
  cbz x2, 4f
3:
  ldrb w9, [x1], #1
  strb w9, [x0], #1
  sub x2, x2, #1
  cbnz x2, 3b
4:
  ret

.Ltramp_civac:
  cbz x1, 2f
  bic x10, x0, x24
  add x12, x0, x1
1:
  dc civac, x10
  add x10, x10, x25
  cmp x10, x12
  b.lo 1b
2:
  dsb sy
  ret
.global PianoAuxRelocTrampolineEnd
PianoAuxRelocTrampolineEnd:
.size PianoAuxRelocTrampoline, .-PianoAuxRelocTrampoline

.section .note.GNU-stack,"",%progbits
