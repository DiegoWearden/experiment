//
//  kern_proc_monitor.hpp
//  Lilu
//
//  Proc Info Internal Monitor - Header file
//

#ifndef kern_proc_monitor_hpp
#define kern_proc_monitor_hpp

#include <Headers/kern_patcher.hpp>

namespace ProcMonitor {
    /**
     * Initialize proc_info_internal monitoring
     * @param patcher KernelPatcher instance for symbol resolution and hooking
     * @return true on success, false on failure
     */
    bool init(KernelPatcher &patcher);
    
    /**
     * Cleanup proc monitoring resources
     */
    void deinit();
}

#endif /* kern_proc_monitor_hpp */