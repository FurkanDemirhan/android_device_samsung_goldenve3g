/*
 * zram_setup: set up zram swap and keep it used.
 *
 * Why a daemon: the stock GT-I8200 kernel (Samsung 3.4.5 "ZRAM_FOR_RTCC2") builds global reclaim with
 * may_swap = 0, so the normal kswapd/direct reclaim NEVER swaps (vmstat pswpout stays 0 even at 12 MB free
 * with 300 MB of free swap). Pages only go to zram when the "kcompcached" thread is woken through
 * /sys/class/kcompcache/rtcc_trigger (Samsung's framework did that, our AOSP 4.2.2 framework does not).
 * So: mkswap+swapon zram0 once, then poke the trigger while free memory is low (docs/BUILD-LOG 2026-12-10).
 *
 * rtcc_trigger takes "val,magic" with magic == val*val-1, e.g. "2,3".
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#ifndef __NR_swapon
#define __NR_swapon 87
#endif

#define ZRAM_DISKSIZE_PATH "/sys/block/zram0/disksize"
#define ZRAM_DEV_PATH "/dev/block/zram0"
#define RTCC_TRIGGER_PATH "/sys/class/kcompcache/rtcc_trigger"
#define LMK_PARAMS "/sys/module/lowmemorykiller/parameters/"
#define KSM_DIR "/sys/kernel/mm/ksm/"
#define ZRAM_SIZE_BYTES (320ULL * 1024ULL * 1024ULL)
#define PAGE_SZ 4096U

/* poke the trigger when MemFree drops below this (kB) and enough swap is left */
#define LOW_FREE_KB (160 * 1024)
#define MIN_SWAPFREE_KB (48 * 1024)

static void write_str(const char *path, const char *s)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0)
        return;
    if (write(fd, s, strlen(s)) < 0) { /* ignore */ }
    close(fd);
}

static int setup_swap(void)
{
    int fd;
    char buf[64];
    ssize_t n;
    uint8_t page[PAGE_SZ];
    uint32_t *hdr;

    /* already swapping on zram (manual restart of the daemon): keep it as is */
    fd = open("/proc/swaps", O_RDONLY);
    if (fd >= 0) {
        n = read(fd, buf, sizeof(buf) - 1);
        close(fd);
        if (n > 0) {
            buf[n] = '\0';
            if (strstr(buf, "zram0"))
                return 0;
        }
    }

    fd = open(ZRAM_DISKSIZE_PATH, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "zram_setup: open %s failed: %s\n", ZRAM_DISKSIZE_PATH, strerror(errno));
        return -1;
    }
    n = read(fd, buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        if (strtoull(buf, NULL, 10) == 0) {
            int len = snprintf(buf, sizeof(buf), "%llu", (unsigned long long)ZRAM_SIZE_BYTES);
            if (write(fd, buf, (size_t)len) != len) {
                fprintf(stderr, "zram_setup: write disksize failed: %s\n", strerror(errno));
                close(fd);
                return -1;
            }
        }
    }
    close(fd);

    fd = open(ZRAM_DEV_PATH, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "zram_setup: open %s failed: %s\n", ZRAM_DEV_PATH, strerror(errno));
        return -1;
    }
    memset(page, 0, sizeof(page));
    hdr = (uint32_t *)(page + 1024);
    hdr[0] = 1;
    hdr[1] = (uint32_t)(ZRAM_SIZE_BYTES / PAGE_SZ) - 1U;
    hdr[2] = 0;
    memcpy(page + PAGE_SZ - 10, "SWAPSPACE2", 10);
    if (write(fd, page, sizeof(page)) != (ssize_t)sizeof(page)) {
        fprintf(stderr, "zram_setup: mkswap write failed: %s\n", strerror(errno));
        close(fd);
        return -1;
    }
    close(fd);

    if (syscall(__NR_swapon, ZRAM_DEV_PATH, 0) != 0 && errno != EBUSY) {
        fprintf(stderr, "zram_setup: swapon failed: %s\n", strerror(errno));
        return -1;
    }
    return 0;
}

/* returns 0 on success; values in kB */
static int read_meminfo(long *memfree, long *swapfree)
{
    char buf[1024];
    char *p;
    int fd = open("/proc/meminfo", O_RDONLY);
    ssize_t n;

    if (fd < 0)
        return -1;
    n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0)
        return -1;
    buf[n] = '\0';
    *memfree = -1;
    *swapfree = -1;
    p = strstr(buf, "MemFree:");
    if (p)
        *memfree = strtol(p + 8, NULL, 10);
    /* SwapFree is further down than the first 1 KB on some kernels: read again if missing */
    p = strstr(buf, "SwapFree:");
    if (!p) {
        char big[4096];
        fd = open("/proc/meminfo", O_RDONLY);
        if (fd < 0)
            return -1;
        n = read(fd, big, sizeof(big) - 1);
        close(fd);
        if (n <= 0)
            return -1;
        big[n] = '\0';
        p = strstr(big, "SwapFree:");
        if (p)
            *swapfree = strtol(p + 9, NULL, 10);
    } else {
        *swapfree = strtol(p + 9, NULL, 10);
    }
    return (*memfree < 0 || *swapfree < 0) ? -1 : 0;
}

int main(void)
{
    struct timespec ts;

    if (setup_swap() != 0) {
        /* no zram in this kernel: nothing to do, but do not make init respawn us in a loop */
        for (;;)
            pause();
    }

    /* vm tuning (also done by init.rc, repeated so a manual start behaves the same) */
    write_str("/proc/sys/vm/swappiness", "100");
    write_str("/proc/sys/vm/page-cluster", "0");
    /* RTCC: allow a kcompcached run every 200 ms (default 6.4 s) and swap 16 MB per run (default 8 MB).
     * min_reclaim huge => every run counts as "short" and disarms the kernel thread, so ONE poke = ONE 16 MB chunk
     * (otherwise, once armed, it keeps reclaiming at every idle moment until nothing is left - it also drains the
     * page cache, measured: cache 200 MB -> 10 MB) */
    write_str(LMK_PARAMS "min_interval", "20");
    write_str(LMK_PARAMS "nr_reclaim", "4096");
    write_str(LMK_PARAMS "min_reclaim", "1000000");

    /* KSM (if the kernel has CONFIG_KSM): merge identical pages across app processes.
     * 150 pages per batch every 500 ms = a few % of one core at most; tune later. */
    if (access(KSM_DIR "run", F_OK) == 0) {
        write_str(KSM_DIR "pages_to_scan", "150");
        write_str(KSM_DIR "sleep_millisecs", "500");
        write_str(KSM_DIR "merge_across_nodes", "1");
        write_str(KSM_DIR "run", "1");
    }

    for (;;) {
        long memfree = 0, swapfree = 0;
        long sleep_ms = 2000;

        if (read_meminfo(&memfree, &swapfree) == 0 && memfree < LOW_FREE_KB + 64 * 1024) {
            sleep_ms = 1000;
            if (memfree < LOW_FREE_KB && swapfree > MIN_SWAPFREE_KB) {
                write_str(RTCC_TRIGGER_PATH, "2,3");
                sleep_ms = 500;
            }
        }
        ts.tv_sec = sleep_ms / 1000;
        ts.tv_nsec = (sleep_ms % 1000) * 1000000L;
        nanosleep(&ts, NULL);
    }
    return 0;
}
