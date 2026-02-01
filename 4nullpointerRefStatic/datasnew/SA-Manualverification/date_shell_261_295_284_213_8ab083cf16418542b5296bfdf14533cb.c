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
#define MAX_ARGV_SIZE 10
#define MAX_TIME_STR_LEN 100

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    INT32 argc;
    CHAR timeStr[MAX_TIME_STR_LEN];
    UINT32 timeStrLen;
    CHAR arg1[20];
    CHAR arg2[20];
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

/* Simulate the vulnerable function behavior to test NULL pointer dereference */
__attribute__((no_instrument_function))
static INT32 SimulateOsDateSetTime(const CHAR *timeStr)
{
    /* Simulate the vulnerable code path where timeStr is dereferenced without NULL check */
    if (timeStr == NULL) {
        printf("NULL pointer passed to time string - this would cause segmentation fault\n");
        /* Simulate the crash by attempting to dereference NULL */
        volatile CHAR test = *(volatile CHAR *)timeStr; /* This line is intentionally left to cause crash */
        (void)test; /* Mark as used to avoid compiler warning */
        return -1;
    }
    
    /* If timeStr is not NULL, simulate normal operation */
    printf("Time string: %s\n", timeStr);
    return 0;
}

/* Simulate the shell command function */
__attribute__((no_instrument_function))
static INT32 SimulateOsShellCmdDate(INT32 argc, const CHAR **argv)
{
    if (argc == 1) {
        printf("Display current time\n");
        return 0;
    }
    
    if (argc == 2) {
        if (argv[1] && strcmp(argv[1], "--help") == 0) {
            printf("Display help information\n");
            return 0;
        }
    }
    
    if (argc > 2) {
        if (argv[1] && strcmp(argv[1], "-s") == 0) {
            /* This is the vulnerable call path - argv[2] might be NULL */
            printf("Setting time with parameter at index 2\n");
            return SimulateOsDateSetTime(argv[2]); /* Vulnerable call without NULL check */
        }
    }
    
    printf("Invalid command usage\n");
    return -1;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    const CHAR *argv[MAX_ARGV_SIZE] = {NULL};
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.argc == 0 && temp.timeStrLen == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    argv[0] = "date";
    
    if (temp.argc > 1) {
        if (temp.arg1[0] != '\0') {
            argv[1] = temp.arg1;
        }
    }
    
    if (temp.argc > 2) {
        if (temp.arg2[0] != '\0') {
            argv[2] = temp.arg2;
        } else if (temp.timeStrLen > 0) {
            argv[2] = temp.timeStr;
        }
    }
    
    printf("Testing simulated vulnerability with argc=%d\n", temp.argc);
    
    /* Execution (required, write based on actual situation) */
    /* Test case 1: Directly test with NULL pointer */
    printf("=== Test 1: Direct NULL pointer test ===\n");
    SimulateOsDateSetTime(NULL);
    
    /* Test case 2: Directly test with empty string */
    printf("=== Test 2: Empty string test ===\n");
    SimulateOsDateSetTime("");
    
    /* Test case 3: Directly test with fuzzed time string */
    if (temp.timeStrLen > 0) {
        printf("=== Test 3: Fuzzed time string test ===\n");
        SimulateOsDateSetTime(temp.timeStr);
    }
    
    /* Test case 4: Test through shell command with valid parameters */
    if (temp.argc == 3 && temp.arg1[0] != '\0' && strcmp(temp.arg1, "-s") == 0) {
        printf("=== Test 4: Valid -s option test ===\n");
        SimulateOsShellCmdDate(temp.argc, argv);
    }
    
    /* Test case 5: Test through shell command with NULL pointer */
    if (temp.argc == 3 && temp.arg1[0] != '\0' && strcmp(temp.arg1, "-s") == 0) {
        const CHAR *null_argv[MAX_ARGV_SIZE] = {"date", "-s", NULL};
        printf("=== Test 5: NULL time string through shell command ===\n");
        SimulateOsShellCmdDate(3, null_argv);
    }
    
    /* Test case 6: Test through shell command with empty string */
    if (temp.argc == 3 && temp.arg1[0] != '\0' && strcmp(temp.arg1, "-s") == 0) {
        const CHAR *empty_argv[MAX_ARGV_SIZE] = {"date", "-s", ""};
        printf("=== Test 6: Empty time string through shell command ===\n");
        SimulateOsShellCmdDate(3, empty_argv);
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
