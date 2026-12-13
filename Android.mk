
LOCAL_PATH := $(call my-dir)

ifeq ($(TARGET_DEVICE),goldenve3g)
include $(call all-makefiles-under,$(LOCAL_PATH))
endif

# jbr [busybox]: applet symlinks created at BUILD time (no init.rc/ramdisk change needed): /system/xbin/<applet> -> busybox.
# Same "always provide" list as busybox_setup.sh, minus applets AOSP already installs in xbin (nc).
ifeq ($(TARGET_DEVICE),goldenve3g)
JBR_BB_APPLETS := find head tail wc sed tar sort uniq cut tr comm diff strings xxd hexdump od stat readlink realpath basename dirname seq split tee tac \
    paste md5sum sha1sum sha256sum sha512sum cksum sum bzip2 bunzip2 gzip gunzip xzcat lzcat zcat zip unzip bzcat env expr printf nohup timeout \
    watch which pgrep pidof pkill killall killall5 lsof netstat ifconfig route ping ping6 traceroute traceroute6 flock mktemp install ionice \
    renice setsid usleep more less vi awk
JBR_BB_LINKS := $(addprefix $(TARGET_OUT)/xbin/,$(JBR_BB_APPLETS))
$(JBR_BB_LINKS): $(TARGET_OUT)/xbin/busybox
	@mkdir -p $(dir $@)
	$(hide) ln -sf busybox $@
ALL_DEFAULT_INSTALLED_MODULES += $(JBR_BB_LINKS)
endif
