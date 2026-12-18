#!/usr/bin/env bash
# bind_op_summary.sh <csynth.rpt>  -- Exercise 1D: summarise the "Bind Op Report" section.
# Groups the bound operations by module, operation and implementation, and prints how many
# instances of each there are and how many DSPs they use (sorted by DSPs).
rpt=$1
awk '
/^== Bind Op Report/ {on=1; next}
on && /^== / {on=0}
on && /^\|/ {
	n = split($0, a, "|"); for (i = 1; i <= n; i++) { gsub(/^ +| +$/, "", a[i]) }
	name = a[2]; dsp = a[3]; op = a[6]; impl = a[7]
	if (name ~ /^\+ /) { mod = name; sub(/^\+ /, "", mod); next }
	if (op == "" || op == "Op") next
	k = mod "|" op "|" impl; cnt[k]++; d[k] += (dsp ~ /^[0-9]+$/ ? dsp : 0)
}
END {
	printf "%-45s %-8s %-22s %6s %5s\n", "module", "op", "impl", "count", "DSP"
	for (k in cnt) { split(k, b, "|"); printf "%-45s %-8s %-22s %6d %5d\n", b[1], b[2], b[3], cnt[k], d[k] }
}' "$rpt" | (read h; echo "$h"; sort -k5,5nr -k4,4nr)
