#!/bin/bash
# input-look.sh: the `input` thread's look at the Xbox's USB and HID devices (read only, about 30 s).
#
#   input-look.sh --dry    print the desk's answer and the commands; the Xbox is not contacted
#   input-look.sh --go     the look itself: `desk.sh status` first, in the same command; refused
#                          while a claim says quiet=yes
#
# What it reads: the USB plane, USB interfaces, HID devices, `system_profiler SPUSBDataType`, the USB and
# HID kexts loaded, whether any controller driver is installed, the game input frameworks, whether a
# compiler is on the Xbox, which joystick or HID names the Quake 3 executables contain, and what Apple's
# HID and composite USB drivers match.
# What it changes: nothing. No driver is loaded, no USB request is sent (ioreg and system_profiler read
# the registry), nothing is written on the Xbox.
#
# Privacy: only the named keys pass (an allow-list per command); then every line with "serial" in it is
# dropped, on the Xbox and again here; the Xbox's host name and the account name are replaced by <host>
# and <user> on the Xbox before anything is printed.
#
# Tiger's ioreg has no -r option (the look of 2026-12-14 20:37 lost sections 3 and 4 to it): -c only.
#
# Rules: osx360/CLAUDE.md section 4 (a look needs no claim, never while quiet=yes); the `input` thread
# runs it once, at a time the lead names (docs/threads/input.md).
set -u

mode=${1:-}
case "$mode" in
  --dry|--go) ;;
  *) echo "usage: $0 --dry | --go" >&2; exit 2 ;;
esac

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel 2>/dev/null) || { echo "input-look: not in the repository" >&2; exit 2; }
desk=${OSX360_DESK_SH:-}
if [ -z "$desk" ]; then
  for d in "$root/../coordination/xbox/desk.sh" "$root/../../coordination/xbox/desk.sh"; do
    [ -x "$d" ] && { desk=$d; break; }
  done
fi
[ -n "$desk" ] && [ -x "$desk" ] || { echo "input-look: desk.sh not found (set OSX360_DESK_SH)" >&2; exit 2; }

