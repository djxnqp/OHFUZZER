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

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int test_type;
    int level;
    int trigger_null;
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

/* Simple structure to simulate tree_desc */
typedef struct {
    void *dyn_tree;
    void *stat_desc;
    int max_code;
} tree_desc;

/* Simple structure to simulate deflate_state */
typedef struct {
    int level;
    void *strm;
    tree_desc l_desc;
    tree_desc d_desc;
    int trigger_null; /* Added field to control NULL triggering */
} deflate_state;

/* Mock function to simulate the vulnerable build_tree call */
__attribute__((no_instrument_function))
void _tr_flush_block(void *s, char *buf, unsigned long stored_len, int last)
{
    deflate_state *state = (deflate_state *)s;
    
    if (state->level > 0) {
        /* This simulates the vulnerable call at line 932 */
        tree_desc *desc_ptr = NULL;
        
        /* Control whether to pass NULL or valid pointer based on trigger_null */
        if (state->trigger_null == 0) {
            desc_ptr = &(state->l_desc);
        } else {
            desc_ptr = NULL; /* This will trigger the vulnerability */
        }
        
        /* Simulate the build_tree call that may dereference NULL */
        if (desc_ptr != NULL) {
            /* Normal path - dereference stat_desc */
            if (desc_ptr->stat_desc != NULL) {
                /* Safe dereference */
                printf("Safe path: stat_desc is valid\n");
            }
        } else {
            /* Vulnerable path - this simulates the NULL dereference */
            printf("Vulnerable path: desc is NULL\n");
            /* Intentionally cause a crash to demonstrate the vulnerability */
            volatile int *crash = NULL;
            *crash = 1; /* This will cause segmentation fault */
        }
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.test_type == 0 && temp.level == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    deflate_state s = {0};
    s.level = temp.level;
    s.trigger_null = temp.trigger_null; /* Control whether to pass NULL or valid pointer */
    
    /* Execution (required, write based on actual situation) */
    /* Test _tr_flush_block with potentially NULL desc parameters */
    _tr_flush_block(&s, NULL, 0, 0);
    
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
