.PHONY: all run debug clean clean-all

CC = gcc
LD = gcc
AS = nasm

CFLAGS = -m64 -ffreestanding -pedantic -msse2 -mmmx -msse -fno-pie -fno-pic -no-pie -fno-stack-protector -fno-omit-frame-pointer -fno-optimize-sibling-calls -Wall -Wextra -fmacro-prefix-map=src/os/= -c
LDFLAGS = -m64 -ffreestanding -fno-pie -fno-pic -no-pie -nostdlib -fno-stack-protector -fno-optimize-sibling-calls -fno-omit-frame-pointer -Wl,--oformat=binary -T link.ld
ASFLAGS = -f elf64

# ---- sources ----
SRC_C   := $(shell find src/os/kernel -name "*.c")
SRC_ASM := $(shell find src/os/kernel -name "*.asm")

# ---- objects ----
OBJ_C   := $(patsubst src/%.c, build/%.o, $(SRC_C))
OBJ_ASM := $(patsubst src/%.asm, build/%.o, $(SRC_ASM))
OBJS    := $(OBJ_C) $(OBJ_ASM)

# ---- fs ----
ROOTFS_FILES := $(shell find rootfs -type f)

# ---- main target ----
all: build/kernel.bin build/os.img
	@mkdir -p tmp

# ---- compile C ----
build/%.o: src/%.c
	@mkdir -p $(dir $@)
	@echo "CC $<"
	@$(CC) $(CFLAGS) $< -o $@

# ---- compile ASM ----
build/%.o: src/%.asm
	@mkdir -p $(dir $@)
	@echo "AS $<"
	@$(AS) $(ASFLAGS) $< -o $@

# ---- link kernel ----
build/kernel.bin: $(OBJS)
	@echo "LD $(OBJS)"
	@$(LD) $(LDFLAGS) -o $@ $(OBJS)

# ---- bootloader ----
build/bootloader.bin: src/os/bootloader/bootloader.asm build/kernel.bin
	@mkdir -p build
	$(eval KSIZE := $(shell stat -c%s build/kernel.bin))
	$(eval KSECTORS := $(shell echo $$(( ($(KSIZE) + 511) / 512 )) ))
	@echo "AS $< (kernel size=$(KSIZE) bytes, $(KSECTORS) sectors)"
	@$(AS) -DSECTORS=$(KSECTORS) -f bin $< -o $@

build/bootloader_s2.bin: src/os/bootloader/bootloader_s2.asm build/kernel.bin
	@mkdir -p build
	$(eval KSIZE := $(shell stat -c%s build/kernel.bin))
	$(eval KSECTORS := $(shell echo $$(( ($(KSIZE) + 511) / 512 )) ))
	@echo "AS $< (kernel size=$(KSIZE) bytes, $(KSECTORS) sectors)"
	@$(AS) -DSECTORS=$(KSECTORS) -f bin $< -o $@

# ---- fs ----
build/exfat.img: $(ROOTFS_FILES)
	@mkdir -p build
	$(eval KSIZE := $(shell stat -c%s build/kernel.bin))
	$(eval KSECTORS := $(shell echo $$(( ($(KSIZE) + 511) / 512 )) ))
	$(eval PARTITION_START := $(shell echo $$(( 8 + $(KSECTORS) )) ))
	$(eval PARTITION_SECTORS := $(shell echo $$(( 524288 - $(PARTITION_START) )) ))
	@truncate -s $$(( $(PARTITION_SECTORS) * 512 )) $@
	@echo "FS $@"
	@mkfs.exfat -F $@

	@LOOPDEV=$$(udisksctl loop-setup --file $@ | sed -n 's/.* as \(.*\)\./\1/p'); \
	MOUNTPOINT=$$(udisksctl mount -b "$$LOOPDEV" | sed -n 's/.* at \(.*\)/\1/p'); \
	cp -r rootfs/. "$$MOUNTPOINT/"; \
	udisksctl unmount -b "$$LOOPDEV" --no-user-interaction; \
	udisksctl loop-delete -b "$$LOOPDEV" --no-user-interaction

# ---- disk image ----
build/os.img: build/bootloader.bin build/bootloader_s2.bin build/kernel.bin build/exfat.img
	dd if=/dev/zero of=$@ bs=512 count=524288
	dd if=build/bootloader.bin of=$@ conv=notrunc
	dd if=build/bootloader_s2.bin of=$@ bs=512 seek=1 conv=notrunc
	dd if=build/kernel.bin of=$@ bs=512 seek=8 conv=notrunc
	$(eval KSIZE := $(shell stat -c%s build/kernel.bin))
	$(eval KSECTORS := $(shell echo $$(( ($(KSIZE) + 511) / 512 )) ))
	$(eval PARTITION_START := $(shell echo $$(( 8 + $(KSECTORS) )) ))
	$(eval PARTITION_SECTORS := $(shell echo $$(( 524288 - $(PARTITION_START) )) ))
	dd if=build/exfat.img of=$@ bs=512 seek=$(PARTITION_START) conv=notrunc

