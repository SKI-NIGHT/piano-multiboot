BOOTSELECT_CC ?= $(shell [ -x /home/ubuntu/piano/llvm-21/bin/clang ] && echo /home/ubuntu/piano/llvm-21/bin/clang || command -v clang)
BOOTSELECT_LD ?= $(shell [ -x /home/ubuntu/piano/llvm-21/bin/ld.lld ] && echo /home/ubuntu/piano/llvm-21/bin/ld.lld || command -v ld.lld)
BOOTSELECT_OBJCOPY ?= $(shell [ -x /home/ubuntu/piano/llvm-21/bin/llvm-objcopy ] && echo /home/ubuntu/piano/llvm-21/bin/llvm-objcopy || command -v llvm-objcopy)
OUT ?= out

MDE_INCLUDE ?= /home/ubuntu/piano/unixnu-research/UniXNU/out/feeds/mu_basecore-8f10084c/MdePkg/Include
LIBFDT_DIR ?= /home/ubuntu/piano/unixnu-research/UniXNU/out/feeds/mu_basecore-8f10084c/MdePkg/Library/BaseFdtLib/libfdt/libfdt

EXTRA_INC := $(if $(wildcard $(MDE_INCLUDE)),-I$(MDE_INCLUDE) -I$(MDE_INCLUDE)/AArch64,)

COMMON_FLAGS = --target=aarch64-linux-gnu -O2 -std=c11 -ffreestanding -fno-builtin \
        -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables \
        -mgeneral-regs-only -mstrict-align -fshort-wchar -DPIANO_EARLY_SPLASH -DPIANO_EARLY_CHOOSER \
        -I. -I$(LIBFDT_DIR) $(EXTRA_INC)

FLAGS = $(COMMON_FLAGS) -Wall -Wextra -Werror -Wno-misleading-indentation
FDT_FLAGS = $(COMMON_FLAGS) -include ./libfdt_env.h -Wall -Wno-sign-compare -Wno-unused-parameter

OBJECTS = $(addprefix $(OUT)/,Entry.o BootSelect.o BootRequest.o EarlyTrace.o EarlySplash.o EarlyKeys.o EarlyPogo.o EarlyMmio.o AuxLz4.o AuxLoader.o fdt.o fdt_ro.o fdt_rw.o fdt_wip.o)

all: $(OUT)/bootselect_multi.bin

$(OUT):
	mkdir -p "$@"
$(OUT)/BootSelect.o: BootSelect.c BootSelect.h BootRequest.h EarlyKeys.h EarlyTrace.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/BootRequest.o: BootRequest.c BootRequest.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/EarlyTrace.o: EarlyTrace.c EarlyTrace.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/Entry.o: Entry.S | $(OUT)
	$(BOOTSELECT_CC) --target=aarch64-linux-gnu -c "$<" -o "$@"
$(OUT)/EarlySplash.o: EarlySplash.c RefindView.h RefindData.h EarlyKeys.h EarlyPogo.h BootRequest.h BootSelect.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/EarlyKeys.o: EarlyKeys.c EarlyKeys.h BootSelect.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/EarlyPogo.o: EarlyPogo.c EarlyPogo.h EarlyKeys.h BootSelect.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/EarlyMmio.o: EarlyMmio.S | $(OUT)
	$(BOOTSELECT_CC) --target=aarch64-linux-gnu -c "$<" -o "$@"
$(OUT)/AuxLz4.o: AuxLz4.c BootSelect.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/AuxLoader.o: AuxLoader.c BootSelect.h libfdt_env.h | $(OUT)
	$(BOOTSELECT_CC) $(FLAGS) -c "$<" -o "$@"
$(OUT)/fdt.o: $(LIBFDT_DIR)/fdt.c libfdt_env.h | $(OUT)
	$(BOOTSELECT_CC) $(FDT_FLAGS) -c "$<" -o "$@"
$(OUT)/fdt_ro.o: $(LIBFDT_DIR)/fdt_ro.c libfdt_env.h | $(OUT)
	$(BOOTSELECT_CC) $(FDT_FLAGS) -c "$<" -o "$@"
$(OUT)/fdt_rw.o: $(LIBFDT_DIR)/fdt_rw.c libfdt_env.h | $(OUT)
	$(BOOTSELECT_CC) $(FDT_FLAGS) -c "$<" -o "$@"
$(OUT)/fdt_wip.o: $(LIBFDT_DIR)/fdt_wip.c libfdt_env.h | $(OUT)
	$(BOOTSELECT_CC) $(FDT_FLAGS) -c "$<" -o "$@"
$(OUT)/bootselect_multi.elf: $(OBJECTS) BootSelect.ld
	$(BOOTSELECT_LD) -T BootSelect.ld $(OBJECTS) -o "$@"
$(OUT)/bootselect_multi.bin: $(OUT)/bootselect_multi.elf
	$(BOOTSELECT_OBJCOPY) -O binary "$<" "$@"
.PHONY: all
