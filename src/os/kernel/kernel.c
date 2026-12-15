#include <stdint.h>

#include "io/serial/serial.h"
#include "mem_manager/manager.h"
#include "interrupts/interrupts.h"
#include "utils.h"

#include "drivers/disk/common.h"
#include "drivers/fs/mbr/mbr.h"
#include "drivers/fs/exfat/exfat.h"
#include "drivers/acpi/acpi.h"
#include "drivers/component_bus/common.h"
#include "io/logger.h"

#include "../../version.h"
#include "cpu_info_collector/cpuid.h"

static uint32_t *kernel_size_SECTORS = (uint32_t*)0x8F00; //? placed here by the bootloader
static cpu_info_t cpu_info;

static void init(){
    serial_init();
    LOG("================================");
    LOG("|             KETONE           |");
    LOG("|             "VER"            |");
    LOG("|             "VER_CODENAME"          |");
    LOG("================================");

    cpu_info = cpuid_get_basic_info();

    *kernel_size_SECTORS += 4; //? some offset
    LOG_INFO("Kernel size: %x", (*kernel_size_SECTORS)*512);
    //?              root heap: 1 GiB                                          256 MiB
    mem_manager_init(0x40000000,      *kernel_size_SECTORS, (uint32_t*)0x8F04, 0x10000000);
    if(!ACPI_init()){
        LOG_ERROR("ACPI init fail !");
        halt();
    }
    init_MMIO_region();

    uint32_t *kernel_size_SECTORS_new = (uint32_t*)kalloc(sizeof(uint32_t));
    *kernel_size_SECTORS_new = *kernel_size_SECTORS;
    kernel_size_SECTORS = kernel_size_SECTORS_new;

    if(!component_bus_init()){
        LOG_ERROR("component bus init fail !");
        halt();
    }
}

static exfat_instance_t boot_FS;
static bool found_boot_FS = false;

__attribute__((section(".start")))
void kernel_main(void){
    init();

    size_t size_disk_devices = 0;
    disk_device_t** drives = get_disk_devices(DISK_SATA, &size_disk_devices);
    for(uint64_t i = 0; i<size_disk_devices; i++){
        if(drives[i]->type == DISK_NONE){
            continue;
        }
        LOG_INFO("%llx %s", i, drives[i]->name);
        mbr_partition_t **partitions = (mbr_partition_t**)kalloc(sizeof(mbr_partition_t*)*4);
        int16_t entries = MBR_get_partitions(drives[i], partitions);
        if(entries == -1){
            kfree(partitions);
            break;
        }

        LOG_INFO("%x", entries);
        for(uint64_t f = 0; f<entries; f++){
            if(partitions[f]->type == 0x07){
                exfat_instance_t instance = EXFAT_init(drives[i], partitions[f]);
                exfat_file_entry_t *hello_file = EXFAT_open_file(&instance, "/ketone/hello");

                if(hello_file == NULL){
                    continue; //* not found, sad
                }

                size_t hello_file_size;
                uint8_t *buff = EXFAT_read_file_ALL(hello_file, &hello_file_size);

                for(uint64_t k = 0; k<hello_file_size; k++){
                    serial_write(buff[k]);
                }
                serial_write('\n');

                boot_FS = instance;
                found_boot_FS = true;

                kfree(buff);
                kfree(partitions);
                break;
            }
        }

        if (found_boot_FS) {
            kfree(partitions);
            break;
        }
    }

    //PCIE_print_devices();

    IDT_init(cpu_info);

    halt();
}
