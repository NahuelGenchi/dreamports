/* SPDX-License-Identifier: MIT */
#ifndef DP_MOCK_VITA_PROCESSMGR_H
#define DP_MOCK_VITA_PROCESSMGR_H
static inline int sceKernelExitProcess(int res) { (void)res; return 0; }
#endif
