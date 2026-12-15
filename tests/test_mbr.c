/*
 * test_mbr.c - unit test for MBR_get_partitions
 * (src/os/kernel/drivers/fs/mbr/mbr.c).
 *
 * A synthetic 512-byte MBR sector is fed through a stub read_disk;
 * kalloc/kfree and logging are stubbed.
 *
 * =====================  BEHAVIOR WORTH NOTING  ======================
 * mbr.c currently treats UNUSED entries as partitions:
 *     if(type == 0x00 || type == 0x07){ ... add ... }
 * An empty slot (partition type 0x00) is added to the output list and
 * counted in the return value. Conventionally type 0x00 means "unused"
 * and should be skipped. Only type 0x07 (exFAT/NTFS) is otherwise used.
 *
 * The kernel itself filters on partitions[f]->type == 0x07 when reading,
 * so empty slots are skipped downstream, but the raw return value is
 * surprising. A check for this ("unused entries are skipped") is
 * included and EXPECTED TO FAIL to document current behavior.
 * No source change has been made - tests only.
 * ====================================================================
 */
#include "test_framework.h"
#include "drivers/fs/mbr/mbr.h"

#include <stdlib.h>
#include <string.h>

/* ---- synthetic MBR sector + stub disk ---- */
static uint8_t fake_mbr[512];
static bool    read_should_fail = false;

bool read_disk(disk_device_t *disk, uint32_t lba, uint16_t *buff){
    (void)disk;
    if (read_should_fail) return false;
    if (lba != 0) return false;              /* MBR lives in sector 0 */
    memcpy(buff, fake_mbr, 512);
    return true;
}

/* ---- kernel memory + logging stubs ---- */
void *kalloc(size_t size){ return malloc(size); }
void  kfree(void *ptr){ free(ptr); }
void serial_printf(const char *fmt, ...){ (void)fmt; }
void serial_print(const char *s){ (void)s; }

#define MBR_PART_OFF 0x1BE
#define MBR_ENTRY_SZ 16

static void reset_mbr(void){
    memset(fake_mbr, 0, sizeof(fake_mbr));
    fake_mbr[510] = 0x55;
    fake_mbr[511] = 0xAA;
    read_should_fail = false;
}

/* fill one partition entry */
static void set_entry(int idx, uint8_t boot, uint8_t type,
                      uint32_t lba_start, uint32_t sectors){
    uint8_t *e = &fake_mbr[MBR_PART_OFF + idx * MBR_ENTRY_SZ];
    e[0] = boot;
    e[4] = type;
    e[8]  = (uint8_t)(lba_start & 0xFF);
    e[9]  = (uint8_t)((lba_start >> 8) & 0xFF);
    e[10] = (uint8_t)((lba_start >> 16) & 0xFF);
    e[11] = (uint8_t)((lba_start >> 24) & 0xFF);
    e[12] = (uint8_t)(sectors & 0xFF);
    e[13] = (uint8_t)((sectors >> 8) & 0xFF);
    e[14] = (uint8_t)((sectors >> 16) & 0xFF);
    e[15] = (uint8_t)((sectors >> 24) & 0xFF);
}

/* find first output entry of a given type; returns index or -1 */
static int find_type(mbr_partition_t **parts, int n, uint8_t type){
    for (int i = 0; i < n && i < 4; i++)
        if (parts[i] && parts[i]->type == type) return i;
    return -1;
}

static void free_parts(mbr_partition_t **parts, int n){
    for (int i = 0; i < n && i < 4; i++) free(parts[i]);
}

int main(void){
    setbuf(stdout, NULL);

    disk_device_t disk;
    memset(&disk, 0, sizeof(disk));
    disk.type = DISK_NONE;

    /* ---- valid signature, one exFAT partition in slot 0 ---- */
    reset_mbr();
    set_entry(0, /*boot*/0x80, /*type*/0x07, /*lba*/2048, /*sectors*/524288);

    mbr_partition_t *parts[4] = {0};
    int16_t n = MBR_get_partitions(&disk, parts);
    int idx = find_type(parts, n, 0x07);
    TF_CHECK(idx >= 0, "exFAT partition found");
    if (idx >= 0){
        TF_CHECK_EQ(parts[idx]->boot, 0x80, "boot flag");
        TF_CHECK_EQ(parts[idx]->type, 0x07, "type exFAT");
        TF_CHECK_EQ_U64(parts[idx]->lba_start, 2048, "lba_start little-endian");
        TF_CHECK_EQ_U64(parts[idx]->sectors, 524288, "sectors little-endian");
    }
    free_parts(parts, n);

    /* ---- little-endian multi-byte decode in a later slot ---- */
    reset_mbr();
    set_entry(1, 0x00, 0x07, 0x12345678u, 0x9ABCDEF0u);
    mbr_partition_t *parts2[4] = {0};
    int16_t n2 = MBR_get_partitions(&disk, parts2);
    int idx2 = find_type(parts2, n2, 0x07);
    TF_CHECK(idx2 >= 0, "exFAT in slot 1 located");
    if (idx2 >= 0){
        TF_CHECK_EQ_U64(parts2[idx2]->lba_start, 0x12345678u, "lba_start LE bytes");
        TF_CHECK_EQ_U64(parts2[idx2]->sectors, 0x9ABCDEF0u, "sectors LE bytes");
    }
    free_parts(parts2, n2);

    /* ---- bad signature rejected ---- */
    reset_mbr();
    fake_mbr[510] = 0x00; fake_mbr[511] = 0x00;
    set_entry(0, 0, 0x07, 1, 1);
    mbr_partition_t *parts3[4] = {0};
    TF_CHECK_EQ(MBR_get_partitions(&disk, parts3), -1, "bad signature -> -1");

    /* ---- read_disk failure -> -1 ---- */
    reset_mbr();
    read_should_fail = true;
    mbr_partition_t *parts4[4] = {0};
    TF_CHECK_EQ(MBR_get_partitions(&disk, parts4), -1, "read failure -> -1");

    /* ---- documented quirk: unused type-0x00 slots counted ---- */
    reset_mbr();
    set_entry(0, 0, 0x07, 2048, 100);   /* one real exFAT partition, slots 1-3 empty */
    mbr_partition_t *parts5[4] = {0};
    int16_t n5 = MBR_get_partitions(&disk, parts5);
    printf("test_mbr: one exFAT + 3 empty slots -> n=%d "
           "(conventional expectation n=1)\n", n5);
    /* conventional expectation would be n5 == 1; ketone counts empty slots */
    TF_CHECK(n5 == 1, "unused entries are skipped (documents known issue)");
    free_parts(parts5, n5);

    TF_REPORT("test_mbr");
}
