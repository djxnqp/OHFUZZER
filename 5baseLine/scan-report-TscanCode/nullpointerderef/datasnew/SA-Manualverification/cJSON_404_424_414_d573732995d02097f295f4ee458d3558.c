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
#define MAX_STRING_LEN 256

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char valuestring[MAX_STRING_LEN];
    char object_valuestring[MAX_STRING_LEN];
    int object_valuestring_null;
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

__attribute__((no_instrument_function))
static char* custom_strdup(const char* str)
{
    if (str == NULL) return NULL;
    size_t len = strlen(str) + 1;
    char* copy = (char*)LOS_MemAlloc(m_aucSysMem0, len);
    if (copy != NULL) {
        memcpy(copy, str, len);
    }
    return copy;
}

__attribute__((no_instrument_function))
static void custom_free(void* ptr)
{
    if (ptr != NULL) {
        LOS_MemFree(m_aucSysMem0, ptr);
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    cJSON object;
    char *result = NULL;

    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.valuestring[0] == '\0' && temp.object_valuestring[0] == '\0' && temp.object_valuestring_null == 0)
    {
        return 0;
    }

    memset(&object, 0, sizeof(cJSON));
    
    if (temp.object_valuestring_null) {
        object.valuestring = NULL;
    } else {
        object.valuestring = temp.object_valuestring;
    }

    printf("Testing with valuestring: '%s', object.valuestring: '%s', null flag: %d\n", 
           temp.valuestring, temp.object_valuestring, temp.object_valuestring_null);

    if (object.valuestring != NULL && strlen(temp.valuestring) <= strlen(object.valuestring)) 
    {
        strcpy(object.valuestring, temp.valuestring);
        result = object.valuestring;
    }
    else 
    {
        char *copy = custom_strdup(temp.valuestring);
        if (copy == NULL)
        {
            result = NULL;
        }
        else
        {
            if (object.valuestring != NULL)
            {
                custom_free(object.valuestring);
            }
            object.valuestring = copy;
            result = copy;
        }
    }

    printf("Result: %s\n", result ? result : "NULL");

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
