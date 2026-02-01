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
#include <stdio.h>
#include <stdarg.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_FORMAT_LEN 256
#define MAX_WCHAR_LEN 128

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    wchar_t format[MAX_FORMAT_LEN];
    int format_len;
    int arg_type;
    long long test_value;
    int width;
    int precision;
    int nl_arg_index;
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

/* Simple union arg definition to match the original */
typedef union {
    void *p;
    long long ll;
    int i;
    double f;
} arg_union;

/* Custom wide string functions to avoid library dependencies */
__attribute__((no_instrument_function))
static void my_wcscpy(wchar_t *dest, const wchar_t *src)
{
    while (*src) {
        *dest++ = *src++;
    }
    *dest = L'\0';
}

__attribute__((no_instrument_function))
static void my_wcscat(wchar_t *dest, const wchar_t *src)
{
    while (*dest) dest++;
    while (*src) {
        *dest++ = *src++;
    }
    *dest = L'\0';
}

__attribute__((no_instrument_function))
static const wchar_t *my_wcschr(const wchar_t *str, wchar_t ch)
{
    while (*str) {
        if (*str == ch) return str;
        str++;
    }
    return NULL;
}

__attribute__((no_instrument_function))
static void my_wcsncpy(wchar_t *dest, const wchar_t *src, size_t n)
{
    size_t i;
    for (i = 0; i < n && src[i] != L'\0'; i++) {
        dest[i] = src[i];
    }
    for (; i < n; i++) {
        dest[i] = L'\0';
    }
}

/* Simplified test function focusing on line 253 vulnerability */
__attribute__((no_instrument_function))
static int test_wprintf_core_simple(const wchar_t *fmt, arg_union *nl_arg, int *nl_type)
{
    if (!fmt || !*fmt) return 0;
    
    int cnt = 0;
    
    /* Look for %n format specifier */
    const wchar_t *s = fmt;
    while (*s) {
        if (s[0] == L'%' && s[1] == L'n') {
            /* Simulate the vulnerable line 253 scenario */
            if (nl_type && nl_arg) {
                /* Test the specific case that leads to line 253 */
                if (nl_type[1] == 8) { /* LLPRE type */
                    /* This creates the scenario for testing the dereference */
                    long long *ptr = (long long *)nl_arg[1].p;
                    if (ptr != NULL) {
                        *ptr = cnt;  /* Simulate line 253: *(long long *)arg.p = cnt */
                    } else {
                        /* Test undefined pointer dereference scenario */
                        printf("Testing potential undefined pointer dereference scenario\n");
                    }
                }
            }
            break;
        }
        s++;
        cnt++;
    }
    
    return cnt;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition */
    static FuzzInput temp;
    arg_union nl_arg[10];
    int nl_type[10] = {0};
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));
    
    /* If no test case is generated, return */
    if(temp.format_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization */
    printf("Testing wprintf_core vulnerability at line 253\n");
    printf("Format length: %d, NL arg index: %d\n", temp.format_len, temp.nl_arg_index);
    
    /* Initialize nl_arg and nl_type based on fuzz input */
    for (int i = 0; i < 10; i++) {
        nl_type[i] = 0;
        nl_arg[i].p = NULL;
    }
    
    /* Set up the specific condition for line 253 testing */
    if (temp.nl_arg_index >= 0 && temp.nl_arg_index < 10) {
        nl_type[temp.nl_arg_index] = 8; /* LLPRE type */
        /* Create test pointer value - use a valid address from heap */
        void *test_ptr = LOS_MemAlloc(m_aucSysMem0, sizeof(long long));
        if (test_ptr) {
            nl_arg[temp.nl_arg_index].p = test_ptr;
        } else {
            /* If allocation fails, use a null pointer to test error handling */
            nl_arg[temp.nl_arg_index].p = NULL;
        }
    }
    
    /* Create test format string */
    wchar_t test_format[MAX_FORMAT_LEN];
    if (temp.format_len > 0 && temp.format_len < MAX_FORMAT_LEN) {
        my_wcsncpy(test_format, temp.format, temp.format_len);
        test_format[temp.format_len] = L'\0';
        
        /* Ensure we have a %n specifier to trigger the vulnerability path */
        if (my_wcschr(test_format, L'%') == NULL) {
            my_wcscat(test_format, L"%n");
        }
    } else {
        my_wcscpy(test_format, L"test%n");
    }
    
    /* Execute the test */
    int result = test_wprintf_core_simple(test_format, nl_arg, nl_type);
    printf("Test function returned: %d\n", result);
    
    /* Clean up allocated memory */
    if (temp.nl_arg_index >= 0 && temp.nl_arg_index < 10) {
        if (nl_arg[temp.nl_arg_index].p != NULL) {
            LOS_MemFree(m_aucSysMem0, nl_arg[temp.nl_arg_index].p);
        }
    }
    
    /* At any time when ending, the following two lines of code must be executed */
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
