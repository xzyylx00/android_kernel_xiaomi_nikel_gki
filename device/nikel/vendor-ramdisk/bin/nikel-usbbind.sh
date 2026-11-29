#!/system/bin/sh
# Fallback for the stock init.usb.configfs.rc flow: once adbd has written its
# functionfs descriptors (sys.usb.ffs.ready=1), make sure functions/ffs.adb
# is linked into configs/b.1/f1 and bind the UDC.
#
# The platform system-rc trigger normally does this itself; this script only
# covers the case where it does not run.  Every attempt is logged to /dev/kmsg.

G=/sys/kernel/config/usb_gadget/g1
echo "NIKEL_USBBIND_START ready=$(getprop sys.usb.ffs.ready) config=$(getprop sys.usb.config) configfs=$(getprop sys.usb.configfs) ctrl=$(getprop sys.usb.controller)" >> /dev/kmsg

i=0
bound=0
while [ "$i" -lt 90 ]; do
    udc=$(cat $G/UDC 2>/dev/null)
    if [ -n "$udc" ]; then
        echo "NIKEL_USBBIND already=$udc i=$i" >> /dev/kmsg
        bound=1
        break
    fi
    if [ "$(getprop sys.usb.ffs.ready)" = "1" ]; then
        if [ ! -e $G/configs/b.1/f1 ]; then
            ln -s $G/functions/ffs.adb $G/configs/b.1/f1 2>/dev/null
            echo "NIKEL_USBBIND link rc=$? f1=$(ls $G/configs/b.1/ 2>/dev/null | tr '\n' ' ')" >> /dev/kmsg
        fi
        echo 11271000.usb > $G/UDC 2>/dev/null
        rc=$?
        udc=$(cat $G/UDC 2>/dev/null)
        echo "NIKEL_USBBIND try=$i rc=$rc udc=$udc" >> /dev/kmsg
        if [ -n "$udc" ]; then
            bound=1
            break
        fi
    elif [ "$i" -lt 5 ] || [ $((i % 15)) -eq 0 ]; then
        echo "NIKEL_USBBIND waiting i=$i ready=$(getprop sys.usb.ffs.ready)" >> /dev/kmsg
    fi
    i=$((i + 1))
    sleep 1
done

echo "NIKEL_USBBIND_DONE bound=$bound i=$i udc=$(cat $G/UDC 2>/dev/null)" >> /dev/kmsg
