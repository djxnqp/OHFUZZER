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
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_FORMAT_LEN 256
#define MAX_STREAM_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Type Definitions (Mock the required structures)********************************/
typedef unsigned char SecUnsignedChar;
typedef int SecInt;

typedef struct {
    CHAR *base;
    CHAR *ptr;
    UINT32 size;
} SecFileStream;

typedef struct {
    int width;
    int suppress;
    int charCount;
    int ch;
    int convChr;
    int oriConvChr;
    int widthSet;
    void *argPtr;
} SecScanSpec;

/*****************************Mock Function Declarations********************************/
int SecDecodeScanWidth(const SecUnsignedChar **format, SecScanSpec *spec);
void SecDecodeScanQualifier(const SecUnsignedChar **format, SecScanSpec *spec, int *finishFlag);
int SecIsSpace(SecInt ch);
int SecSkipSpaceChar(SecFileStream *stream, int *charCount);
void SecUnGetChar(int ch, SecFileStream *stream, int *charCount);
void SecSkipSpaceFormat(const SecUnsignedChar **format);
void SecSetDefaultScanSpec(SecScanSpec *spec);
void SecUpdateWcharFlagByType(SecUnsignedChar ch, SecScanSpec *spec);
int SecGetChar(SecFileStream *stream, int *charCount);
int SecInputString(SecFileStream *stream, SecScanSpec *spec, void *bracketTable, int *doneCount);
int SecInputNumber(SecFileStream *stream, SecScanSpec *spec);
void SecAssignNumber(SecScanSpec *spec);

/*****************************Mock Function Implementations********************************/
__attribute__((no_instrument_function))
int SecDecodeScanWidth(const SecUnsignedChar **format, SecScanSpec *spec)
{
    /* Mock implementation - always return success */
    return 0;
}

__attribute__((no_instrument_function))
void SecDecodeScanQualifier(const SecUnsignedChar **format, SecScanSpec *spec, int *finishFlag)
{
    /* Mock implementation - set finish flag */
    *finishFlag = 1;
}

__attribute__((no_instrument_function))
int SecIsSpace(SecInt ch)
{
    /* Mock implementation */
    return (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r');
}

__attribute__((no_instrument_function))
int SecSkipSpaceChar(SecFileStream *stream, int *charCount)
{
    /* Mock implementation */
    if (stream->ptr < stream->base + stream->size) {
        return *stream->ptr;
    }
    return -1;
}

__attribute__((no_instrument_function))
void SecUnGetChar(int ch, SecFileStream *stream, int *charCount)
{
    /* Mock implementation */
}

__attribute__((no_instrument_function))
void SecSkipSpaceFormat(const SecUnsignedChar **format)
{
    /* Mock implementation */
}

__attribute__((no_instrument_function))
void SecSetDefaultScanSpec(SecScanSpec *spec)
{
    /* Mock implementation */
    spec->width = 0;
    spec->suppress = 0;
    spec->charCount = 0;
    spec->ch = 0;
}

__attribute__((no_instrument_function))
void SecUpdateWcharFlagByType(SecUnsignedChar ch, SecScanSpec *spec)
{
    /* Mock implementation */
}

__attribute__((no_instrument_function))
int SecGetChar(SecFileStream *stream, int *charCount)
{
    /* Mock implementation */
    if (stream->ptr < stream->base + stream->size) {
        int ch = *stream->ptr;
        stream->ptr++;
        (*charCount)++;
        return ch;
    }
    return -1;
}

__attribute__((no_instrument_function))
int SecInputString(SecFileStream *stream, SecScanSpec *spec, void *bracketTable, int *doneCount)
{
    /* Mock implementation */
    return 0;
}

__attribute__((no_instrument_function))
int SecInputNumber(SecFileStream *stream, SecScanSpec *spec)
{
    /* Mock implementation */
    return 0;
}

__attribute__((no_instrument_function))
void SecAssignNumber(SecScanSpec *spec)
{
    /* Mock implementation */
}

/*****************************Target Function to Test********************************/
__attribute__((no_instrument_function))
int SecDecodeScanFlag(const SecUnsignedChar **format, SecScanSpec *spec)
{
    /* This is the actual function we want to test for NULL dereference */
    if (format == NULL || *format == NULL) {
        printf("ERROR: NULL format parameter in SecDecodeScanFlag\n");
        return -1;
    }
    
    const SecUnsignedChar *fmt = *format;  // Line 786 - potential NULL dereference
    int finishFlag = 0;
    
    do {
        ++fmt;
        if (SecDecodeScanWidth(&fmt, spec) != 0) {
            return -1;
        }
        SecDecodeScanQualifier(&fmt, spec, &finishFlag);
    } while (finishFlag == 0);
    
    *format = fmt;
    return 0;
}

/*****************************Wrapper Function to Simulate va_list Usage********************************/
__attribute__((no_instrument_function))
int SecInputSWrapper(SecFileStream *stream, const char *cFormat)
{
    /* Simplified version that doesn't use va_list */
    const SecUnsignedChar *format = (const SecUnsignedChar *)cFormat;
    SecScanSpec spec;
    
    /* This is where the vulnerability can be triggered */
    if (format == NULL) {
        printf("ERROR: NULL format parameter passed to SecInputS\n");
        /* This will trigger NULL dereference in SecDecodeScanFlag if not handled */
    }
    
    SecSetDefaultScanSpec(&spec);
    
    /* Line 1873 - This call can trigger the NULL dereference */
    if (SecDecodeScanFlag(&format, &spec) != 0) {
        printf("SecDecodeScanFlag returned error\n");
        return -1;
    }
    
    return 0;
}

/*****************************Fuzzing Test Input Structure********************************/
typedef struct {
    CHAR format[MAX_FORMAT_LEN];
    UINT32 formatLen;
    CHAR streamData[MAX_STREAM_SIZE];
    UINT32 streamLen;
    UINT32 testNullFormat;
} FuzzInput;

/*****************************Fuzzing Specific Implementation********************************/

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
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    SecFileStream stream;
    int result;
    
    /* Extract the test case from shared memory */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return */
    if(temp.formatLen == 0 && temp.streamLen == 0 && temp.testNullFormat == 0)
    {
        return 0;
    }
    
    /* Initialize stream */
    memset(&stream, 0, sizeof(SecFileStream));
    if (temp.streamLen > 0 && temp.streamLen <= MAX_STREAM_SIZE) {
        stream.base = temp.streamData;
        stream.size = temp.streamLen;
        stream.ptr = stream.base;
    }
    
    /* Ensure format string is null-terminated */
    if (temp.formatLen > 0 && temp.formatLen < MAX_FORMAT_LEN) {
        temp.format[temp.formatLen] = '\0';
    }
    
    /* Execute test without using va_list */
    if (temp.testNullFormat) {
        printf("Testing NULL format parameter to trigger NULL dereference...\n");
        result = SecInputSWrapper(&stream, NULL);
        printf("SecInputS with NULL format returned: %d\n", result);
    } else if (temp.formatLen > 0) {
        printf("Testing with format: %s\n", temp.format);
        result = SecInputSWrapper(&stream, temp.format);
        printf("SecInputS returned: %d\n", result);
    } else {
        printf("Testing with empty format\n");
        result = SecInputSWrapper(&stream, "");
        printf("SecInputS returned: %d\n", result);
    }

    /* Notify test case generator that test has ended */
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}

/*****************************Entry Function********************************/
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
