/*****************************Header File Area (Generally required, all the following header files are included)***************************************/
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
#include <stdarg.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_FORMAT_LEN 256
#define MAX_INPUT_LEN 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    wchar_t format[MAX_FORMAT_LEN];
    char input_data[MAX_INPUT_LEN];
    int use_m_alloc;
    size_t width;
    char size_specifier;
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
static void create_test_file(const char *content)
{
    FILE *f = fopen("/ramfs/test_input.txt", "w");
    if (f) {
        fputs(content, f);
        fclose(f);
    }
}

__attribute__((no_instrument_function))
static int test_vfwscanf_wrapper(FILE *f, const wchar_t *format, ...)
{
    va_list ap;
    int result;
    
    va_start(ap, format);
    result = vfwscanf(f, format, ap);
    va_end(ap);
    
    return result;
}

__attribute__((no_instrument_function))
static void test_vfwscanf_malloc_leak(FILE *f, const wchar_t *format, int use_m_alloc, char size_specifier)
{
    wchar_t *wcs_buffer = NULL;
    char *char_buffer = NULL;
    
    if (use_m_alloc) {
        if (size_specifier == 'l') {
            wcs_buffer = malloc(32 * sizeof(wchar_t));
            if (wcs_buffer) {
                (void)test_vfwscanf_wrapper(f, format, wcs_buffer);
                /* Intentionally not freeing wcs_buffer to test the leak at line 248 */
            }
        } else {
            char_buffer = malloc(32);
            if (char_buffer) {
                (void)test_vfwscanf_wrapper(f, format, char_buffer);
                free(char_buffer);
            }
        }
    } else {
        wchar_t fixed_wbuffer[32];
        char fixed_cbuffer[32];
        
        if (size_specifier == 'l') {
            (void)test_vfwscanf_wrapper(f, format, fixed_wbuffer);
        } else {
            (void)test_vfwscanf_wrapper(f, format, fixed_cbuffer);
        }
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.format[0] == 0 && temp.input_data[0] == 0)
    {
        return 0;
    }
    
    create_test_file(temp.input_data);
    
    FILE *f = fopen("/ramfs/test_input.txt", "r");
    if (f) {
        test_vfwscanf_malloc_leak(f, temp.format, temp.use_m_alloc, temp.size_specifier);
        fclose(f);
    }
    
    remove("/ramfs/test_input.txt");
    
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
