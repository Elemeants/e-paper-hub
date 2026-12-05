/**
 * @file storage_config.h
 * @brief microSD card / FAT settings and image discovery.
 *
 * ESP-free. Tunables can be overridden with -DCFG_STORAGE_*=... build flags
 * (string values need escaped quotes, e.g. -DCFG_STORAGE_MOUNT_POINT=\"/sd\").
 */
#pragma once

/** VFS path the FAT volume is mounted at. */
#ifndef CFG_STORAGE_MOUNT_POINT
#define CFG_STORAGE_MOUNT_POINT "/sdcard"
#endif

/** Image file extension, matched case-insensitively (".bin", ".BIN", ".Bin", ...). */
#ifndef CFG_STORAGE_IMAGE_EXT
#define CFG_STORAGE_IMAGE_EXT ".bin"
#endif

/** Size of the buffer holding "<mount point>/<file name>" while scanning. */
#ifndef CFG_STORAGE_PATH_MAX
#define CFG_STORAGE_PATH_MAX 280
#endif

/** SD SPI clock in kHz. */
#ifndef CFG_STORAGE_SPI_FREQ_KHZ
#define CFG_STORAGE_SPI_FREQ_KHZ 20000
#endif

/** SD SPI bus max_transfer_sz (DMA descriptors). */
#ifndef CFG_STORAGE_SPI_MAX_TRANSFER_BYTES
#define CFG_STORAGE_SPI_MAX_TRANSFER_BYTES 4096
#endif

/** Simultaneously open files on the FAT volume. */
#ifndef CFG_STORAGE_MAX_OPEN_FILES
#define CFG_STORAGE_MAX_OPEN_FILES 5
#endif

/* mount point + '/' + a 255 char FAT file name + NUL */
_Static_assert(CFG_STORAGE_PATH_MAX >= sizeof(CFG_STORAGE_MOUNT_POINT) + 1 + 255,
               "path buffer too small for mount point + longest file name");
