/*
 * test_exfat.c - unit tests for the pure helpers in
 * src/os/kernel/drivers/fs/exfat/exfat.c
 *
 *   read_u16_le / read_u32_le / read_u64_le  (little-endian readers)
 *   EXFAT_cluster_to_lba                     (cluster -> LBA mapping)
 *
 * exfat.c pulls in kernel memory + disk + logging; those are stubbed
 * here since these helpers do no I/O. Note read_u*_le / EXFAT_cluster_to_lba
 * are defined in exfat.c but not declared in exfat.h, so we declare them.
 */
#include "test_framework.h"
#include "drivers/fs/exfat/exfat.h"
#include "drivers/fs/mbr/mbr.h"

/* ---- defined in exfat.c, not in exfat.h ---- */
extern uint16_t read_u16_le(uint8_t *buff, uint64_t offset);
extern uint32_t read_u32_le(uint8_t *buff, uint64_t offset);
extern uint64_t read_u64_le(uint8_t *buff, uint64_t offset);
extern uint64_t EXFAT_cluster_to_lba(exfat_instance_t fs, uint32_t cluster);

/* ---- kernel deps stubbed (not exercised by these helpers) ---- */
void *kalloc(size_t size){ (void)size; return NULL; }
void  kfree(void *ptr){ (void)ptr; }
bool  read_disk(disk_device_t *disk, uint32_t lba, uint16_t *buff){
    (void)disk; (void)lba; (void)buff; return false;
}
void serial_printf(const char *fmt, ...){ (void)fmt; }
void serial_print(const char *s){ (void)s; }

/* ---------------- little-endian readers ---------------- */

static void test_read_u16_le(void){
    uint8_t b[4] = {0x34, 0x12, 0x78, 0x56};
    TF_CHECK_EQ_U64(read_u16_le(b, 0), 0x1234, "u16 le basic");
    TF_CHECK_EQ_U64(read_u16_le(b, 2), 0x5678, "u16 le offset");
    uint8_t z[2] = {0x00, 0x00};
    TF_CHECK_EQ_U64(read_u16_le(z, 0), 0, "u16 zero");
    uint8_t f[2] = {0xFF, 0xFF};
    TF_CHECK_EQ_U64(read_u16_le(f, 0), 0xFFFF, "u16 max");
}

static void test_read_u32_le(void){
    uint8_t b[8] = {0x78,0x56,0x34,0x12, 0xEF,0xCD,0xAB,0x90};
    TF_CHECK_EQ_U64(read_u32_le(b, 0), 0x12345678u, "u32 le basic");
    TF_CHECK_EQ_U64(read_u32_le(b, 4), 0x90ABCDEFu, "u32 le offset");
    uint8_t z[4] = {0,0,0,0};
    TF_CHECK_EQ_U64(read_u32_le(z, 0), 0, "u32 zero");
    uint8_t f[4] = {0xFF,0xFF,0xFF,0xFF};
    TF_CHECK_EQ_U64(read_u32_le(f, 0), 0xFFFFFFFFu, "u32 max");
}

static void test_read_u64_le(void){
    uint8_t b[8] = {0xF0,0xDE,0xBC,0x9A, 0x78,0x56,0x34,0x12};
    TF_CHECK_EQ_U64(read_u64_le(b, 0), 0x123456789ABCDEF0ull, "u64 le basic");
    uint8_t z[8] = {0};
    TF_CHECK_EQ_U64(read_u64_le(z, 0), 0, "u64 zero");
    uint8_t one[8] = {1,0,0,0,0,0,0,0};
    TF_CHECK_EQ_U64(read_u64_le(one, 0), 1, "u64 little end first byte");
    uint8_t hi[8] = {0,0,0,0,0,0,0,0x80};
    TF_CHECK_EQ_U64(read_u64_le(hi, 0), 0x8000000000000000ull, "u64 high bit");
}

/* ---------------- EXFAT_cluster_to_lba ---------------- */

static exfat_instance_t make_fs(uint64_t base, uint32_t heap_off, uint8_t spc_shift){
    exfat_instance_t fs;
    for (size_t i = 0; i < sizeof(fs); i++) ((uint8_t*)&fs)[i] = 0;
    fs.sector_on_disk_LBA = base;
    fs.cluster_heap_offset = heap_off;
    fs.sectors_per_cluster_shift = spc_shift;
    return fs;
}

static void test_cluster_to_lba(void){
    /* sectors_per_cluster = 1 << shift */
    exfat_instance_t fs = make_fs(/*base*/2048, /*heap*/0x100, /*shift*/0);

    /* cluster 2 is the first data cluster -> base + heap_offset */
    TF_CHECK_EQ_U64(EXFAT_cluster_to_lba(fs, 2), 2048 + 0x100, "cluster 2 -> heap start");
    TF_CHECK_EQ_U64(EXFAT_cluster_to_lba(fs, 3), 2048 + 0x100 + 1, "cluster 3 +1 sector");
    TF_CHECK_EQ_U64(EXFAT_cluster_to_lba(fs, 10), 2048 + 0x100 + 8, "cluster 10");

    /* sectors_per_cluster shift multiplies per-cluster sectors */
    exfat_instance_t fs2 = make_fs(0, 0, /*shift*/3); /* 8 sectors/cluster */
    TF_CHECK_EQ_U64(EXFAT_cluster_to_lba(fs2, 2), 0, "8/cluster cluster2 base");
    TF_CHECK_EQ_U64(EXFAT_cluster_to_lba(fs2, 3), 8, "8/cluster cluster3 +8");
    TF_CHECK_EQ_U64(EXFAT_cluster_to_lba(fs2, 4), 16, "8/cluster cluster4 +16");

    /* (cluster - 2) must not underflow into nonsense for valid clusters */
    exfat_instance_t fs3 = make_fs(100, 50, 0);
    TF_CHECK_EQ_U64(EXFAT_cluster_to_lba(fs3, 2), 150, "base+heap added");
}

int main(void){
    setbuf(stdout, NULL);

    test_read_u16_le();
    test_read_u32_le();
    test_read_u64_le();
    test_cluster_to_lba();

    TF_REPORT("test_exfat");
}
