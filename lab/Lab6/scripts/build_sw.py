# build_sw.py -- Vitis Unified (Python API) flow for one design: platform component from
# the .xsa, then one application component per host optimisation level (Exercise 1B: -O2,
# 1E: -O3). Usage (from lab/Lab6):
#   vitis -s scripts/build_sw.py <design> <O-levels...>      e.g.  ex1_optimized O2 O3
# Workspace: C:/l6/ws_<design> (one per design: a Vitis server keeps its workspace locked for
# a while after the script ends). Apps are <design>_O<n>. The application sources are the
# given sw/src files (main.cpp, sw_reference.h, software_weight_definitions.h, dataset.h)
# plus xforward_propagation_hw.h, the register map from the packaged HLS IP's driver.
# ELF, bitstream and psu_init.tcl end up in build/lab/<design>/ for scripts/run_on_board.ps1.
import os
import shutil
import sys

import vitis

LAB6 = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
design = sys.argv[1]
levels = sys.argv[2:] or ["O2"]
ws = "C:/l6/ws_" + design   # short path: Windows 260-char limit
xsa = "C:/l6/%s/%s.xsa" % (design, design)
host = os.path.join(LAB6, "HLS_Lab_6_Material", "LAB6_HLS_GAN", "sw", "src")
drv = os.path.join(LAB6, design, "build", "hls", "hls", "impl", "ip", "drivers", "forward_propagation_v1_0", "src")
plat_name = design + "_platform"
domain = "standalone_psu_cortexa53_0"

os.makedirs(ws, exist_ok=True)
client = vitis.create_client()
client.set_workspace(path=ws)

# Platform component: Hardware Design flow, standalone on psu_cortexa53_0, 64-bit
plat_dir = os.path.join(ws, plat_name)
if os.path.isdir(plat_dir):
    client.delete_component(name=plat_name)
plat = client.create_platform_component(name=plat_name, hw_design=xsa, os="standalone",
                                        cpu="psu_cortexa53_0", domain_name=domain)
plat.build()
xpfm = os.path.join(plat_dir, "export", plat_name, plat_name + ".xpfm")

out = os.path.join(LAB6, "build", "lab", design)
os.makedirs(out, exist_ok=True)

for lvl in levels:
    name = "%s_%s" % (design, lvl)
    if os.path.isdir(os.path.join(ws, name)):
        client.delete_component(name=name)
    app = client.create_app_component(name=name, platform=xpfm, domain=domain)
    app.import_files(from_loc=host, files=["main.cpp", "sw_reference.h", "software_weight_definitions.h", "dataset.h"],
                     dest_dir_in_cmp="src")
    app.import_files(from_loc=drv, files=["xforward_propagation_hw.h"], dest_dir_in_cmp="src")
    app.set_app_config(key="USER_COMPILE_OPTIMIZATION_LEVEL", values="-" + lvl)
    app.build()
    elf = os.path.join(ws, name, "build", name + ".elf")
    shutil.copy(elf, os.path.join(out, name + ".elf"))
    print("RESULT built", elf)

for root, _, files in os.walk(plat_dir):
    for f in files:
        if f.endswith(".bit") or f == "psu_init.tcl":
            shutil.copy(os.path.join(root, f), os.path.join(out, "design.bit" if f.endswith(".bit") else f))
print("RESULT lab files in", out, sorted(os.listdir(out)))
vitis.dispose()
