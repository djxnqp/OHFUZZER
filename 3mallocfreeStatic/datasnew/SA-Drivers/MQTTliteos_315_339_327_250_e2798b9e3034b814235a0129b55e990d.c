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
#include "MQTTliteos.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_ADDR_LEN 256
#define MAX_PORT_STR_LEN 16

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char addr[MAX_ADDR_LEN];
    int port;
    int security_type;
    int get_security_info_ret;
} FuzzInput;

/*****************************Mock Functions********************************/
__attribute__((no_instrument_function))
mqtt_security_info_s* mock_get_security_info(void* param)
{
    static mqtt_security_info_s mock_info;
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    
    mock_info.security_type = fuzzInput->security_type;
    return &mock_info;
}

__attribute__((no_instrument_function))
int mock_atiny_net_connect(atiny_net_context *ctx, const char *addr, const char *port_str, int proto)
{
    // Simulate connection failure to trigger the malloc leak path
    return -1;
}

__attribute__((no_instrument_function))
void* mock_atiny_malloc(size_t size)
{
    return LOS_MemAlloc(m_aucSysMem0, size);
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
    Network network;
    int ret;
    
    /* Extract the test case from shared memory */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return */
    if(temp.addr[0] == 0 && temp.port == 0)
    {
        return 0;
    }
    
    /* Parameter initialization */
    network.get_security_info = mock_get_security_info;
    network.param = NULL;
    
    /* Execution - call NetworkConnect which will call los_mqtt_connect */
    printf("Testing NetworkConnect with addr: %s, port: %d, security_type: %d\n", 
           temp.addr, temp.port, temp.security_type);
    
    /* Set security type to trigger los_mqtt_connect call */
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    fuzzInput->security_type = MQTT_SECURITY_TYPE_NONE;
    
    ret = NetworkConnect(&network, temp.addr, temp.port);
    
    printf("NetworkConnect returned: %d\n", ret);
    
    /* Check if memory leak occurred by examining memory pool */
    print_memory_pool_info(m_aucSysMem0, "System Main Pool");
    
    /* Notify test case generator that current test has ended */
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
