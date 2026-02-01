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
#define MAX_DICT_LENGTH 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    unsigned char dictionary[MAX_DICT_LENGTH];
    unsigned int dictLength;
    int wrap_mode;
    int stream_mode;
    int window_bits;
    int have_window;
} FuzzInput;

/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

/* Simple inflate_state structure simulation */
typedef struct {
    unsigned char *window;
    unsigned int wsize;
    unsigned int wnext;
    unsigned int whave;
    int wrap;
    int mode;
    int wbits;
} simple_inflate_state;

/* Simulated updatewindow function to test the NULL pointer vulnerability */
__attribute__((no_instrument_function))
int updatewindow(void *strm, const unsigned char *end, unsigned int copy)
{
    simple_inflate_state *state = (simple_inflate_state *)strm;
    
    /* This is where the potential NULL pointer dereference occurs */
    /* The original code does: zmemcpy(state->window, end - state->wsize, state->wsize); */
    /* If end is NULL, then end - state->wsize will cause issues */
    
    if (end == NULL) {
        printf("ERROR: NULL pointer passed to updatewindow - potential crash!\n");
        return 1; // Simulate error condition
    }
    
    if (state->window == NULL) {
        state->window = (unsigned char *)LOS_MemAlloc(m_aucSysMem0, 1U << state->wbits);
        if (state->window == NULL) return 1;
    }
    
    if (state->wsize == 0) {
        state->wsize = 1U << state->wbits;
        state->wnext = 0;
        state->whave = 0;
    }
    
    if (copy >= state->wsize) {
        memcpy(state->window, end - state->wsize, state->wsize);
        state->wnext = 0;
        state->whave = state->wsize;
    } else {
        unsigned int dist = state->wsize - state->wnext;
        if (dist > copy) dist = copy;
        memcpy(state->window + state->wnext, end - copy, dist);
        copy -= dist;
        if (copy) {
            memcpy(state->window, end - copy, copy);
            state->wnext = copy;
            state->whave = state->wsize;
        } else {
            state->wnext += dist;
            if (state->wnext == state->wsize) state->wnext = 0;
            if (state->whave < state->wsize) state->whave += dist;
        }
    }
    return 0;
}

/* Simulated inflateSetDictionary function */
__attribute__((no_instrument_function))
int inflateSetDictionary(void *strm, const unsigned char *dictionary, unsigned int dictLength)
{
    simple_inflate_state *state = (simple_inflate_state *)strm;
    
    if (state->wrap != 0 && state->mode != 1) // DICT mode simulated as 1
        return -2; // Z_STREAM_ERROR
    
    /* This is the vulnerable call - dictionary + dictLength could be NULL */
    int ret = updatewindow(strm, dictionary + dictLength, dictLength);
    if (ret) {
        state->mode = 2; // MEM mode
        return -4; // Z_MEM_ERROR
    }
    
    state->mode = 3; // HAVEDICT mode
    return 0; // Z_OK
}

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
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.dictLength == 0)
    {
        return 0;
    }
    
    /* Parameter initialization */
    simple_inflate_state state;
    memset(&state, 0, sizeof(simple_inflate_state));
    
    state.wrap = temp.wrap_mode;
    state.mode = temp.stream_mode;
    state.wbits = temp.window_bits;
    
    if (temp.have_window) {
        state.window = (unsigned char *)LOS_MemAlloc(m_aucSysMem0, 1U << state.wbits);
        if (state.window == NULL) {
            goto cleanup;
        }
        state.wsize = 1U << state.wbits;
    }
    
    /* Test case 1: Normal dictionary */
    printf("Testing with normal dictionary...\n");
    int result1 = inflateSetDictionary(&state, temp.dictionary, temp.dictLength);
    printf("inflateSetDictionary result: %d\n", result1);
    
    /* Test case 2: NULL dictionary to trigger potential NULL pointer dereference */
    printf("Testing with NULL dictionary...\n");
    int result2 = inflateSetDictionary(&state, NULL, temp.dictLength);
    printf("inflateSetDictionary with NULL dictionary result: %d\n", result2);
    
    /* Test case 3: Dictionary with NULL end pointer scenario */
    printf("Testing edge case with zero length...\n");
    int result3 = inflateSetDictionary(&state, temp.dictionary, 0);
    printf("inflateSetDictionary with zero length result: %d\n", result3);

cleanup:
    /* Clean up allocated memory */
    if (state.window != NULL) {
        LOS_MemFree(m_aucSysMem0, state.window);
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
