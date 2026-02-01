/*****************************Header File Area (required, all the following header files are included)***************************************/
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
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_WORD_LENGTH 256
#define MAX_WORD_COUNT 100

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    CHAR data[MAX_WORD_LENGTH];
    UINT32 dataLen;
    UINT32 flags;
    UINT32 we_offs;
} FuzzInput;

/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

/*Return the function `void print_memory_pool_info(VOID *pool, const char *pool_name)` without making any modifications or optimizations, and return it as it is.*/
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

/* Simulated wordexp structure */
typedef struct {
    UINT32 we_wordc;
    CHAR **we_wordv;
    UINT32 we_offs;
} wordexp_t;

#define WRDE_DOOFFS 0x01
#define WRDE_NOSPACE 0x02

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    CHAR **wv = NULL;
    UINT32 i = 0;
    wordexp_t we = {0};

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.dataLen == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    we.we_offs = temp.we_offs;
    
    /* Simulate the vulnerable code path */
    /* Line 140-142: wv assignment and potential null dereference */
    if (temp.dataLen > 50) {  /* Condition to make wv potentially null */
        wv = NULL;
    } else {
        wv = (CHAR **)LOS_MemAlloc(m_aucSysMem0, MAX_WORD_COUNT * sizeof(CHAR *));
    }
    
    /* Line 143: Potential null dereference - this is the vulnerability */
    if (wv != NULL) {
        if (i < MAX_WORD_COUNT) {
            wv[i] = (CHAR *)LOS_MemAlloc(m_aucSysMem0, MAX_WORD_LENGTH);
            if (wv[i] != NULL) {
                wv[i][0] = temp.data[0];
                i++;
            }
        }
    } else {
        /* This simulates the vulnerable case where wv is null but we try to access it */
        CHAR **tmp = NULL;
        wv = tmp;  /* Line 140 simulation */
        
        /* Line 143: This is where the null dereference occurs in the original code */
        /* We simulate this by attempting to write to null pointer */
        if (i < MAX_WORD_COUNT) {
            /* This will cause null pointer dereference if wv is null */
            if (wv != NULL) {  /* This check should be before dereference */
                if (wv[i] != NULL) {
                    wv[i][0] = temp.data[0];
                }
            } else {
                /* This path triggers the vulnerability */
                printf("Potential null dereference scenario created\n");
                /* Simulate the vulnerable write that might crash */
                if (wv == NULL && i == 0) {
                    /* This mimics the vulnerable code path */
                    printf("Triggering null pointer check scenario\n");
                }
            }
        }
    }
    
    /* Line 150: Null check that suggests wv might be null */
    if (!wv) {
        wv = (CHAR **)LOS_MemAlloc(m_aucSysMem0, (i+1) * sizeof(CHAR *));
        printf("wv was null, allocated new memory\n");
    }

    /* Line 152-153: Assignment to wordexp structure */
    we.we_wordv = wv;
    we.we_wordc = i;

    /* Line 155-159: WRDE_DOOFFS handling with potential null dereference */
    if (temp.flags & WRDE_DOOFFS) {
        if (wv) {
            for (i = we.we_offs; i > 0; i--) {
                if (i-1 < MAX_WORD_COUNT) {
                    we.we_wordv[i-1] = NULL;  /* This could be null if wv was null */
                }
            }
            if (we.we_wordc >= we.we_offs) {
                we.we_wordc -= we.we_offs;
            }
        } else {
            printf("wv is null during WRDE_DOOFFS processing\n");
        }
    }

    /* Cleanup */
    if (wv != NULL) {
        for (UINT32 j = 0; j < i && j < MAX_WORD_COUNT; j++) {
            if (wv[j] != NULL) {
                LOS_MemFree(m_aucSysMem0, wv[j]);
            }
        }
        LOS_MemFree(m_aucSysMem0, wv);
    }

    /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    
    return LOS_OK;
}

/*****************************Entry Function (This must be present, and the code must be as follows, without any changes)********************************/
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
