# build_sw.py -- Vitis Unified (Python API) flow for one design: platform component
# from the .xsa, then one application component per host optimisation level.
# Usage (from lab/Lab5):
#   vitis -s scripts/build_sw.py <design> <O-levels...>      e.g.  q2_fixed O0 O1 O2 O3
# Workspace: C:/l5/ws_<design> (one per design: a Vitis server keeps its workspace locked
# for a while after the script ends). Each app is <design>_O<n>; its ELF ends up in
#   C:/l5/ws_<design>/<design>_O<n>/build/<design>_O<n>.elf
# and, together with the bitstream and init files, in build/lab/<design>/ (see the end).
import os
import shutil
import sys

import vitis

LAB5 = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
design = sys.argv[1]
levels = sys.argv[2:] or ["O0"]
ws = "C:/l5/ws_" + design   # short path: Windows 260-char limit
xsa = "C:/l5/%s/%s.xsa" % (design, design)
host = os.path.join(LAB5, "host")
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

out = os.path.join(LAB5, "build", "lab", design)
os.makedirs(out, exist_ok=True)

# Application components: host/main.cpp + dataset.h + calcDist.h, one per -O level
for lvl in levels:
    name = "%s_%s" % (design, lvl)
    if os.path.isdir(os.path.join(ws, name)):
        client.delete_component(name=name)
    app = client.create_app_component(name=name, platform=xpfm, domain=domain)
    app.import_files(from_loc=host, files=["main.cpp", "dataset.h", "calcDist.h"], dest_dir_in_cmp="src")
    app.set_app_config(key="USER_COMPILE_OPTIMIZATION_LEVEL", values="-" + lvl)
    app.build()
    elf = os.path.join(ws, name, "build", name + ".elf")
    shutil.copy(elf, os.path.join(out, name + ".elf"))
    print("RESULT built", elf)

# Files the lab run script needs: bitstream and PS init script from the platform's hw folder
hw = os.path.join(plat_dir, "export", plat_name, "hw")
for root, _, files in os.walk(plat_dir):
    for f in files:
        if f.endswith(".bit") or f == "psu_init.tcl":
            shutil.copy(os.path.join(root, f), os.path.join(out, "design.bit" if f.endswith(".bit") else f))
print("RESULT lab files in", out, sorted(os.listdir(out)))
vitis.dispose()
