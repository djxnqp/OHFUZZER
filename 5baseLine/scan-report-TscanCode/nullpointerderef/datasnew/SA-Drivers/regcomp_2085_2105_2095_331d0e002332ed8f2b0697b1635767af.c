#include "my_fuzz.h"
#include "los_task.h"
#include <string.h>
#include "los_ramfs.h"
#include "cJSON.h"
#include <unistd.h>
#include <crypt.h>
#include <wchar.h>
#include "los_memory.h"
#include "los_sys.h"

#define COVERAGE_DATA_BASE 0xE0000

uint32_t FUZZ_INPUT_SIZE;

typedef struct {
    int s1;
    int num_tags;
    int *tags;
    int set1_size;
    int set2_size;
} FuzzInput;

__attribute__((no_instrument_function))
void print_memory_pool_info(VOID *pool, const char *pool_name)
{
UINT32 ret;
LOS_MEM_POOL_STATUS status = {0};

if (pool == NULL) {
    pool = m_aucSysMem0; 
}

ret = LOS_MemInfoGet(pool, &status);
if (ret != LOS_OK) {
    printf("Get memory info failed for pool %s\n", pool_name);
    return;
}

printf("=== Memory Pool: %s ===\n", pool_name);
printf("Total Used Size:    %u bytes\n", status.uwTotalUsedSize);
printf("Total Free Size:    %u bytes\n", status.uwTotalFreeSize);
printf("Max Free Node Size: %u bytes\n", status.uwMaxFreeNodeSize);
printf("Used Node Number:   %u\n", status.uwUsedNodeNum);
printf("Free Node Number:   %u\n", status.uwFreeNodeNum);

UINT32 totalSize = status.uwTotalUsedSize + status.uwTotalFreeSize;
if (totalSize > 0) {
    printf("Memory Usage:       %.2f%%\n", 
        (float)status.uwTotalUsedSize * 100 / totalSize);
}

#ifdef LOSCFG_MEM_TASK_STAT
printf("Usage Water Line:   %u bytes\n", status.uwUsageWaterLine);
#endif
printf("\n");
}

typedef struct {
    int *tags;
    int position;
    int code_min;
    int code_max;
} TagSet;

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.s1 == 0 && temp.num_tags == 0)
    {
        return 0;
    }

    TagSet *set1 = (TagSet *)LOS_MemAlloc(m_aucSysMem0, sizeof(TagSet) * temp.set1_size);
    TagSet *set2 = (TagSet *)LOS_MemAlloc(m_aucSysMem0, sizeof(TagSet) * temp.set2_size);
    TagSet *new_set = (TagSet *)LOS_MemAlloc(m_aucSysMem0, sizeof(TagSet) * (temp.set1_size + temp.set2_size + 1));
    
    if (set1 && set2 && new_set) {
        for (int i = 0; i < temp.set1_size; i++) {
            set1[i].tags = (int *)LOS_MemAlloc(m_aucSysMem0, sizeof(int) * 2);
            if (set1[i].tags) {
                set1[i].tags[0] = i;
                set1[i].tags[1] = -1;
            }
        }
        
        for (int i = 0; i < temp.set2_size; i++) {
            set2[i].position = i;
            set2[i].code_min = i * 10;
            set2[i].code_max = i * 10 + 5;
        }
        set2[temp.set2_size].position = -1;

        int s1 = temp.s1;
        int num_tags = temp.num_tags;
        int *tags = temp.tags;
        int i, j;
        int *new_tags = NULL;

        if (s1 < temp.set1_size && set1[s1].tags != NULL) {
            for (i = 0; set1[s1].tags != NULL && set1[s1].tags[i] >= 0; i++);
            
            new_tags = (int *)LOS_MemAlloc(m_aucSysMem0, sizeof(*new_tags) * (i + num_tags + 1));
            if (new_tags == NULL) {
                goto cleanup;
            }
            
            for (j = 0; j < i; j++) {
                new_tags[j] = set1[s1].tags[j];
            }
            
            for (i = 0; i < num_tags; i++) {
                new_tags[j + i] = tags[i];
            }
            new_tags[j + i] = -1;
            new_set[s1].tags = new_tags;
        }

        int s2;
        for (s2 = 0; set2[s2].position >= 0; s2++) {
            new_set[s1 + s2].position = set2[s2].position;
            new_set[s1 + s2].code_min = set2[s2].code_min;
            new_set[s1 + s2].code_max = set2[s2].code_max;
        }

    cleanup:
        for (int i = 0; i < temp.set1_size; i++) {
            if (set1[i].tags) {
                LOS_MemFree(m_aucSysMem0, set1[i].tags);
            }
        }
        if (set1) LOS_MemFree(m_aucSysMem0, set1);
        if (set2) LOS_MemFree(m_aucSysMem0, set2);
        if (new_set) LOS_MemFree(m_aucSysMem0, new_set);
        if (new_tags) LOS_MemFree(m_aucSysMem0, new_tags);
    }

    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}

__attribute__((no_instrument_function))
uint32_t fuzz_main(void)
{
FUZZ_INPUT_SIZE = sizeof(FuzzInput);   
while (1) {
    CreateFuzzTask();
    print_memory_pool_info(m_aucSysMem0, "System Main Pool");
    LOS_TaskDelay(1000);      
}
return 1;
}
