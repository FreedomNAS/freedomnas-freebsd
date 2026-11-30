Load ROM devices (romd) into the guest as well, and give the PCI
passthrough device (nvmm-pt.c, from freebsd-nvmm) the NVMM machine.

--- target/i386/nvmm/nvmm-all.c.orig
+++ target/i386/nvmm/nvmm-all.c
@@ -28,6 +28,7 @@
 #include "strings.h"
 
 #include "nvmm-accel-ops.h"
+#include "nvmm-pt.h"
 
 #include <nvmm.h>
 
@@ -58,6 +59,12 @@
 get_nvmm_mach(void)
 {
     return &qemu_mach.mach;
+}
+
+struct nvmm_machine *
+nvmm_pt_machine(void)
+{
+    return get_nvmm_mach();
 }
 
 /* -------------------------------------------------------------------------- */
@@ -1060,8 +1067,9 @@
     ram_addr_t size = int128_get64(section->size);
     unsigned int delta;
     uintptr_t hva;
+    bool romd = memory_region_is_romd(mr);
 
-    if (!memory_region_is_ram(mr)) {
+    if (!memory_region_is_ram(mr) && !romd) {
         return;
     }
 
@@ -1082,7 +1090,7 @@
         section->offset_within_region + delta;
 
     nvmm_update_mapping(start_pa, size, hva, add,
-        memory_region_is_rom(mr), mr->name);
+        memory_region_is_rom(mr) || romd, mr->name);
 }
 
 static void