# ---- run ----
run: all
	qemu-system-x86_64 -drive format=raw,file=build/os.img -m 4G -serial stdio -audiodev alsa,id=snd0 -machine pcspk-audiodev=snd0 -vga qxl -machine q35 -no-reboot

# ---- debug ----
debug: all
	qemu-system-x86_64 -drive format=raw,file=build/os.img -m 4G -serial stdio -audiodev alsa,id=snd0 -machine pcspk-audiodev=snd0 -vga qxl -machine q35 -s -S -d int,cpu_reset -no-reboot -D tmp/qemu.log

# ---- clean ----
clean:
	rm -rf build/os
	rm -rf build/bootloader.bin
	rm -rf build/bootloader_s2.bin
	rm -rf build/kernel.bin
	rm -rf build/os.img

clean-all:
	rm -rf build

# ---- unit tests (host) ----
# Pure-logic kernel code is compiled for the build host (C only, no new
# language) and tested with a tiny built-in harness in tests/. Kernel
# symbols that clash with host libc are renamed. NOTE: these are unit
# tests for pure logic; hardware-facing code (ata/sata/pcie/apic/...)
# is not exercised here.
.PHONY: test
TEST_CC     = gcc
TEST_BUILD  = build/tests
TEST_CFLAGS = -m64 -std=gnu11 -O1 -Wall -Wextra -ffreestanding -fno-builtin -fno-pie -fno-pic -no-pie -fno-stack-protector -I src/os/kernel -I tests

# rename kernel symbols that clash with host libc when compiling kernel TUs for host
KRENAME = -Dmemcpy=k_memcpy -Dmemset=k_memset -Dmemcmp=k_memcmp -Dstrcmp=k_strcmp

K_UTILS_SRC      = src/os/kernel/utils.c
K_ALLOC_SRC      = src/os/kernel/mem_manager/allocator.c
K_BUMP_SRC       = src/os/kernel/mem_manager/bump_allocator.c
K_EXFAT_SRC      = src/os/kernel/drivers/fs/exfat/exfat.c
K_MBR_SRC        = src/os/kernel/drivers/fs/mbr/mbr.c

$(TEST_BUILD)/k_utils.o: $(K_UTILS_SRC)
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $(KRENAME) -c $< -o $@

$(TEST_BUILD)/k_allocator.o: $(K_ALLOC_SRC)
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $(KRENAME) -Dfree=k_free -c $< -o $@

$(TEST_BUILD)/k_bump_allocator.o: $(K_BUMP_SRC)
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $(KRENAME) -Dfree=k_free -c $< -o $@

$(TEST_BUILD)/k_exfat.o: $(K_EXFAT_SRC)
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $(KRENAME) -c $< -o $@

$(TEST_BUILD)/k_mbr.o: $(K_MBR_SRC)
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $(KRENAME) -c $< -o $@

$(TEST_BUILD)/test_utils: tests/test_utils.c $(TEST_BUILD)/k_utils.o
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $^ -o $@

$(TEST_BUILD)/test_allocator: tests/test_allocator.c $(TEST_BUILD)/k_allocator.o
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) -Dfree=k_free $^ -o $@

$(TEST_BUILD)/test_bump_allocator: tests/test_bump_allocator.c $(TEST_BUILD)/k_bump_allocator.o
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $^ -o $@

$(TEST_BUILD)/test_exfat: tests/test_exfat.c $(TEST_BUILD)/k_exfat.o $(TEST_BUILD)/k_utils.o
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $^ -o $@

$(TEST_BUILD)/test_mbr: tests/test_mbr.c $(TEST_BUILD)/k_mbr.o
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $^ -o $@

# memset is isolated in its own binary (see note in tests/test_memset.c);
# it is expected to FAIL until the kernel memset bug is fixed.
$(TEST_BUILD)/test_memset: tests/test_memset.c $(TEST_BUILD)/k_utils.o
	@mkdir -p $(dir $@)
	$(TEST_CC) $(TEST_CFLAGS) $^ -o $@

TEST_BINS = \
	$(TEST_BUILD)/test_utils \
	$(TEST_BUILD)/test_allocator \
	$(TEST_BUILD)/test_bump_allocator \
	$(TEST_BUILD)/test_exfat \
	$(TEST_BUILD)/test_mbr \
	$(TEST_BUILD)/test_memset

test: $(TEST_BINS)
	@set +e; \
	fails=0; total=0; \
	for t in $(TEST_BINS); do \
		total=$$((total + 1)); \
		echo "----------------------------------------"; \
		echo "RUN  $$t"; \
		if $$t; then echo "PASS $$t"; else echo "FAIL $$t"; fails=$$((fails + 1)); fi; \
	done; \
	echo "----------------------------------------"; \
	echo "test binaries: $$total, failed: $$fails"; \
	test $$fails -eq 0
