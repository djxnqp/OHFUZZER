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


/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 ssl_null_flag;          
    UINT32 conf_null_flag;         
    UINT32 ca_chain_null_flag;     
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
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.ssl_null_flag == 0 && temp.conf_null_flag == 0 && temp.ca_chain_null_flag == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    typedef struct {
        void *MBEDTLS_PRIVATE_conf;
        void *MBEDTLS_PRIVATE_p_bio;
        void *MBEDTLS_PRIVATE_p_timer;
    } mbedtls_ssl_context;
    
    typedef struct {
        void *MBEDTLS_PRIVATE_ca_chain;
        void *MBEDTLS_PRIVATE_p_rng;
    } mbedtls_ssl_config;
    
    mbedtls_ssl_context *ssl = NULL;
    mbedtls_ssl_config *conf = NULL;
    
    /* Create test objects based on fuzz input */
    if (temp.ssl_null_flag == 0) {
        ssl = (mbedtls_ssl_context *)LOS_MemAlloc(m_aucSysMem0, sizeof(mbedtls_ssl_context));
        if (ssl != NULL) {
            memset(ssl, 0, sizeof(mbedtls_ssl_context));
            
            if (temp.conf_null_flag == 0) {
                conf = (mbedtls_ssl_config *)LOS_MemAlloc(m_aucSysMem0, sizeof(mbedtls_ssl_config));
                if (conf != NULL) {
                    memset(conf, 0, sizeof(mbedtls_ssl_config));
                    ssl->MBEDTLS_PRIVATE_conf = conf;
                    
                    if (temp.ca_chain_null_flag == 0) {
                        void *ca_chain = LOS_MemAlloc(m_aucSysMem0, 64);
                        if (ca_chain != NULL) {
                            conf->MBEDTLS_PRIVATE_ca_chain = ca_chain;
                        }
                    }
                }
            }
        }
    }
    
    /* Execution (required, write based on actual situation) */
    /* Simulate the vulnerable code path at line 361 */
    if (ssl != NULL) {
        conf = (mbedtls_ssl_config *)ssl->MBEDTLS_PRIVATE_conf;
        
        #if defined(MBEDTLS_X509_CRT_PARSE_C)
        /* This is the vulnerable line - potential null pointer dereference */
        if (conf != NULL) {
            void *cacert = (void *)conf->MBEDTLS_PRIVATE_ca_chain;
            printf("cacert pointer: %p\n", cacert);
        } else {
            printf("conf is NULL, skipping cacert assignment\n");
        }
        #endif
    }
    
    /* Cleanup */
    if (ssl != NULL) {
        if (ssl->MBEDTLS_PRIVATE_conf != NULL) {
            if (((mbedtls_ssl_config *)ssl->MBEDTLS_PRIVATE_conf)->MBEDTLS_PRIVATE_ca_chain != NULL) {
                LOS_MemFree(m_aucSysMem0, ((mbedtls_ssl_config *)ssl->MBEDTLS_PRIVATE_conf)->MBEDTLS_PRIVATE_ca_chain);
            }
            LOS_MemFree(m_aucSysMem0, ssl->MBEDTLS_PRIVATE_conf);
        }
        LOS_MemFree(m_aucSysMem0, ssl);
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
