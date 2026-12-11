#!/usr/bin/env bash
# parse_rpt.sh <design-name> <csynth.rpt>
# Reads the hierarchical summary table of an HLS csynth.rpt (the file next to
# calcDistancesHW_csynth.rpt) and prints one CSV line:
#   design,latency_cycles,latency_us,timing_issue,slack_ns,BRAM_18K,DSP,FF,LUT,loops
# "loops" lists every loop as name:II=<interval>,lat=<cycles>; "-" II = not pipelined.
name=$1; rpt=$2
awk -v name="$name" '
function t(s) { gsub(/^ +| +$/, "", s); return s }
function n(s) { s = t(s); sub(/ .*/, "", s); return s }          # "74 (17%)" -> 74
/^\|\+ calcDistancesHW / && !top {
	split($0, a, "|"); top = 1
	issue = t(a[3]); lat = t(a[9]); ns = t(a[10]); slack = t(a[11])
	bram = n(a[12]); dsp = n(a[13]); ff = n(a[14]); lut = n(a[15])
}
/^\| +o / {
	split($0, a, "|"); ln = t(a[2]); sub(/^o /, "", ln)
	loops = loops (loops ? " " : "") ln ":II=" t(a[6]) ",lat=" t(a[9])
}
END {
	us = (ns + 0) / 1000.0
	if (issue == "-") issue = "none"
	printf "%s,%s,%.1f,%s,%s,%s,%s,%s,%s,\"%s\"\n", name, lat, us, issue, slack, bram, dsp, ff, lut, loops
}' "$rpt"