REMOTE=$(cat <<'EOF'
h=$(hostname -s 2>/dev/null); u=$(id -un 2>/dev/null)
red() { awk -v h="$h" -v u="$u" '{ if (length(h) >= 3) gsub(h, "<host>"); if (length(u) >= 3) gsub(u, "<user>"); print }' | grep -v -i serial; }
echo "## 1 system: Mac OS X $(sw_vers -productVersion), kernel $(uname -r); $(date '+%Y-%m-%d %H:%M:%S')"
uptime | red
echo "## 2 USB plane (ioreg -p IOUSB -l -w0), named keys only"
ioreg -p IOUSB -l -w0 | grep -E '\+-o |"(idVendor|idProduct|bcdDevice|bDeviceClass|bDeviceSubClass|bDeviceProtocol|bNumConfigurations|bMaxPacketSize0|Device Speed|locationID|PortNum|USB Address|USB Product Name|USB Vendor Name|Requested Power|Bus Power Available)" = ' | red
echo "## 3 USB devices, interfaces and the drivers on them (ioreg -c IOUSBInterface -l -w0; USB and HID nodes only)"
ioreg -c IOUSBInterface -l -w0 | grep -E '\+-o .*<class (IOUSB|IOHID|AppleUSB)|"(bInterfaceNumber|bInterfaceClass|bInterfaceSubClass|bInterfaceProtocol|bNumEndpoints|bConfigurationValue)" = ' | red
echo "## 4 HID devices (ioreg -c IOHIDDevice -l -w0; HID nodes only)"
ioreg -c IOHIDDevice -l -w0 | grep -E '\+-o .*<class (IOHID|IOUSBHID)|"(Product|Manufacturer|VendorID|ProductID|PrimaryUsagePage|PrimaryUsage|Transport|LocationID|VersionNumber)" = ' | red
echo "## 5 system_profiler SPUSBDataType, named lines only"
system_profiler SPUSBDataType 2>/dev/null | grep -E '^ *(USB( High-Speed)? Bus:|Host Controller (Location|Driver):|PCI Device ID:|Bus Number:|Product ID:|Vendor ID:|Version:|Speed:|Manufacturer:|Location ID:|Current (Available|Required) \(mA\):)|^        [^ ].*:$' | red
echo "## 6 USB and HID kexts loaded"
kextstat | awk 'NR > 1 && tolower($6) ~ /usb|hid|360|xbox|joy|game/ { print $1, $6, $7 }'
echo "## 7 controller drivers installed (none expected)"
ls /System/Library/Extensions /Library/Extensions 2>/dev/null | grep -i -E '360|xbox|joy|gamepad|wireless|controller' || echo "none"
echo "## 8 game input frameworks and the HID user-space plug-in"
ls /System/Library/Frameworks 2>/dev/null | grep -i -E 'sprocket|forcefeedback|iokit'
ls /System/Library/Extensions/IOHIDFamily.kext/Contents/PlugIns /System/Library/Extensions/IOUSBFamily.kext/Contents/PlugIns 2>/dev/null
echo "## 9 compiler on the Xbox"
ls -d /Developer/SDKs/* 2>/dev/null || echo "no /Developer/SDKs"
ls /usr/bin/gcc /usr/bin/gcc-4.0 /usr/bin/cc 2>/dev/null || echo "no gcc in /usr/bin"
echo "## 10 Quake 3 executables: joystick, HID and mouse names (counts)"
for f in "/Applications/Quake 3/"*.app/Contents/MacOS/*; do
  [ -f "$f" ] || continue
  echo "# ${f#/Applications/Quake 3/} $(wc -c < "$f" | tr -d ' ') bytes"
  grep -a -o -E 'in_joystick|joy_[a-z]+|j_(pitch|yaw|side|forward)|IOHIDDevice|IOCreatePlugInInterfaceForService|IOServiceMatching|InputSprocket|ISpInit|ISpStartup|SDL_Joystick[A-Za-z]*|CGGetLastMouseDelta' "$f" | sort | uniq -c
done
echo "## 11 what Apple's USB drivers match (IOClass, provider, class keys)"
for k in IOUSBHIDDriver IOUSBCompositeDriver; do
  p=/System/Library/Extensions/IOUSBFamily.kext/Contents/PlugIns/$k.kext/Contents/Info.plist
  [ -f "$p" ] || { echo "# $k: no plist"; continue; }
  echo "# $k"
  grep -A1 -E '<key>(IOClass|IOProviderClass|bDeviceClass|bDeviceSubClass|bInterfaceClass|bInterfaceSubClass)</key>' "$p" | sed -e 's/<[^>]*>/ /g' | tr -s ' \t' '  ' | grep -v '^ *-* *$' | paste -d ' ' - - | red
done
echo "## end"
EOF
)

# The desk, in the same command as the look (CLAUDE.md section 4).
st=$("$desk" status) || { echo "input-look: desk.sh status failed" >&2; exit 1; }
holder=$(printf '%s\n' "$st" | sed -n 's/^  thread=//p' | head -1)
quiet=$(printf '%s\n' "$st" | sed -n 's/^  quiet=//p' | head -1)
echo "## 0 desk: ${holder:-free}${holder:+ holds the Xbox}, quiet=${quiet:-no}"
if [ "$quiet" = yes ]; then
  echo "input-look: refused: '$holder' holds the Xbox with quiet=yes" >&2
  exit 1
fi

if [ "$mode" = --dry ]; then
  echo "## dry: the Xbox is not contacted. The look would run:"
  echo "timeout 60 ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 -n xbox \"\$REMOTE\""
  printf '%s\n' "$REMOTE"
  exit 0
fi

timeout 60 ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 -n xbox "$REMOTE" 2>&1 | grep -v -i serial
rc=${PIPESTATUS[0]}
echo "## ssh exit $rc"
exit "$rc"
