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
#define MAX_FORMAT_LEN 256
#define MAX_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    CHAR formatString[MAX_FORMAT_LEN];
    UINT32 formatLen;
    CHAR inputBuffer[MAX_BUFFER_SIZE];
    UINT32 bufferLen;
    UINT32 testCaseType;
} FuzzInput;

/*****************************Type Definitions for Testing********************************/
typedef unsigned char SecUnsignedChar;
typedef struct {
    unsigned char mask;
    unsigned char table[256];
} SecBracketTable;

typedef struct {
    int ch;
    int charCount;
    void *argPtr;
    int suppress;
    int widthSet;
    int width;
    int arrayWidth;
    char convChr;
    char oriConvChr;
} SecScanSpec;

typedef struct {
    int dummy;
} SecFileStream;

/*****************************Mock Functions********************************/
__attribute__((no_instrument_function))
static int SecIsSpace(int ch) {
    return (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r');
}

__attribute__((no_instrument_function))
static int SecSkipSpaceChar(SecFileStream *stream, int *charCount) {
    return ' ';
}

__attribute__((no_instrument_function))
static void SecUnGetChar(int ch, SecFileStream *stream, int *charCount) {
}

__attribute__((no_instrument_function))
static void SecSkipSpaceFormat(const SecUnsignedChar **format) {
    while (**format == ' ') {
        (*format)++;
    }
}

__attribute__((no_instrument_function))
static int SecGetChar(SecFileStream *stream, int *charCount) {
    return 'A';
}

__attribute__((no_instrument_function))
static void SecSetDefaultScanSpec(SecScanSpec *spec) {
    spec->ch = 0;
    spec->charCount = 0;
    spec->argPtr = NULL;
    spec->suppress = 0;
    spec->widthSet = 0;
    spec->width = 0;
    spec->arrayWidth = 0;
    spec->convChr = 0;
    spec->oriConvChr = 0;
}

__attribute__((no_instrument_function))
static int SecDecodeScanFlag(const SecUnsignedChar **format, SecScanSpec *spec) {
    return 0;
}

__attribute__((no_instrument_function))
static void SecUpdateWcharFlagByType(SecUnsignedChar type, SecScanSpec *spec) {
}

__attribute__((no_instrument_function))
static void SecBracketSetBit(unsigned char *table, SecUnsignedChar ch) {
    if (table && ch < 256) {
        table[ch] = 1;
    }
}

__attribute__((no_instrument_function))
static void SecBracketSetBitRange(unsigned char *table, SecUnsignedChar start, SecUnsignedChar end) {
    if (table && start <= end) {
        for (SecUnsignedChar ch = start; ch <= end; ch++) {
            if (ch < 256) {
                table[ch] = 1;
            }
        }
    }
}

/*****************************Target Function to Test********************************/
__attribute__((no_instrument_function))
int SecSetupBracketTable(const SecUnsignedChar **format, SecBracketTable *bracketTable) {
    // This is the vulnerable function - dereferences format without NULL check
    const SecUnsignedChar *fmt = *format;  // Line 1483 - potential NULL dereference
    SecUnsignedChar prevChar = 0;
    
    if (format == NULL || *format == NULL) {
        return -1;
    }
    
#if !(defined(SECUREC_COMPATIBLE_WIN_FORMAT))
    if (*fmt == '{') {
        return -1;
    }
#endif

    ++fmt;
    bracketTable->mask = 0;
    
    if (*fmt == '^') {
        ++fmt;
        bracketTable->mask = (unsigned char)0xffU;
    }
    
    if (*fmt == ']') {
        prevChar = ']';
        ++fmt;
        SecBracketSetBit(bracketTable->table, ']');
    }
    
    while (*fmt != '\0' && *fmt != ']') {
        SecUnsignedChar expCh = *fmt;
        ++fmt;
        if (expCh != '-' || prevChar == 0 || *fmt == ']') {
            prevChar = expCh;
            SecBracketSetBit(bracketTable->table, expCh);
        } else {
            expCh = *fmt;
            ++fmt;
            if (prevChar <= expCh) {
                SecBracketSetBitRange(bracketTable->table, prevChar, expCh);
            } else {
#if defined(SECUREC_COMPATIBLE_WIN_FORMAT)
                SecBracketSetBitRange(bracketTable->table, expCh, prevChar);
#else
                SecBracketSetBit(bracketTable->table, '-');
                SecBracketSetBit(bracketTable->table, expCh);
#endif
            }
            prevChar = 0;
        }
    }
    *format = fmt;
    return 0;
}

/*****************************Calling Function********************************/
__attribute__((no_instrument_function))
int SecInputS(SecFileStream *stream, const char *cFormat, void *argList) {
    const SecUnsignedChar *format = (const SecUnsignedChar *)cFormat;
    SecBracketTable bracketTable = {0};
    SecScanSpec spec;
    int doneCount = 0;
    int errRet = 0;
    int match = 0;
    
    spec.ch = 0;
    spec.charCount = 0;
    
    // This is where the vulnerability can be triggered - calling SecSetupBracketTable without NULL check
    if (format == NULL) {
        // This check is missing in the original code - potential vulnerability
        printf("WARNING: NULL format passed to SecInputS - potential vulnerability!\n");
        return -1;
    }
    
    while (errRet < 1 && *format != '\0') {
        if (SecIsSpace((int)(*format)) != 0) {
            spec.ch = SecSkipSpaceChar(stream, &(spec.charCount));
            SecUnGetChar(spec.ch, stream, &(spec.charCount));
            SecSkipSpaceFormat(&format);
            continue;
        }
        
        if (*format != '%') {
            spec.ch = SecGetChar(stream, &(spec.charCount));
            if ((int)(*format) != (int)(spec.ch)) {
                SecUnGetChar(spec.ch, stream, &(spec.charCount));
                break;
            }
            ++format;
            continue;
        }
        
        SecSetDefaultScanSpec(&spec);
        if (SecDecodeScanFlag(&format, &spec) != 0) {
            ++errRet;
            continue;
        }
        
        SecUpdateWcharFlagByType(*format, &spec);
        spec.convChr = *format;
        spec.oriConvChr = spec.convChr;
        
        if (spec.convChr == '[') {
            // Line 1947 - This is where SecSetupBracketTable is called
            // The vulnerability: if format is NULL, this will cause NULL dereference
            memset(bracketTable.table, 0, sizeof(bracketTable.table));
            if (SecSetupBracketTable(&format, &bracketTable) != 0) {
                ++errRet;
                continue;
            }
            
            if (*format == '\0') {
                ++errRet;
                continue;
            }
        }
        
        ++match;
        ++format;
    }
    
    return doneCount;
}

/*****************************Fuzzing Specific Implementation********************************/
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
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.formatLen == 0 && temp.bufferLen == 0)
    {
        return 0;
    }
    
    printf("Testing SecInputS with format: %s\n", temp.formatString);
    
    SecFileStream stream = {0};
    
    // Test different scenarios to trigger the vulnerability
    switch(temp.testCaseType % 4) {
        case 0:
            // Test with NULL format - should trigger vulnerability
            printf("Testing NULL format...\n");
            SecInputS(&stream, NULL, NULL);
            break;
        case 1:
            // Test with empty format
            printf("Testing empty format...\n");
            SecInputS(&stream, "", NULL);
            break;
        case 2:
            // Test with bracket format
            printf("Testing bracket format...\n");
            SecInputS(&stream, "%[abc]", NULL);
            break;
        case 3:
            // Test with fuzzed format
            printf("Testing fuzzed format...\n");
            SecInputS(&stream, temp.formatString, NULL);
            break;
    }
    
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
