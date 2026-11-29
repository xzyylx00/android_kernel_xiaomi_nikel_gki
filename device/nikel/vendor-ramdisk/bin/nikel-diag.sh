#!/system/bin/sh
# Dump the functionfs / adbd state to the kernel log for a no-display,
# no-adb bring-up boot.  Started as an asynchronous oneshot service from
# /vendor/etc/init/hw/init.mt6797.rc after adbd has had time to open ep0.
#
# Each line is echoed separately: /dev/kmsg rejects large single writes
# ("xwrite: Invalid argument") so piping a whole buffer through tail does
# not work.

kmsg() {
    echo "$@" >> /dev/kmsg
}

sleep 8

{
    echo "NIKEL_DIAG_BEGIN"
    echo "--- filesystems ---"
    grep functionfs /proc/filesystems || echo "(functionfs not registered)"
    echo "--- /dev/usb-ffs ---"
    ls -la /dev/usb-ffs /dev/usb-ffs/adb 2>&1
    echo "--- mounts ---"
    mount 2>/dev/null | grep -E 'usb-ffs|functionfs' || echo "(no ffs mount visible)"
    echo "--- configfs gadget ---"
    ls -la /sys/kernel/config/usb_gadget/g1/functions \
           /sys/kernel/config/usb_gadget/g1/configs/c.1 2>&1
    echo "--- UDC ---"
    cat /sys/kernel/config/usb_gadget/g1/UDC 2>&1
    echo "--- props ---"
    getprop init.svc.adbd
    getprop sys.usb.ffs.ready
    getprop sys.usb.state
    getprop sys.usb.config
    getprop sys.usb.configfs
    getprop persist.sys.usb.config
    getprop sys.usb.controller
    getprop init.svc.usbd
    echo "--- udc state ---"
    cat /sys/class/udc/11271000.usb/state 2>&1
    echo "--- ps ---"
    ps -A 2>/dev/null | grep -E 'adbd|nikel|usbd|vold'
} >> /dev/kmsg 2>&1

# Second snapshot ~20 s later: the gadget was observed to be unbound about
# 9 s after the bind, so this window shows the post-unbind state.
sleep 20
{
    echo "NIKEL_DIAG2 udc=$(cat /sys/kernel/config/usb_gadget/g1/UDC 2>/dev/null) state=$(cat /sys/class/udc/11271000.usb/state 2>/dev/null)"
    echo "NIKEL_DIAG2 config=$(getprop sys.usb.config) configfs=$(getprop sys.usb.configfs) persist=$(getprop persist.sys.usb.config) ctrl=$(getprop sys.usb.controller) usbd=$(getprop init.svc.usbd)"
} >> /dev/kmsg 2>&1

echo "--- logcat (adb/ffs/usb) ---" >> /dev/kmsg
logcat -d -v brief 2>&1 | grep -iE 'adb|ffs|usb' | while IFS= read -r l; do
    echo "LC $l" >> /dev/kmsg
done

echo "--- dmesg tail ---" >> /dev/kmsg
dmesg 2>&1 | tail -n 40 | while IFS= read -r l; do
    echo "DM $l" >> /dev/kmsg
done

echo "NIKEL_DIAG_END" >> /dev/kmsg

# If adbd never signalled ffs.ready, try the bind anyway so the log shows
# the kernel's verdict (-ENODEV means desc_ready was never set).  Note that
# an unbound UDC file contains just a newline, so "-s" is always true;
# compare the trimmed contents instead.
if [ -z "$(cat /sys/kernel/config/usb_gadget/g1/UDC 2>/dev/null)" ]; then
    echo "NIKEL_DIAG_FALLBACK_BIND" >> /dev/kmsg
    echo 11271000.usb > /sys/kernel/config/usb_gadget/g1/UDC 2>>/dev/kmsg
    echo "NIKEL_DIAG_FALLBACK_RC $?" >> /dev/kmsg
fi

# (framebuffer test removed: the RDMA now scans fb0 and the kernel console
# is shown on the panel; unbinding fbcon would blank it.)
