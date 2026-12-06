/* SPDX-License-Identifier: MIT */
#ifndef DP_MOCK_VITA_SYSMEM_H
#define DP_MOCK_VITA_SYSMEM_H
#include <stdlib.h>
typedef int SceUID;
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW 0
static void *dp_mock_vita_blocks[8];
static inline SceUID sceKernelAllocMemBlock(const char *name, int type, int size, void *opt) {
  (void)name; (void)type; (void)opt;
  for (int i = 1; i < 8; i++) {
    if (!dp_mock_vita_blocks[i]) {
      dp_mock_vita_blocks[i] = calloc(1u, (size_t)size);
      return dp_mock_vita_blocks[i] ? i : -1;
    }
  }
  return -1;
}
static inline int sceKernelGetMemBlockBase(SceUID uid, void **basep) {
  if (uid <= 0 || uid >= 8 || !dp_mock_vita_blocks[uid]) return -1;
  *basep = dp_mock_vita_blocks[uid];
  return 0;
}
static inline int sceKernelFreeMemBlock(SceUID uid) {
  if (uid > 0 && uid < 8) { free(dp_mock_vita_blocks[uid]); dp_mock_vita_blocks[uid] = NULL; }
  return 0;
}
#endif
