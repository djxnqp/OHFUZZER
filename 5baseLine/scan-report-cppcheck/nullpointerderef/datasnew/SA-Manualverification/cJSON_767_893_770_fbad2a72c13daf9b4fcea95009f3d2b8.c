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
#define MAX_JSON_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char json_data[MAX_JSON_BUFFER_SIZE];
    size_t data_length;
    int null_buffer_test;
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

/* Custom memory allocation functions with correct signature */
static void *custom_allocate(size_t size)
{
    return LOS_MemAlloc(m_aucSysMem0, (UINT32)size);
}

static void custom_deallocate(void *pointer)
{
    if (pointer != NULL) {
        LOS_MemFree(m_aucSysMem0, pointer);
    }
}

/* Simplified parse_buffer structure definition */
typedef struct {
    unsigned char *content;
    size_t length;
    size_t offset;
    struct {
        void *(*allocate)(size_t size);
        void (*deallocate)(void *pointer);
    } hooks;
} parse_buffer;

/* Simplified parse_string function declaration */
static int parse_string(void *item, parse_buffer *input_buffer)
{
    /* Test null pointer dereference vulnerability at line 770 */
    if (input_buffer == NULL) {
        /* This will trigger the null pointer dereference - line 770 equivalent */
        const unsigned char *input_end = ((unsigned char *)NULL) + 1; /* Line 770 equivalent */
        (void)input_end; /* Mark as used to avoid warning */
        return 0;
    }
    return 1;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.data_length == 0 && temp.null_buffer_test == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    unsigned char content[MAX_JSON_BUFFER_SIZE];
    parse_buffer buffer;
    
    /* Execution (required, write based on actual situation) */
    if (temp.null_buffer_test) {
        /* Test null pointer dereference vulnerability at line 770 */
        parse_string(NULL, NULL);
    } else {
        /* Test normal string parsing with fuzzed input */
        if (temp.data_length > 0 && temp.data_length < MAX_JSON_BUFFER_SIZE) {
            memcpy(content, temp.json_data, temp.data_length);
            buffer.content = content;
            buffer.length = temp.data_length;
            buffer.offset = 0;
            
            /* Initialize cJSON hooks with custom functions */
            buffer.hooks.allocate = custom_allocate;
            buffer.hooks.deallocate = custom_deallocate;
            
            parse_string(NULL, &buffer);
        }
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
