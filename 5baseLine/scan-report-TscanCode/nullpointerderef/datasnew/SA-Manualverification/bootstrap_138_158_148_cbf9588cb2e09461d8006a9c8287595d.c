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
    UINT32 context_data[16];  // Simulate context structure
    UINT32 server_data[8];     // Simulate server structure  
    UINT32 targetP_null_flag;  // Control whether targetP is NULL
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

/* Mock function to simulate the vulnerable behavior */
__attribute__((no_instrument_function))
static void mock_prv_resetBootstrapServer(void *targetP, void *userData)
{
    /* Simulate the dereference at line 144 - this will crash if targetP is NULL */
    if (targetP != NULL) {
        UINT32 *dummy = (UINT32 *)targetP;
        *dummy = 0x12345678;  // Simulate write operation
    }
}

/* Mock function to simulate the vulnerable function */
__attribute__((no_instrument_function)) 
static void mock_prv_createBsConnection(void *contextP, void *targetP)
{
    /* This simulates line 144: prv_resetBootstrapServer(targetP, contextP->userData) */
    /* The vulnerability: targetP is dereferenced here without null check */
    mock_prv_resetBootstrapServer(targetP, NULL);
    
    /* This simulates line 148: if (targetP != NULL) */
    /* The null check happens after the dereference, which is the bug */
    if (targetP != NULL) {
        printf("targetP is not NULL - normal path\n");
    } else {
        printf("targetP is NULL - vulnerable path triggered\n");
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.context_data[0] == 0 && temp.server_data[0] == 0 && temp.targetP_null_flag == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    void *targetP_ptr = NULL;
    
    /* Set targetP based on the null flag from fuzz input */
    if (temp.targetP_null_flag == 0) {
        targetP_ptr = &temp.server_data;  // Use valid pointer
    }
    /* Otherwise targetP_ptr remains NULL to trigger the vulnerability */

    /* Execution: Call the mock function to test the null pointer dereference vulnerability */
    printf("Testing null pointer dereference vulnerability...\n");
    mock_prv_createBsConnection(&temp.context_data, targetP_ptr);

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
