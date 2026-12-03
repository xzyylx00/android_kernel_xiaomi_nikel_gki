#!/system/bin/sh
# nikel-hw.sh - test the nikel key backlight, flashlight and vibrator.
#
#   nikel-hw.sh status
#   nikel-hw.sh backlight [0-255]
#   nikel-hw.sh buttonlight on|off|<0-255>
#   nikel-hw.sh flashlight on|off|both|<1-255>     both LM3643 dies
#   nikel-hw.sh flashlight cold|warm [1-255]       one die only
#   nikel-hw.sh vibrate [ms]                        (default 300)
#
# The LEDs are dual-tone: "cold" is LED1, "warm" is LED2 on the LM3643.

LEDS=/sys/class/leds
VIB=/sys/class/timed_output/vibrator/enable
FL=$LEDS/flashlight
BL=/sys/class/backlight/nikel

case "$1" in
status)
	echo -n "panel-backlight:  "; cat $BL/brightness 2>/dev/null || echo missing
	echo -n "button-backlight: "; cat $LEDS/button-backlight/brightness 2>/dev/null || echo missing
	echo -n "flashlight:       "; cat $FL/brightness 2>/dev/null || echo missing
	echo -n "  cold/warm:      "; echo "$(cat $FL/cold 2>/dev/null)/$(cat $FL/warm 2>/dev/null)"
	echo    "vibrator class:   $([ -e $VIB ] && echo present || echo missing)"
	grep -i Name /proc/bus/input/devices 2>/dev/null | sed 's/^N: Name=/  input: /'
	;;
backlight)
	if [ "$2" = on ]; then echo 255 > $BL/brightness
	elif [ "$2" = off ]; then echo 0 > $BL/brightness
	else echo "${2:-128}" > $BL/brightness
	fi ;;
buttonlight)
	if [ "$2" = on ]; then echo 255 > $LEDS/button-backlight/brightness
	elif [ "$2" = off ]; then echo 0 > $LEDS/button-backlight/brightness
	else echo "${2:-0}" > $LEDS/button-backlight/brightness
	fi ;;
flashlight)
	case "$2" in
	on|both) echo 255 > $FL/brightness ;;
	off)     echo 0 > $FL/brightness ;;
	cold)    echo 0 > $FL/warm; echo "${3:-255}" > $FL/cold ;;
	warm)    echo 0 > $FL/cold; echo "${3:-255}" > $FL/warm ;;
	forced)
		# alternates the dies so both can be checked visually
		for v in 255 0; do echo $v > $FL/cold; echo $((255-v)) > $FL/warm; sleep 1; done
		echo 0 > $FL/brightness ;;
	*)       echo "${2:-0}" > $FL/brightness ;;
	esac ;;
vibrate)
	echo "${2:-300}" > $VIB ;;
*)
	echo "usage: $0 status|backlight [on|off|N]|buttonlight on|off|N|flashlight on|off|both|cold|warm|forced [N]|vibrate [ms]"
	exit 1 ;;
esac
