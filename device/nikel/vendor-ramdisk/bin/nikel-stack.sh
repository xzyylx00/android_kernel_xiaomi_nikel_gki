#!/system/bin/sh
# Dump the maps and the userspace backtrace of the stuck KeyMint HAL.
sleep 120
for p in $(pidof android.hardware.security.keymint-service 2>/dev/null); do
  echo "===== maps pid=$p" > /dev/kmsg
  while read l; do echo "MAP $l" > /dev/kmsg; done < /proc/$p/maps
  echo "===== syscall pid=$p" > /dev/kmsg
  cat /proc/$p/syscall > /dev/kmsg 2>&1
  echo "===== debuggerd pid=$p" > /dev/kmsg
  debuggerd -b $p 2>&1 | while read l; do echo "BT $l" > /dev/kmsg; done
done
