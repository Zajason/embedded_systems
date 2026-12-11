# build_hw.tcl -- Vivado batch flow for one design (the "Platform Generation" steps of
# the assignment, scripted). Usage:
#   vivado -mode batch -source build_hw.tcl -tclargs <design> <hls_ip_repo> <pl0_mhz> <out_dir>
# <hls_ip_repo> is the packaged HLS IP folder (<design>/build/hls/impl).
# Produces <out_dir>/<design>.xsa (with bitstream) and timing/utilisation reports.

lassign $argv design ip_repo mhz out_dir
set proj_dir $out_dir/v
file mkdir $out_dir

# 1. RTL project for the AUP-ZU3 4GB board (needs the board files, see Vivado_init.tcl)
create_project p $proj_dir -part xczu3eg-sfvc784-2-e -force
set_property board_part realdigital.org:aup-zu3-4gb:part0:1.0 [current_project]

# 2. HLS IP repository (Tools > Settings > IP > Repository)
set_property ip_repo_paths [list $ip_repo] [current_project]
update_ip_catalog

# 3. Block design: Zynq UltraScale+ MPSoC with the board preset
create_bd_design design_1
set ps [create_bd_cell -type ip -vlnv xilinx.com:ip:zynq_ultra_ps_e zynq_ultra_ps_e_0]
apply_bd_automation -rule xilinx.com:bd_rule:zynq_ultra_ps_e -config {apply_board_preset "1"} $ps

# PS-PL interfaces: only AXI HPM0 FPD (master) and AXI HP0 FPD (slave); PL0 clock = HLS clock
set_property -dict [list \
	CONFIG.PSU__USE__M_AXI_GP0 {1} \
	CONFIG.PSU__USE__M_AXI_GP1 {0} \
	CONFIG.PSU__USE__M_AXI_GP2 {0} \
	CONFIG.PSU__USE__S_AXI_GP2 {1} \
	CONFIG.PSU__SAXIGP2__DATA_WIDTH {128} \
	CONFIG.PSU__FPGA_PL0_ENABLE {1} \
	CONFIG.PSU__CRL_APB__PL0_REF_CTRL__FREQMHZ $mhz \
	CONFIG.PSU__USE__IRQ0 {1} \
] $ps

# 4. The HLS accelerator, 128-bit m_axi data width
set acc [create_bd_cell -type ip -vlnv xilinx.com:hls:calcDistancesHW:1.0 calcDistancesHW_0]
set_property CONFIG.C_M_AXI_GMEM_DATA_WIDTH {128} $acc

# 5. Connection automation (control port on HPM0, memory port on HP0, clocks, resets)
apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config [list \
	Clk_master {Auto} Clk_slave {Auto} Clk_xbar {Auto} \
	Master {/zynq_ultra_ps_e_0/M_AXI_HPM0_FPD} Slave {/calcDistancesHW_0/s_axi_control} \
	ddr_seg {Auto} intc_ip {New AXI SmartConnect} master_apm {0}] \
	[get_bd_intf_pins calcDistancesHW_0/s_axi_control]
apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config [list \
	Clk_master {Auto} Clk_slave {Auto} Clk_xbar {Auto} \
	Master {/calcDistancesHW_0/m_axi_gmem} Slave {/zynq_ultra_ps_e_0/S_AXI_HP0_FPD} \
	ddr_seg {Auto} intc_ip {New AXI SmartConnect} master_apm {0}] \
	[get_bd_intf_pins zynq_ultra_ps_e_0/S_AXI_HP0_FPD]
connect_bd_net [get_bd_pins calcDistancesHW_0/interrupt] [get_bd_pins zynq_ultra_ps_e_0/pl_ps_irq0]
assign_bd_address

validate_bd_design
save_bd_design

# 6. HDL wrapper (let Vivado manage), synthesis, implementation, bitstream
set bd_file [get_files design_1.bd]
make_wrapper -files $bd_file -top
add_files -norecurse [file join [file dirname $bd_file] hdl design_1_wrapper.v]
set_property top design_1_wrapper [current_fileset]
update_compile_order -fileset sources_1

launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
if {[get_property PROGRESS [get_runs impl_1]] != "100%"} {
	puts "ERROR: implementation of $design failed"
	exit 1
}

# 7. Reports + Export Hardware with bitstream (.xsa)
open_run impl_1
report_timing_summary -file $out_dir/${design}_timing.rpt
report_utilization    -file $out_dir/${design}_utilization.rpt
set wns [get_property SLACK [get_timing_paths -max_paths 1 -nworst 1 -setup]]
puts "RESULT $design WNS=$wns ns at $mhz MHz"
write_hw_platform -fixed -include_bit -force -file $out_dir/${design}.xsa
puts "RESULT $design XSA=$out_dir/${design}.xsa"
