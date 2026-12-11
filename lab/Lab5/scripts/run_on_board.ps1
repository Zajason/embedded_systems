# run_on_board.ps1 -- run prebuilt Lab 5 apps on the AUP-ZU3 and save the UART output.
#
#   .\scripts\run_on_board.ps1                          # every run in the default list
#   .\scripts\run_on_board.ps1 -Runs q2_fixed_O0        # one run
#   .\scripts\run_on_board.ps1 -Com COM5                # choose the serial port
#
# For each run <design>_<Olevel> it opens the board's UART (115200 8N1), programs the
# board over JTAG with xsdb (scripts/run_board.tcl: bitstream + PS init + ELF), records
# everything the app prints until the "Correct = ..." line, and saves it to
#   results/board/<design>_<Olevel>.txt
# and one summary row per run to results/board_summary.csv.
# Needs the files made by scripts/build_sw.py in build/lab/<design>/.
param(
	[string[]]$Runs = @(
		'q1_baseline_O0', 'q1_optimized_O0', 'q2_fixed_O0', 'q4_O0',
		'q2_fixed_O1', 'q2_fixed_O2', 'q2_fixed_O3',
		'q4_O1', 'q4_O2', 'q4_O3'),
	[string]$Com = '',
	[int]$TimeoutSec = 180
)
$ErrorActionPreference = 'Stop'
$Lab5 = Split-Path -Parent $PSScriptRoot
$Xsdb = 'C:\AMDDesignTools\2026.2\Vitis\bin\xsdb.bat'
$OutDir = Join-Path $Lab5 'results\board'
New-Item -ItemType Directory -Force $OutDir | Out-Null
$Summary = Join-Path $Lab5 'results\board_summary.csv'
if (-not (Test-Path $Summary)) {
	'run,date,sw_total_us,sw_per_call_us,hw_total_us,hw_per_call_us,speedup,correct' | Out-File -Encoding ascii $Summary
}

# --- serial port: given, or the only one present, or ask
if (-not $Com) {
	$ports = [System.IO.Ports.SerialPort]::GetPortNames() | Sort-Object -Unique
	Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '\(COM\d+\)' } |
		ForEach-Object { Write-Host "  found: $($_.Name)" }
	if ($ports.Count -eq 1) { $Com = $ports[0] }
	else { throw "Several or no serial ports ($($ports -join ', ')). Run again with -Com COMx (see Device Manager > Ports)." }
}
Write-Host "UART: $Com @ 115200"

foreach ($run in $Runs) {
	if ($run -notmatch '^(.+)_(O[0-3])$') { throw "Bad run name $run (expected <design>_O<n>)" }
	$design = $Matches[1]
	$dir = Join-Path $Lab5 "build\lab\$design"
	$bit = Join-Path $dir 'design.bit'
	$init = Join-Path $dir 'psu_init.tcl'
	$elf = Join-Path $dir "$run.elf"
	foreach ($f in @($bit, $init, $elf)) { if (-not (Test-Path $f)) { throw "Missing $f - build it first (scripts/build_sw.py)" } }

	Write-Host "`n=== $run ==="
	$port = New-Object System.IO.Ports.SerialPort $Com, 115200, 'None', 8, 'One'
	$port.ReadTimeout = 200
	$port.Open()
	$port.DiscardInBuffer()
	$text = New-Object System.Text.StringBuilder
	try {
		# program + start (xsdb exits once the app is running; the app keeps printing)
		$tcl = Join-Path $PSScriptRoot 'run_board.tcl'
		$xsdbLog = Join-Path $OutDir "$run.xsdb.log"
		$p = Start-Process -FilePath $Xsdb -ArgumentList @("`"$tcl`"", "`"$bit`"", "`"$init`"", "`"$elf`"") `
			-NoNewWindow -PassThru -RedirectStandardOutput $xsdbLog
		$deadline = (Get-Date).AddSeconds($TimeoutSec)
		while ((Get-Date) -lt $deadline) {
			$chunk = $port.ReadExisting()
			if ($chunk) { [void]$text.Append($chunk); Write-Host -NoNewline $chunk }
			if ($text.ToString() -match 'Correct = \d+, Score = [0-9.]+\s*\r?\n') { break }
			Start-Sleep -Milliseconds 100
		}
		$p.WaitForExit(30000) | Out-Null
	} finally { $port.Close() }

	$out = $text.ToString()
	$file = Join-Path $OutDir "$run.txt"
	"# $run  $(Get-Date -Format s)  ($Com)`r`n$out" | Out-File -Encoding utf8 $file
	if ($out -notmatch 'Correct =') {
		Write-Warning "$run : no complete output within $TimeoutSec s (saved what arrived to $file; xsdb log: $xsdbLog)"
		continue
	}
	$num = { param($re) if ($out -match $re) { $Matches[1] } else { '' } }
	$row = @($run, (Get-Date -Format s),
		(& $num 'SW total: ([0-9.]+) us'), (& $num 'SW total: [0-9.]+ us\s+\(([0-9.]+) us per call'),
		(& $num 'HW total: ([0-9.]+) us'), (& $num 'HW total: [0-9.]+ us\s+\(([0-9.]+) us per call'),
		(& $num 'Speedup : ([0-9.]+)x'), (& $num 'Correct = (\d+)')) -join ','
	$row | Out-File -Encoding ascii -Append $Summary
	Write-Host "`nsaved $file"
}
Write-Host "`nSummary: $Summary"
Get-Content $Summary
