# run_board.tcl -- program the AUP-ZU3 over JTAG and start one application.
# Same steps as Vitis' "Run" for a standalone A53 app: reset, program the PL,
# initialise the PS (clocks, DDR, PS-PL bridges), download the ELF, run.
# Usage: xsdb run_board.tcl <design.bit> <psu_init.tcl> <app.elf>
lassign $argv bit psu_init elf

connect
puts "JTAG targets:"; puts [targets]

targets -set -nocase -filter {name =~ "*PSU*"}
rst -system
after 1000

# program the PL with the bitstream
targets -set -nocase -filter {name =~ "*PL*"}
fpga -file $bit

# PS initialisation (generated from the board preset in the .xsa)
targets -set -nocase -filter {name =~ "*PSU*"}
source $psu_init
psu_init
after 1000
psu_ps_pl_isolation_removal
after 1000
psu_ps_pl_reset_config
catch {psu_protection}

# load and start the application on A53 core 0
targets -set -nocase -filter {name =~ "*A53*#0"}
rst -processor
dow $elf
after 500
con
puts "RUNNING $elf"
after 1000
disconnect
