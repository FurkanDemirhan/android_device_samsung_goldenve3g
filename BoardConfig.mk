# Architecture
TARGET_ARCH := arm
TARGET_ARCH_VARIANT := armv7-a-neon
TARGET_CPU_ABI := armeabi-v7a
TARGET_CPU_ABI2 := armeabi
TARGET_CPU_SMP := true
TARGET_CPU_VARIANT := cortex-a9
TARGET_BOARD_PLATFORM := mrvl
ARCH_ARM_HAVE_NEON := true
ARCH_ARM_HAVE_TLS_REGISTER := true

# Bootloader
TARGET_NO_BOOTLOADER := true
TARGET_NO_RADIOIMAGE := true
TARGET_BOOTLOADER_BOARD_NAME := PXA986

# Flags (CPU: Cortex-A9 + NEON; Memory: merge constants + strip dead code/data sections)
COMMON_GLOBAL_CFLAGS += -DNO_RGBX_8888 -DMRVL_HARDWARE
TARGET_GLOBAL_CFLAGS += -mcpu=cortex-a9 -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp -fmerge-all-constants
TARGET_GLOBAL_CPPFLAGS += -mcpu=cortex-a9 -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp -fmerge-all-constants
TARGET_GLOBAL_LDFLAGS += -Wl,--gc-sections -Wl,-O1

# Boot image (stock GT-I8200Q bootimg header; kernel copied via PRODUCT_COPY_FILES)
BOARD_KERNEL_CMDLINE :=
BOARD_MKBOOTIMG_ARGS := --ramdisk_offset 0x01000000
BOARD_KERNEL_PAGESIZE := 2048
BOARD_KERNEL_BASE := 0x10000000

# Partitions
BOARD_BOOTIMAGE_PARTITION_SIZE := 16777216
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 16777216
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 1594884096
BOARD_CACHEIMAGE_PARTITION_SIZE := 360710144
BOARD_USERDATAIMAGE_PARTITION_SIZE := 5509218304
BOARD_FLASH_BLOCK_SIZE := 4096
TARGET_USERIMAGES_USE_EXT4 := true

# Bluetooth
BOARD_HAVE_BLUETOOTH := true
BOARD_BLUETOOTH_BDROID_BUILDCFG_INCLUDE_DIR := device/samsung/goldenve3g/bluetooth

# Audio
BOARD_USES_ALSA_AUDIO := true

# Enable WEBGL in WebKit
ENABLE_WEBGL := true

# Recovery (fstab v1 for AOSP 4.2.2)
TARGET_RECOVERY_FSTAB := device/samsung/goldenve3g/rootdir/recovery.fstab
BOARD_USES_MMCUTILS := true
BOARD_HAS_NO_MISC_PARTITION := true
BOARD_HAS_NO_SELECT_BUTTON := true
BOARD_UMS_LUNFILE := "/sys/class/android_usb/f_mass_storage/lun/file"

# Vold
TARGET_USE_CUSTOM_LUN_FILE_PATH := "/sys/class/android_usb/f_mass_storage/lun%d/file"

# Wi-Fi
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
WPA_SUPPLICANT_VERSION := VER_0_8_X
BOARD_WPA_SUPPLICANT_PRIVATE_LIB := lib_driver_cmd_qcwcn
BOARD_HOSTAPD_DRIVER := NL80211
BOARD_HOSTAPD_PRIVATE_LIB := lib_driver_cmd_qcwcn
BOARD_WLAN_DEVICE := mrvl
# sd8xxx.ko is loaded at boot by init.pxa988.rc with rfkill0 unblocked;
# keep WIFI_DRIVER_MODULE_PATH unset so wifi_load_driver sets wlan.driver.status=ok without insmod/rmmod EPERM.
#WIFI_DRIVER_MODULE_PATH := "/system/lib/modules/sd8xxx.ko"
#WIFI_DRIVER_MODULE_NAME := "sd8xxx"
#WIFI_DRIVER_MODULE_ARG := "drv_mode=5 cfg80211_wext=12 sta_name=wlan wfd_name=p2p"
# Marvell sd8xxx uses /proc/mwlan/config for driver commands, not a firmware path string
#WIFI_DRIVER_FW_PATH_PARAM := "/proc/mwlan/config"
#WIFI_DRIVER_FW_PATH_STA := "/system/etc/firmware/mrvl/sd8787_uapsta.bin"
#WIFI_DRIVER_FW_PATH_AP := "/system/etc/firmware/mrvl/sd8787_uapsta.bin"
#WIFI_DRIVER_FW_PATH_P2P := "/system/etc/firmware/mrvl/sd8787_uapsta.bin"
CONFIG_CTRL_IFACE := true

# Graphics
USE_OPENGL_RENDERER := true
BOARD_EGL_CFG := device/samsung/goldenve3g/configs/egl.cfg
NUM_FRAMEBUFFER_SURFACE_BUFFERS := 3
