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
    UINT32 conf_null_flag;  // 0: conf不为NULL, 1: conf为NULL
    UINT32 ssl_valid_flag;  // 0: ssl结构有效, 1: ssl结构无效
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

// 模拟mbedtls_ssl_config结构
typedef struct {
    VOID *ca_chain;
    VOID *p_rng;
} mbedtls_ssl_config;

// 模拟mbedtls_ssl_context结构
typedef struct {
    mbedtls_ssl_config *conf;
    VOID *p_bio;
    VOID *p_timer;
} mbedtls_ssl_context;

// 模拟mbedtls_ctr_drbg_context结构
typedef struct {
    VOID *p_entropy;
} mbedtls_ctr_drbg_context;

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    mbedtls_ssl_context *ssl = NULL;
    mbedtls_ssl_config *conf = NULL;
    mbedtls_ctr_drbg_context *ctr_drbg = NULL;
    VOID *entropy = NULL;

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.conf_null_flag == 0 && temp.ssl_valid_flag == 0)
    {
        return 0;
    }

    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Fuzz test: conf_null_flag=%u, ssl_valid_flag=%u\n", 
           temp.conf_null_flag, temp.ssl_valid_flag);

    /* 根据模糊测试输入创建不同的测试场景 */
    if (temp.ssl_valid_flag == 0) {
        // 创建有效的ssl结构
        ssl = (mbedtls_ssl_context *)LOS_MemAlloc(m_aucSysMem0, sizeof(mbedtls_ssl_context));
        if (ssl != NULL) {
            memset(ssl, 0, sizeof(mbedtls_ssl_context));
            
            if (temp.conf_null_flag == 0) {
                // conf不为NULL的情况
                conf = (mbedtls_ssl_config *)LOS_MemAlloc(m_aucSysMem0, sizeof(mbedtls_ssl_config));
                if (conf != NULL) {
                    memset(conf, 0, sizeof(mbedtls_ssl_config));
                    ssl->conf = conf;
                }
            } else {
                // conf为NULL的情况
                ssl->conf = NULL;
            }
        }
    } else {
        // 创建无效的ssl结构或NULL指针
        ssl = NULL;
    }

    /* Execution (required, write based on actual situation) */
    // 模拟漏洞代码的执行流程
    if (ssl != NULL) {
        conf = ssl->conf;  // 第357行：解引用ssl获取conf
        
        // 第361行：在检查conf是否为NULL之前已经解引用
        #if defined(MBEDTLS_X509_CRT_PARSE_C)
        VOID *cacert = NULL;
        if (conf != NULL) {  // 第364行：检查conf是否为NULL
            cacert = conf->ca_chain;  // 第361行模拟：conf->ca_chain
        }
        #endif
        
        if (conf != NULL) {  // 第364行：检查conf是否为NULL
            ctr_drbg = conf->p_rng;  // 第365行：conf->p_rng
            if (ctr_drbg != NULL) {
                entropy = ctr_drbg->p_entropy;  // 第367行
            }
        }
        
        printf("Test completed: conf=%p, ctr_drbg=%p, entropy=%p\n", 
               conf, ctr_drbg, entropy);
        
        // 清理分配的内存
        if (conf != NULL) {
            LOS_MemFree(m_aucSysMem0, conf);
        }
        LOS_MemFree(m_aucSysMem0, ssl);
    } else {
        printf("Test with NULL ssl context\n");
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
