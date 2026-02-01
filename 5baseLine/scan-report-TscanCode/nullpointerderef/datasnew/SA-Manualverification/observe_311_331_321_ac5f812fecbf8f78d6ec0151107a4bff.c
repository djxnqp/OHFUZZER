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
#define MAX_URI_LENGTH 64
#define MAX_PARAM_LENGTH 128

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 context_id;
    UINT32 observe_mutex;
    CHAR uri[MAX_URI_LENGTH];
    UINT32 uri_len;
    CHAR parameters[MAX_PARAM_LENGTH];
    UINT32 param_len;
    UINT32 watcherList_null;
    UINT32 targetP_null;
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

/* Simulated structure definitions for testing */
typedef struct Watcher {
    struct Watcher *next;
    CHAR *parameters;
} Watcher;

typedef struct Observed {
    CHAR uri[MAX_URI_LENGTH];
    struct Watcher *watcherList;
} Observed;

typedef struct Context {
    UINT32 observe_mutex;
} Context;

/* Mock functions */
__attribute__((no_instrument_function))
VOID atiny_mutex_lock(UINT32 mutex)
{
    printf("Mutex lock: %u\n", mutex);
}

__attribute__((no_instrument_function))
VOID atiny_mutex_unlock(UINT32 mutex)
{
    printf("Mutex unlock: %u\n", mutex);
}

__attribute__((no_instrument_function))
VOID lwm2m_notify_even(UINT32 module, UINT32 action, CHAR *uri, UINT32 size)
{
    printf("Notify event: module=%u, action=%u, uri=%s\n", module, action, uri);
}

__attribute__((no_instrument_function))
VOID lwm2m_free(VOID *ptr)
{
    printf("Free memory at: %p\n", ptr);
}

__attribute__((no_instrument_function))
VOID prv_unlinkObserved(Context *context, Observed *observed)
{
    printf("Unlink observed: uri=%s\n", observed->uri);
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.uri_len == 0 && temp.param_len == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    Context contextP;
    contextP.observe_mutex = temp.observe_mutex;
    
    Observed observedP;
    memcpy(observedP.uri, temp.uri, temp.uri_len < MAX_URI_LENGTH ? temp.uri_len : MAX_URI_LENGTH - 1);
    observedP.uri[temp.uri_len < MAX_URI_LENGTH ? temp.uri_len : MAX_URI_LENGTH - 1] = '\0';
    
    /* Set watcherList based on fuzz input */
    if (temp.watcherList_null) {
        observedP.watcherList = NULL;
    } else {
        /* Create a mock watcher list */
        Watcher *watcher = (Watcher *)LOS_MemAlloc(m_aucSysMem0, sizeof(Watcher));
        if (watcher != NULL) {
            watcher->next = NULL;
            if (temp.param_len > 0) {
                watcher->parameters = (CHAR *)LOS_MemAlloc(m_aucSysMem0, temp.param_len + 1);
                if (watcher->parameters != NULL) {
                    memcpy(watcher->parameters, temp.parameters, temp.param_len);
                    watcher->parameters[temp.param_len] = '\0';
                }
            } else {
                watcher->parameters = NULL;
            }
            observedP.watcherList = watcher;
        } else {
            observedP.watcherList = NULL;
        }
    }

    /* Simulate the vulnerable code path */
    Watcher *targetP = NULL;
    Watcher *parentP = observedP.watcherList;
    
    /* Simulate line 293 dereference - this is where the potential null dereference occurs */
    if (parentP != NULL) {
        targetP = parentP->next;
        if (targetP != NULL) {
            parentP->next = parentP->next->next;
        }
    }

    /* Simulate the vulnerable section starting at line 315 */
    if (targetP != NULL) {
        atiny_mutex_lock(contextP.observe_mutex);
        lwm2m_notify_even(0, 1, (char *)&(observedP.uri), sizeof(observedP.uri));
        
        if (targetP->parameters != NULL) {
            lwm2m_free(targetP->parameters);
        }
        lwm2m_free(targetP);
        
        /* This is the vulnerable line 321 - checking if watcherList is null after potential dereference */
        if (observedP.watcherList == NULL) {
            prv_unlinkObserved(&contextP, &observedP);
            lwm2m_free(&observedP);
        }
        
        atiny_mutex_unlock(contextP.observe_mutex);
    }

    /* Clean up */
    if (observedP.watcherList != NULL && !temp.watcherList_null) {
        if (observedP.watcherList->parameters != NULL) {
            lwm2m_free(observedP.watcherList->parameters);
        }
        lwm2m_free(observedP.watcherList);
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
