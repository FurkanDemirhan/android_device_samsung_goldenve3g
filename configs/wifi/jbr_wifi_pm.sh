#!/system/bin/sh
# jbr [C108]: Marvell SD8787 Wi-Fi screen-off/screen-on power management
# Stock wpa_supplicant ignores DRIVER SETSUSPENDMODE 1, leaving delay_to_ps=1000ms
# and no firmware multicast filtering (MEF).
/system/bin/ip link show wlan0 >/dev/null 2>&1 || exit 0
case "$1" in
  1)
    /system/bin/mlanutl wlan0 pscfg 0 5 0 0 10 20 1 >/dev/null 2>&1
    /system/bin/mlanutl wlan0 mefcfg /system/etc/wifi/mef.conf >/dev/null 2>&1
    /system/bin/ip link set dev wlan0 multicast off >/dev/null 2>&1
    /system/bin/ip link set dev p2p0 multicast off >/dev/null 2>&1
    ;;
  0)
    /system/bin/ip link set dev p2p0 multicast on >/dev/null 2>&1
    /system/bin/ip link set dev wlan0 multicast on >/dev/null 2>&1
    /system/bin/mlanutl wlan0 mefcfg /system/etc/wifi/mef_off.conf >/dev/null 2>&1
    /system/bin/mlanutl wlan0 pscfg 0 1 0 0 10 1000 1 >/dev/null 2>&1
    ;;
esac
exit 0
