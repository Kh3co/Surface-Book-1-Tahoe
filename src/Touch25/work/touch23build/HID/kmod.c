#include <mach/mach_types.h>
extern kern_return_t _start(kmod_info_t *, void *);
extern kern_return_t _stop(kmod_info_t *, void *);
KMOD_EXPLICIT_DECL(com.xavier.BigSurfaceHIDDriver,"1.0.0",_start,_stop)
kmod_start_func_t *_realmain = 0;
kmod_stop_func_t *_antimain = 0;
__private_extern__ int _kext_apple_cc = 0;

