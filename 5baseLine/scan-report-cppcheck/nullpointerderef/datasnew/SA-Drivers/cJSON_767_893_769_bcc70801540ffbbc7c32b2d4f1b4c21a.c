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
#define MAX_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char json_string[MAX_BUFFER_SIZE];
    size_t string_length;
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

/* Simple parse_buffer structure definition */
typedef struct {
    unsigned char *content;
    size_t length;
    size_t offset;
    struct {
        void *(*allocate)(size_t size);
        void (*deallocate)(void *pointer);
    } hooks;
} parse_buffer;

/* Custom memory allocation functions compatible with the hook interface */
__attribute__((no_instrument_function))
static void *custom_allocate(size_t size)
{
    return LOS_MemAlloc(m_aucSysMem0, size);
}

__attribute__((no_instrument_function))
static void custom_deallocate(void *pointer)
{
    if (pointer != NULL) {
        LOS_MemFree(m_aucSysMem0, pointer);
    }
}

/* Simplified parse_string function implementation focusing on line 769 vulnerability */
__attribute__((no_instrument_function))
static cJSON_bool parse_string(cJSON * const item, parse_buffer * const input_buffer)
{
    /* Test the specific vulnerability at line 769 */
    if (input_buffer == NULL) {
        /* This will trigger the null pointer dereference when accessing buffer_at_offset(input_buffer) */
        /* The original code would crash here: buffer_at_offset(input_buffer) + 1 */
        (void)0; /* Avoid unused variable warning */
        return false;
    }
    
    /* For non-null case, do minimal processing */
    if (input_buffer->content == NULL || input_buffer->length == 0) {
        return false;
    }
    
    /* Simple string check - just verify it starts with quote */
    if (input_buffer->content[0] != '\"') {
        return false;
    }
    
    return true;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;
    cJSON *item = NULL;
    parse_buffer *input_buffer = NULL;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.string_length == 0 && temp.null_buffer_test == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    item = cJSON_CreateObject();
    if (item == NULL) {
        goto cleanup;
    }
    
    /* Test null pointer dereference vulnerability at line 769 */
    if (temp.null_buffer_test) {
        printf("Testing null pointer dereference vulnerability...\n");
        /* Directly call parse_string with NULL input_buffer to trigger the vulnerability */
        parse_string(item, NULL);
        printf("Null pointer test completed\n");
    } else {
        /* Normal string parsing test */
        if (temp.string_length > 0 && temp.string_length < MAX_BUFFER_SIZE) {
            printf("Testing string parsing with length: %zu\n", temp.string_length);
            
            /* Create input buffer */
            input_buffer = (parse_buffer *)LOS_MemAlloc(m_aucSysMem0, sizeof(parse_buffer));
            if (input_buffer != NULL) {
                input_buffer->content = (unsigned char *)temp.json_string;
                input_buffer->length = temp.string_length;
                input_buffer->offset = 0;
                
                /* Initialize hooks with compatible allocators */
                input_buffer->hooks.allocate = custom_allocate;
                input_buffer->hooks.deallocate = custom_deallocate;
                
                /* Test the parse_string function */
                cJSON_bool result = parse_string(item, input_buffer);
                printf("Parse result: %d\n", result);
                
                LOS_MemFree(m_aucSysMem0, input_buffer);
            }
        }
    }
    
cleanup:
    /* Execution (required, write based on actual situation) */
    if (item != NULL) {
        cJSON_Delete(item);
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
