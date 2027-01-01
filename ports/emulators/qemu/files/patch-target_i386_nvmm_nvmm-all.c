Load ROM devices (romd) into the guest as well, give the PCI passthrough
device (nvmm-pt.c, from freebsd-nvmm) the NVMM machine, and let libnvmm
emulate the hardware task switches Intel CPUs exit on.

--- target/i386/nvmm/nvmm-all.c.orig
+++ target/i386/nvmm/nvmm-all.c
@@ -28,6 +28,7 @@
 #include "strings.h"
 
 #include "nvmm-accel-ops.h"
+#include "nvmm-pt.h"
 
 #include <nvmm.h>
 
@@ -60,6 +61,12 @@
     return &qemu_mach.mach;
 }
 
+struct nvmm_machine *
+nvmm_pt_machine(void)
+{
+    return get_nvmm_mach();
+}
+
 /* -------------------------------------------------------------------------- */
 
 static void
@@ -680,6 +687,32 @@
     return nvmm_vcpu_inject(mach, vcpu);
 }
 
+#ifdef NVMM_VCPU_EXIT_TASK_SWITCH
+static int
+nvmm_handle_task_switch(struct nvmm_machine *mach, CPUState *cpu,
+    struct nvmm_vcpu_exit *exit)
+{
+    AccelCPUState *qcpu = cpu->accel;
+
+    if (nvmm_assist_task_switch(mach, &qcpu->vcpu) == -1) {
+        error_report("NVMM: Task switch failed [tss=0x%x, reason=%u]: %s",
+            exit->u.task_switch.selector, exit->u.task_switch.reason,
+            strerror(errno));
+        return -1;
+    }
+
+    /* RFLAGS and the interrupt shadow are now the new task's. */
+    nvmm_vcpu_post_run(cpu, exit);
+    if (exit->exitstate.evt_pending) {
+        /* Keep the injected fault: no interrupt may replace it. */
+        qcpu->int_shadow = true;
+        qcpu->nmi_window_exit = true;
+    }
+
+    return 0;
+}
+#endif
+
 static int
 nvmm_vcpu_loop(CPUState *cpu)
 {
@@ -807,6 +840,11 @@
         case NVMM_VCPU_EXIT_MWAIT:
             ret = nvmm_inject_ud(mach, vcpu);
             break;
+#ifdef NVMM_VCPU_EXIT_TASK_SWITCH
+        case NVMM_VCPU_EXIT_TASK_SWITCH:
+            ret = nvmm_handle_task_switch(mach, cpu, exit);
+            break;
+#endif
         default:
             error_report("NVMM: Unexpected VM exit code 0x%lx [hw=0x%lx]",
                 exit->reason, exit->u.inv.hwcode);
@@ -1060,8 +1098,9 @@
     ram_addr_t size = int128_get64(section->size);
     unsigned int delta;
     uintptr_t hva;
+    bool romd = memory_region_is_romd(mr);
 
-    if (!memory_region_is_ram(mr)) {
+    if (!memory_region_is_ram(mr) && !romd) {
         return;
     }
 
@@ -1082,7 +1121,7 @@
         section->offset_within_region + delta;
 
     nvmm_update_mapping(start_pa, size, hva, add,
-        memory_region_is_rom(mr), mr->name);
+        memory_region_is_rom(mr) || romd, mr->name);
 }
 
 static void
