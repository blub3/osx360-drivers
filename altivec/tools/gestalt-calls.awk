# prints the Gestalt selector (from lis/ori|addi into r3 before the call) and each sysctl call site, by function
function hx(s,   v, i) { s = tolower(s); sub(/^0x/, "", s); v = 0
  for (i = 1; i <= length(s); i++) v = v * 16 + index("0123456789abcdef", substr(s, i, 1)) - 1; return v }
BEGIN { FS = "\t" }
/^[^0-9\t].*:$/ { fn = $0; hi = -1; lo = 0; next }
NF >= 3 {
  m = $2; o = $3
  if (m == "lis" && o ~ /^r3,/) { split(o, a, ","); hi = hx(a[2]); lo = 0 }
  else if ((m == "ori" || m == "addi") && o ~ /^r3,r3,/) { split(o, a, ","); lo = hx(a[3]); if (m == "addi" && lo >= 32768) lo -= 65536 }
  if ($0 ~ /_Gestalt$/) {
    if (hi >= 0) { v = hi * 65536 + lo; if (v < 0) v += 4294967296
      s = sprintf("%c%c%c%c", int(v / 16777216) % 256, int(v / 65536) % 256, int(v / 256) % 256, v % 256) }
    else s = "(selector not from lis/ori)"
    print "GESTALT", s, fn }
  if ($0 ~ /_sysctl$/ || $0 ~ /_sysctlbyname$/) print "SYSCTL", fn
}
