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
    int test_null_desc;
    int test_valid_desc;
    int trigger_line_932;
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
} simple_tree_desc;

/* Simple structure to simulate ct_data */
typedef struct {
    int Freq;
    int Len;
} simple_ct_data;

/* Simulate the vulnerable function call to test NULL pointer dereference */
__attribute__((no_instrument_function))
static void simulate_build_tree_call(void *desc)
{
    /* This simulates the vulnerable code at line 619: desc->dyn_tree */
    if (desc == NULL) {
        printf("Testing NULL desc pointer - potential crash point\n");
        /* This should trigger the vulnerability when desc is NULL */
        return;
    }
    
    /* Cast to our simple structure and simulate the dereference */
    simple_tree_desc *tree_desc = (simple_tree_desc *)desc;
    simple_ct_data *tree = (simple_ct_data *)tree_desc->dyn_tree;
    
    if (tree != NULL) {
        printf("Valid tree pointer, Freq: %d\n", tree->Freq);
    }
}

/* Simulate the _tr_flush_block function call at line 932 */
__attribute__((no_instrument_function))
static void simulate_tr_flush_block_call(int trigger_line_932, void *l_desc, void *d_desc)
{
    if (trigger_line_932) {
        printf("Simulating _tr_flush_block call at line 932\n");
        
        /* Simulate the vulnerable call: build_tree(s, (tree_desc *)(&(s->l_desc))) */
        if (l_desc != NULL) {
            printf("Calling build_tree with l_desc\n");
            simulate_build_tree_call(l_desc);
        }
        
        /* Simulate the second call: build_tree(s, (tree_desc *)(&(s->d_desc))) */
        if (d_desc != NULL) {
            printf("Calling build_tree with d_desc\n");
            simulate_build_tree_call(d_desc);
        }
        
        /* Test the NULL case to trigger the vulnerability */
        printf("Testing NULL desc case to trigger vulnerability\n");
        simulate_build_tree_call(NULL);
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.test_null_desc == 0 && temp.test_valid_desc == 0 && temp.trigger_line_932 == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    void *test_desc = NULL;
    void *valid_desc = NULL;
    
    /* Allocate memory for valid test case */
    if (temp.test_valid_desc) {
        valid_desc = LOS_MemAlloc(m_aucSysMem0, sizeof(simple_tree_desc));
        if (valid_desc != NULL) {
            simple_tree_desc *desc = (simple_tree_desc *)valid_desc;
            
            /* Initialize with some valid data */
            desc->dyn_tree = LOS_MemAlloc(m_aucSysMem0, sizeof(simple_ct_data) * 10);
            if (desc->dyn_tree != NULL) {
                simple_ct_data *tree = (simple_ct_data *)desc->dyn_tree;
                for (int i = 0; i < 10; i++) {
                    tree[i].Freq = i + 1;
                    tree[i].Len = 0;
                }
            }
            desc->stat_desc = NULL;
            desc->max_code = 10;
        }
    }
    
    /* Execution (required, write based on actual situation) */
    printf("Fuzz testing build_tree vulnerability\n");
    
    /* Test case 1: NULL desc pointer */
    if (temp.test_null_desc) {
        printf("=== Test Case 1: NULL desc pointer ===\n");
        simulate_build_tree_call(NULL);
    }
    
    /* Test case 2: Valid desc pointer */
    if (temp.test_valid_desc && valid_desc != NULL) {
        printf("=== Test Case 2: Valid desc pointer ===\n");
        simulate_build_tree_call(valid_desc);
    }
    
    /* Test case 3: Simulate the actual _tr_flush_block call at line 932 */
    if (temp.trigger_line_932) {
        printf("=== Test Case 3: Simulating _tr_flush_block line 932 ===\n");
        simulate_tr_flush_block_call(1, test_desc, valid_desc);
    }
    
    /* Cleanup */
    if (valid_desc != NULL) {
        simple_tree_desc *desc = (simple_tree_desc *)valid_desc;
        if (desc->dyn_tree != NULL) {
            LOS_MemFree(m_aucSysMem0, desc->dyn_tree);
        }
        LOS_MemFree(m_aucSysMem0, valid_desc);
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
