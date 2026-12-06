/* SPDX-License-Identifier: MIT */
#ifndef DP_MOCK_PSP_KERNEL_H
#define DP_MOCK_PSP_KERNEL_H
#include "dp_mock_handheld.h"
#ifndef PSP_MODULE_INFO
#define PSP_MODULE_INFO(name, attr, major, minor)
#define PSP_MAIN_THREAD_ATTR(attr)
#define PSP_HEAP_SIZE_KB(kb)
#endif
#define THREAD_ATTR_USER 0x80000000u
#define THREAD_ATTR_VFPU 0x00004000u
#ifndef SceUID
typedef int SceUID;
#endif
typedef uint32_t SceSize;
static inline void sceKernelDcacheWritebackRange(const void *p, unsigned int size) { (void)p; (void)size; }
static inline void sceKernelExitGame(void) {}
static inline int sceKernelCreateCallback(const char *name, int (*cb)(int, int, void *), void *arg) { (void)name; (void)cb; (void)arg; return 1; }
static inline int sceKernelRegisterExitCallback(int cbid) { (void)cbid; return 0; }
static inline int sceKernelCreateThread(const char *name, int (*entry)(SceSize, void *), int prio, int stack, int attr, void *opt) {
  (void)name; (void)entry; (void)prio; (void)stack; (void)attr; (void)opt; return 1;
}
static inline int sceKernelStartThread(int thid, SceSize arglen, void *argp) { (void)thid; (void)arglen; (void)argp; return 0; }
static inline void sceKernelSleepThreadCB(void) {}
#endif
