#!/system/bin/sh
# JB-Reborn: busybox applet symlinks for the GT-I8200Q.
# /system/xbin/busybox is a static ARM binary; this creates /system/xbin/<applet>
# symlinks for the applets the stock 4.2.2 toolbox does not provide, without
# shadowing the system binaries that already exist (tar, sed, ... only when absent).
BB=/system/xbin/busybox
[ -x $BB ] || exit 0

# Always provide these (the stock shell has no working versions of them).
for a in find head tail wc sed tar sort uniq cut tr comm diff patch strings xxd \
         hexdump od stat readlink realpath basename dirname seq split tee tac \
         paste md5sum sha1sum sha256sum sha512sum cksum sum bzip2 bunzip2 gzip \
         gunzip xzcat lzcat zcat zip unzip bzcat env expr printf nohup timeout \
         watch which pgrep pidof pkill killall killall5 lsof nc netstat ifconfig \
         route ping ping6 traceroute traceroute6 flock mktemp install ionice \
         renice setsid usleep tac more less vi awk patch; do
  [ -e /system/xbin/$a ] || ln -s busybox /system/xbin/$a
done
# Only when the system does not already have a working one.
for a in ps ls mount umount id date dd du chmod chown chgrp ln mkdir mv rm rmdir \
         sync sleep touch uname uptime free dmesg getprop setprop; do
  [ -e /system/bin/$a ] || [ -e /system/xbin/$a ] || ln -s busybox /system/xbin/$a
done
exit 0
