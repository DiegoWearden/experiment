//
//  kern_proc_monitor.cpp
//  Lilu
//
//  Proc Info Internal Monitor - Hooks proc_info_internal calls
//

#include <Headers/kern_config.hpp>
#include <Headers/kern_patcher.hpp>
#include <Headers/kern_util.hpp>
#include <Headers/kern_api.hpp>

#include <IOKit/IOLib.h>
#include <mach/mach_types.h>
#include <sys/proc.h>

// Forward declarations for kernel-private proc APIs
#ifndef HAVE_PROC_DECLS
#define HAVE_PROC_DECLS 1
struct proc;
typedef struct proc* proc_t;
extern proc_t current_proc(void);
extern pid_t proc_pid(proc_t);
extern void proc_name(int pid, char *buf, int size);
#endif

// Function pointer type for the original proc_info_internal
typedef int (*proc_info_internal_t)(int32_t callnum, int32_t pid, uint32_t flavor, uint64_t arg, user_addr_t buffer, int32_t buffersize);

// Global state for proc monitoring
static proc_info_internal_t orgProcInfoInternal = nullptr;
static bool procMonitorEnabled = false;
static IOLock *procMonitorLock = nullptr;

// Boot argument to enable proc monitoring
static const char *bootargProcMonitor = "procmonitor";

// Our hook function that replaces proc_info_internal
static int hookedProcInfoInternal(int32_t callnum, int32_t pid, uint32_t flavor, uint64_t arg, user_addr_t buffer, int32_t buffersize) {
    // Gather caller info safely
    proc_t p = current_proc();
    pid_t selfpid = p ? proc_pid(p) : -1;
    char pname[64] = {0};
    if (p && selfpid > 0) {
        proc_name(selfpid, pname, sizeof(pname));
    }

    // Log the proc_info_internal call
    IOLog("[LILU_PROC_MONITOR] %s (pid=%d) -> proc_info_internal(callnum=%d, target_pid=%d, flavor=%u, arg=%llu, buflen=%d)\n",
          pname[0] ? pname : "unknown", selfpid, callnum, pid, flavor, (unsigned long long)arg, buffersize);

    int result = 0;
    
    // Call the original function
    if (orgProcInfoInternal) {
        result = orgProcInfoInternal(callnum, pid, flavor, arg, buffer, buffersize);
    }

    // Log the result
    IOLog("[LILU_PROC_MONITOR] proc_info_internal returned %d\n", result);
    
    return result;
}

// Initialize proc monitoring
static bool initProcMonitor(KernelPatcher &patcher) {
    // Check if proc monitoring is enabled via boot arg
    if (!checkKernelArgument(bootargProcMonitor)) {
        DBGLOG("proc", "proc monitoring disabled (use procmonitor=1 to enable)");
        return true; // Not an error, just disabled
    }

    SYSLOG("proc", "initializing proc_info_internal monitoring");

    // Allocate lock for thread safety
    procMonitorLock = IOLockAlloc();
    if (!procMonitorLock) {
        SYSLOG("proc", "failed to allocate proc monitor lock");
        return false;
    }

    // Try to find and hook proc_info_internal
    auto procInfoInternalAddr = patcher.solveSymbol(KernelPatcher::KernelID, "_proc_info_internal");
    if (!procInfoInternalAddr) {
        SYSLOG("proc", "failed to find proc_info_internal symbol");
        IOLockFree(procMonitorLock);
        procMonitorLock = nullptr;
        return false;
    }

    SYSLOG("proc", "found proc_info_internal at 0x%llx", (unsigned long long)procInfoInternalAddr);

    // Set up the hook using Lilu's routing system
    KernelPatcher::RouteRequest request {
        "_proc_info_internal",
        reinterpret_cast<mach_vm_address_t>(hookedProcInfoInternal),
        reinterpret_cast<mach_vm_address_t *>(&orgProcInfoInternal)
    };

    if (!patcher.routeMultiple(KernelPatcher::KernelID, &request, 1, 0, 0, true, false)) {
        SYSLOG("proc", "failed to hook proc_info_internal");
        IOLockFree(procMonitorLock);
        procMonitorLock = nullptr;
        return false;
    }

    procMonitorEnabled = true;
    SYSLOG("proc", "proc_info_internal monitoring enabled successfully");
    return true;
}

// Cleanup proc monitoring
static void deinitProcMonitor() {
    if (procMonitorLock) {
        IOLockFree(procMonitorLock);
        procMonitorLock = nullptr;
    }
    procMonitorEnabled = false;
    orgProcInfoInternal = nullptr;
}

// Integration point with main Lilu initialization
namespace ProcMonitor {
    bool init(KernelPatcher &patcher) {
        return initProcMonitor(patcher);
    }
    
    void deinit() {
        deinitProcMonitor();
    }
}