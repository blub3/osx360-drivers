# qd0-remote.sh: the Xbox half of tools/qd0-look.sh. Run by "sudo /bin/sh -s" on the Xbox; reads only.
# It prints the boot time, then every crash log as "=== FILE <n> <basename>" and its text, then "=== END <n>".
# The cuts happen here, before anything leaves the Xbox: the "Host Name:" line goes, every /Users/<name> becomes
# /Users/U, /var/root becomes /var/U, and every account name found in /Users becomes U.
# ROOT (empty on the Xbox) lets the dry run point it at a fake tree.
R=${ROOT:-}
E="-e '/^Host Name:/d' -e 's#/Users/[^/ ]*#/Users/U#g' -e 's#/var/root#/var/U#g'"
for u in $(ls "$R/Users" 2>/dev/null); do
	case "$u" in
	Shared|.*|*[!A-Za-z0-9._-]*) continue ;;
	esac
	E="$E -e 's/$u/U/g'"
done
echo "=== BOOT $(sysctl -n kern.boottime 2>/dev/null)"
n=0
for f in "$R"/Library/Logs/CrashReporter/*.crash.log "$R"/Users/*/Library/Logs/CrashReporter/*.crash.log \
	"$R"/var/root/Library/Logs/CrashReporter/*.crash.log; do
	[ -f "$f" ] || continue
	n=$((n + 1))
	echo "=== FILE $n $(basename "$f" | eval "sed $E")"
	eval "sed $E \"\$f\""
	echo
done
echo "=== END $n"
