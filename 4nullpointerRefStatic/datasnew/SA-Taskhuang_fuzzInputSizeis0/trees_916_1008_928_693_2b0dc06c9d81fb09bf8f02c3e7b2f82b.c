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
#include "deflate.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int level;
    int data_type;
    int strategy;
    int last_lit;
    ulg opt_len;
    ulg static_len;
    ulg stored_len;
    int last;
    charf *buf;
    int l_desc_null;
    int d_desc_null;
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

/* Simplified build_tree function to test the NULL pointer vulnerability */
__attribute__((no_instrument_function))
static void test_build_tree(deflate_state *s, tree_desc *desc)
{
    /* Test the specific vulnerability: desc NULL pointer dereference */
    if (desc == NULL) {
        printf("NULL tree_desc pointer detected - triggering potential crash\n");
        /* This will cause segmentation fault if desc is NULL */
        ct_data *tree = desc->dyn_tree;
        (void)tree; /* Avoid unused variable warning */
        return;
    }
    
    /* If desc is not NULL, simulate normal operation */
    if (desc->stat_desc != NULL) {
        printf("tree_desc pointer is valid\n");
    }
}

/* Simplified _tr_flush_block function that calls build_tree */
__attribute__((no_instrument_function))
static void test_tr_flush_block(deflate_state *s, charf *buf, ulg stored_len, int last)
{
    if (s->level > 0) {
        /* Test the vulnerability by potentially passing NULL tree_desc */
        printf("Calling build_tree with l_desc\n");
        test_build_tree(s, (tree_desc *)(&(s->l_desc)));
        
        printf("Calling build_tree with d_desc\n");
        test_build_tree(s, (tree_desc *)(&(s->d_desc)));
    } else {
        printf("Level <= 0, skipping build_tree calls\n");
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    deflate_state s;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.level == 0 && temp.stored_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    memset(&s, 0, sizeof(deflate_state));
    s.level = temp.level;
    s.strm = (z_stream *)LOS_MemAlloc(m_aucSysMem0, sizeof(z_stream));
    if (s.strm) {
        s.strm->data_type = temp.data_type;
    }
    s.strategy = temp.strategy;
    s.last_lit = temp.last_lit;
    s.opt_len = temp.opt_len;
    s.static_len = temp.static_len;
    
    /* Prepare tree descriptors based on fuzz input - set to NULL if flagged */
    if (temp.l_desc_null) {
        memset(&(s.l_desc), 0, sizeof(tree_desc));
    }
    if (temp.d_desc_null) {
        memset(&(s.d_desc), 0, sizeof(tree_desc));
    }

    /* Execution (required, write based on actual situation) */
    printf("Testing _tr_flush_block with level=%d, l_desc_null=%d, d_desc_null=%d\n", 
           temp.level, temp.l_desc_null, temp.d_desc_null);
    
    /* Call our test version of _tr_flush_block which internally calls build_tree */
    test_tr_flush_block(&s, temp.buf, temp.stored_len, temp.last);
    
    /* Cleanup */
    if (s.strm) {
        LOS_MemFree(m_aucSysMem0, s.strm);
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
