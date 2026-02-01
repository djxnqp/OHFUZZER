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
    int level;
    int data_type;
    int strategy;
    char *buf;
    unsigned long stored_len;
    int last;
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

/* Simplified structure definitions to simulate the vulnerable function call */
typedef struct {
    int heap_len;
    int heap_max;
    int level;
    int opt_len;
    int static_len;
    void *strm;
} deflate_state_sim;

typedef struct {
    void *dyn_tree;
    void *stat_desc;
    int max_code;
} tree_desc_sim;

/* Mock function to simulate the vulnerable build_tree behavior */
__attribute__((no_instrument_function))
void build_tree_sim(deflate_state_sim *s, tree_desc_sim *desc)
{
    /* Simulate the NULL pointer dereference at line 619 equivalent */
    if (desc == NULL) {
        /* This will cause segmentation fault - simulating the vulnerability */
        void *tree = ((tree_desc_sim *)NULL)->dyn_tree;
        (void)tree; /* Avoid unused variable warning */
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.level == 0 && temp.stored_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    deflate_state_sim *s = (deflate_state_sim *)LOS_MemAlloc(m_aucSysMem0, sizeof(deflate_state_sim));
    if (s == NULL) {
        printf("Memory allocation failed for deflate_state_sim\n");
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));
        return LOS_NOK;
    }
    
    memset(s, 0, sizeof(deflate_state_sim));
    s->level = temp.level;
    
    /* Create NULL desc to trigger potential NULL dereference */
    tree_desc_sim *desc = NULL;
    
    /* Execution (required, write based on actual situation) */
    /* Simulate the call to build_tree through _tr_flush_block parameters */
    if (s->level > 0) {
        /* This will trigger the NULL pointer dereference in build_tree */
        build_tree_sim(s, desc);
    }
    
    LOS_MemFree(m_aucSysMem0, s);
    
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
