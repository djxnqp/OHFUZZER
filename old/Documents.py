Task_APIs = {
    "usage_scenario" : "任务创建后，内核可以执行锁任务调度，解锁任务调度，挂起，恢复，延时等操作，同时也可以设置任务优先级，获取任务优先级。",
    "announcements" : '''
    执行Idle任务时，会对之前已删除任务的任务控制块和任务栈进行回收。
    任务名是指针，并没有分配空间，在设置任务名时，禁止将局部变量的地址赋值给任务名指针。
    任务栈的大小按16字节大小或者sizeof(UINTPTR) * 2对齐。确定任务栈大小的原则是，够用就行，多了浪费，少了任务栈溢出。
    挂起当前任务时，如果任务已经被锁定，则无法挂起。
    Idle任务及软件定时器任务不能被挂起或者删除。
    在中断处理函数中或者在锁任务的情况下，执行LOS_TaskDelay会失败。
    锁任务调度，并不关中断，因此任务仍可被中断打断。
    锁任务调度必须和解锁任务调度配合使用。
    设置任务优先级时可能会发生任务调度。
    可配置的系统最大任务数是指：整个系统的任务总个数，而非用户能使用的任务个数。例如：系统软件定时器多占用一个任务资源，那么用户能使用的任务资源就会减少一个。
    LOS_CurTaskPriSet和LOS_TaskPriSet接口不能在中断中使用，也不能用于修改软件定时器任务的优先级。
    LOS_TaskPriGet接口传入的task ID对应的任务未创建或者超过最大任务数，统一返回0xffff。
    在删除任务时要保证任务申请的资源（如互斥锁、信号量等）已被释放。
    在多核模式下，锁任务调度只能锁住当前核的调度器，其他核仍然能正常调度。
    在多核模式下，由于跨核间任务的删除或挂起是异步执行的，因此操作的返回值并不代表最终操作的结果，仅代表上述请求已经发出。同时执行完成会存在延时。
    在多核模式下，如果开启任务跨核删除同步的功能（LOSCFG_KERNEL_SMP_TASK_SYNC选项），则跨核删除任务时，需要等待目标任务删除后才会返回结果，如果在设定的时间内未成功将任务删除，则会返回LOS_ERRNO_TSK_MP_SYNC_FAILED错误。开启该功能后，每个任务会增加1个信号量的开销。
    ''',
    "examples":['''
        UINT32 g_taskHiId;
        UINT32 g_taskLoId;
        #define TSK_PRIOR_HI 4
        #define TSK_PRIOR_LO 5

        UINT32 Example_TaskHi(VOID)
        {
            UINT32 ret;

            printf("Enter TaskHi Handler.\r\n");

            /* 延时2个Tick，延时后该任务会挂起，执行剩余任务中最高优先级的任务(g_taskLoId任务) */
            ret = LOS_TaskDelay(2);
            if (ret != LOS_OK) {
                printf("Delay Task Failed.\r\n");
                return LOS_NOK;
            }

            /* 2个Tick时间到了后，该任务恢复，继续执行 */
            printf("TaskHi LOS_TaskDelay Done.\r\n");

            /* 挂起自身任务 */
            ret = LOS_TaskSuspend(g_taskHiId);
            if (ret != LOS_OK) {
                printf("Suspend TaskHi Failed.\r\n");
                return LOS_NOK;
            }
            printf("TaskHi LOS_TaskResume Success.\r\n");

            return ret;
        }

        /* 低优先级任务入口函数 */
        UINT32 Example_TaskLo(VOID)
        {
            UINT32 ret;

            printf("Enter TaskLo Handler.\r\n");

            /* 延时2个Tick，延时后该任务会挂起，执行剩余任务中最高优先级的任务(背景任务) */
            ret = LOS_TaskDelay(2);
            if (ret != LOS_OK) {
                printf("Delay TaskLo Failed.\r\n");
                return LOS_NOK;
            }

            printf("TaskHi LOS_TaskSuspend Success.\r\n");

            /* 恢复被挂起的任务g_taskHiId */
            ret = LOS_TaskResume(g_taskHiId);
            if (ret != LOS_OK) {
                printf("Resume TaskHi Failed.\r\n");
                return LOS_NOK;
            }

            printf("TaskHi LOS_TaskDelete Success.\r\n");

            return ret;
        }

        /* 任务测试入口函数，创建两个不同优先级的任务 */
        UINT32 Example_TskCaseEntry(VOID)
        {
            UINT32 ret;
            TSK_INIT_PARAM_S initParam;

            /* 锁任务调度，防止新创建的任务比本任务高而发生调度 */
            LOS_TaskLock();

            printf("LOS_TaskLock() Success!\r\n");

            initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_TaskHi;
            initParam.usTaskPrio = TSK_PRIOR_HI;
            initParam.pcName = "TaskHi";
            initParam.uwStackSize = LOSCFG_TASK_MIN_STACK_SIZE;
            initParam.uwResved   = LOS_TASK_STATUS_DETACHED;
            /* 创建高优先级任务，由于锁任务调度，任务创建成功后不会马上执行 */
            ret = LOS_TaskCreate(&g_taskHiId, &initParam);
            if (ret != LOS_OK) {
                LOS_TaskUnlock();

                printf("Example_TaskHi create Failed!\r\n");
                return LOS_NOK;
            }

            printf("Example_TaskHi create Success!\r\n");

            initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_TaskLo;
            initParam.usTaskPrio = TSK_PRIOR_LO;
            initParam.pcName = "TaskLo";
            initParam.uwStackSize = LOSCFG_TASK_MIN_STACK_SIZE;
            initParam.uwResved   = LOS_TASK_STATUS_DETACHED;

            /* 创建低优先级任务，由于锁任务调度，任务创建成功后不会马上执行 */
            ret = LOS_TaskCreate(&g_taskLoId, &initParam);
            if (ret != LOS_OK) {
                LOS_TaskUnlock();

                printf("Example_TaskLo create Failed!\r\n");
                return LOS_NOK;
            }

            printf("Example_TaskLo create Success!\r\n");

            /* 解锁任务调度，此时会发生任务调度，执行就绪队列中最高优先级任务 */
            LOS_TaskUnlock();

            return LOS_OK;
        }

        编译运行得到的结果为：

        LOS_TaskLock() Success!
        Example_TaskHi create Success!
        Example_TaskLo create Success!
        Enter TaskHi Handler.
        Enter TaskLo Handler.
        TaskHi LOS_TaskDelay Done.
        TaskHi LOS_TaskSuspend Success.
        TaskHi LOS_TaskResume Success.
        TaskHi LOS_TaskDelete Success.
    ''',
    '''
        UINT32 g_taskLoId;
        UINT32 g_taskHiId;
        #define TSK_PRIOR_HI 4
        #define TSK_PRIOR_LO 5

        UINT32 Example_TaskHi(VOID)
        {
            UINT32 ret;

            printf("[cpu%d] Enter TaskHi Handler.\r\n", ArchCurrCpuid());

            /* 延时2个Tick，延时后该任务会挂起，执行剩余任务中最高优先级的任务(g_taskLoId任务) */
            ret = LOS_TaskDelay(2);
            if (ret != LOS_OK) {
                printf("Delay Task Failed.\r\n");
                return LOS_NOK;
            }

            /* 2个Tick后，该任务恢复，继续执行 */
            printf("TaskHi LOS_TaskDelay Done.\r\n");

            /* 挂起自身任务 */
            ret = LOS_TaskSuspend(g_taskHiId);
            if (ret != LOS_OK) {
                printf("Suspend TaskHi Failed.\r\n");
                return LOS_NOK;
            }
            printf("TaskHi LOS_TaskResume Success.\r\n");
            return ret;
        }

        /* 低优先级任务入口函数 */
        UINT32 Example_TaskLo(VOID)
        {
            UINT32 ret;

            printf("[cpu%d] Enter TaskLo Handler.\r\n", ArchCurrCpuid());

            /* 延时2个Tick，延时后该任务会挂起，执行剩余任务中就高优先级的任务(背景任务) */
            ret = LOS_TaskDelay(2);
            if (ret != LOS_OK) {
                printf("Delay TaskLo Failed.\r\n");
                return LOS_NOK;
            }

            printf("TaskHi LOS_TaskDelete Success.\r\n");
            return ret;
        }

        /* 任务测试入口函数，创建两个不同优先级的任务 */
        UINT32 Example_TskCaseEntry(VOID)
        {
            UINT32 ret;
            TSK_INIT_PARAM_S initParam = {0};

            /* 锁任务调度 */
            LOS_TaskLock();

            printf("LOS_TaskLock() Success on cpu%d!\r\n", ArchCurrCpuid());

            initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_TaskHi;
            initParam.usTaskPrio = TSK_PRIOR_HI;
            initParam.pcName = "TaskHi";
            initParam.uwStackSize = LOSCFG_TASK_MIN_STACK_SIZE;
            initParam.uwResved   = LOS_TASK_STATUS_DETACHED;
        #ifdef LOSCFG_KERNEL_SMP
            /* 绑定高优先级任务到CPU1运行 */
            initParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
        #endif
            /* 创建高优先级任务，由于CPU1的调度器被锁，任务创建成功后不会马上执行 */
            ret = LOS_TaskCreate(&g_taskHiId, &initParam);
            if (ret != LOS_OK) {
                LOS_TaskUnlock();

                printf("Example_TaskHi create Failed!\r\n");
                return LOS_NOK;
            }

            printf("Example_TaskHi create Success!\r\n");

            initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_TaskLo;
            initParam.usTaskPrio = TSK_PRIOR_LO;
            initParam.pcName = "TaskLo";
            initParam.uwStackSize = LOSCFG_TASK_MIN_STACK_SIZE;
            initParam.uwResved   = LOS_TASK_STATUS_DETACHED;
        #ifdef LOSCFG_KERNEL_SMP
            /* 低优先级任务不设置CPU亲和性 */
            initParam.usCpuAffiMask = 0;
        #endif
            /* 创建低优先级任务，尽管锁任务调度，但是由于该任务没有绑定该处理器，任务创建成功后可以马上在其他CPU执行 */
            ret = LOS_TaskCreate(&g_taskLoId, &initParam);
            if (ret != LOS_OK) {
                LOS_TaskUnlock();

                printf("Example_TaskLo create Failed!\r\n");
                return LOS_NOK;
            }

            printf("Example_TaskLo create Success!\r\n");

            /* 解锁任务调度，此时会发生任务调度，执行就绪列表中最高优先级任务 */
            LOS_TaskUnlock();

            return LOS_OK;
        }
        编译运行得到的结果为：
        LOS_TaskLock() success on cpu1!
        Example_TaskHi create Success!
        Example_TaskLo create Success!
        [cpu2] Enter TaskLo Handler.
        [cpu1] Enter TaskHi Handler.
        TaskHi LOS_TaskDelete Success.
        TaskHi LOS_TaskDelay Done.
    ''',
    ],
    "APIs": [
    {
      "api_name": "LOS_TaskCreateOnly",
      "api_des": "创建任务，并使该任务进入suspend状态，不对该任务进行调度。如果需要调度，可以调用LOS_TaskResume使该任务进入ready状态"
    },
    {
      "api_name": "LOS_TaskCreate",
      "api_des": "创建任务，并使该任务进入ready状态，如果就绪队列中没有更高优先级的任务，则运行该任务"
    },
    {
      "api_name": "LOS_TaskCreateOnlyStatic",
      "api_des": "创建任务，任务栈由用户传入，并使该任务进入suspend状态，不对该任务进行调度。如果需要调度，可以调用LOS_TaskResume使该任务进入ready状态"
    },
    {
      "api_name": "LOS_TaskCreateStatic",
      "api_des": "创建任务，任务栈由用户传入，并使该任务进入ready状态，如果就绪队列中没有更高优先级的任务，则运行该任务"
    },
    {
      "api_name": "LOS_TaskDelete",
      "api_des": "删除指定的任务"
    },
    {
      "api_name": "LOS_TaskResume",
      "api_des": "恢复挂起的任务，使该任务进入ready状态"
    },
    {
      "api_name": "LOS_TaskSuspend",
      "api_des": "挂起指定的任务，然后切换任务"
    },
    {
      "api_name": "LOS_TaskDelay",
      "api_des": "任务延时等待，释放CPU，等待时间到期后该任务会重新进入ready状态"
    },
    {
      "api_name": "LOS_TaskYield",
      "api_des": "当前任务释放CPU，并将其移到具有相同优先级的就绪任务队列的末尾"
    },
    {
      "api_name": "LOS_TaskLock",
      "api_des": "锁任务调度，但任务仍可被中断打断"
    },
    {
      "api_name": "LOS_TaskUnlock",
      "api_des": "解锁任务调度"
    },
    {
      "api_name": "LOS_CurTaskPriSet",
      "api_des": "设置当前任务的优先级"
    },
    {
      "api_name": "LOS_TaskPriSet",
      "api_des": "设置指定任务的优先级"
    },
    {
      "api_name": "LOS_TaskPriGet",
      "api_des": "获取指定任务的优先级"
    },
    {
      "api_name": "LOS_TaskCpuAffiSet",
      "api_des": "设置指定任务的运行cpu集合（该函数仅在SMP模式下支持）"
    },
    {
      "api_name": "LOS_TaskResRecycle",
      "api_des": "回收所有待回收的任务栈资源"
    },
    {
      "api_name": "LOS_CurTaskIDGet",
      "api_des": "获取当前任务的ID"
    },
    {
      "api_name": "LOS_TaskInfoGet",
      "api_des": "获取指定任务的信息，包括任务状态、优先级、任务栈大小、栈顶指针SP、任务入口函数、已使用的任务栈大小等"
    },
    {
      "api_name": "LOS_TaskCpuAffiGet",
      "api_des": "获取指定任务的运行cpu集合（该函数仅在SMP模式下支持）"
    },
    {
      "api_name": "LOS_TaskSwitchHookReg",
      "api_des": "注册任务上下文切换的钩子函数。只有开启LOSCFG_BASE_CORE_TSK_MONITOR宏开关后，这个钩子函数才会在任务发生上下文切换时被调用"
    },
    {
      "api_name": "LOS_IdleHandlerHookReg",
      "api_des": "注册空闲任务钩子函数，当系统空闲时调用"
    }
  ],

  "development_process":'''
    1.锁任务调度LOS_TaskLock，防止高优先级任务调度。
    2.创建任务LOS_TaskCreate，或静态创建任务LOS_TaskCreateStatic（需要打开LOSCFG_TASK_STATIC_ALLOCATION宏）。
    3.解锁任务LOS_TaskUnlock，让任务按照优先级进行调度。
    4.延时任务LOS_TaskDelay，任务延时等待。
    5.挂起指定的任务LOS_TaskSuspend，任务挂起等待恢复操作。
    6.恢复挂起的任务LOS_TaskResume。
  '''

}



DynamicMemory_APIs = {
    "usage_scenario" : "动态内存管理的主要工作是动态分配并管理用户申请到的内存区间。动态内存管理主要用于用户需要使用大小不等的内存块的场景。当用户需要使用内存时，可以通过操作系统的动态内存申请函数索取指定大小的内存块，一旦使用完毕，通过动态内存释放函数归还所占用内存，使之可以重复使用。",
    "announcements" : '''
    由于动态内存管理需要管理控制块数据结构来管理内存，这些数据结构会额外消耗内存，故实际用户可使用内存总量小于配置项OS_SYS_MEM_SIZE的大小。
    对齐分配内存接口LOS_MemAllocAlign/LOS_MemMallocAlign因为要进行地址对齐，可能会额外消耗部分内存，故存在一些遗失内存，当系统释放该对齐内存时，同时回收由于对齐导致的遗失内存。
    重新分配内存接口LOS_MemRealloc/LOS_MemMrealloc如果分配成功，系统会自己判定是否需要释放原来申请的内存，并返回重新分配的内存地址。如果重新分配失败，原来的内存保持不变，并返回NULL。禁止使用pPtr = LOS_MemRealloc(pool, pPtr, uwSize)，即：不能使用原来的旧内存地址pPtr变量来接收返回值。
    对同一块内存多次调用LOS_MemFree/LOS_MemMfree时，第一次会返回成功，但对同一块内存多次重复释放会导致非法指针操作，结果不可预知。
    由于动态内存管理的内存节点控制块结构体LosMemDynNode中，成员sizeAndFlag的数据类型为UINT32，高两位为标志位，余下的30位表示内存结点大小，因此用户初始化内存池的大小不能超过1G，否则会出现不可预知的结果。
    ''',
    "examples":['''
        #define TEST_POOL_SIZE (2*1024*1024)
        UINT8 g_testPool[TEST_POOL_SIZE];

        VOID Example_DynMem(VOID)
        {
            UINT32 *mem = NULL;
            UINT32 ret;

            ret = LOS_MemInit(g_testPool, TEST_POOL_SIZE);
            if (LOS_OK  == ret) {
                dprintf("内存池初始化成功!\n");
            } else {
                dprintf("内存池初始化失败!\n");
                return;
            }

            /*分配内存*/
            mem = (UINT32 *)LOS_MemAlloc(g_testPool, 4);
            if (NULL == mem) {
                dprintf("内存分配失败!\n");
                return;
            }
            dprintf("内存分配成功\n");

            /*赋值*/
            *mem = 828;
            dprintf("*mem = %d\n", *mem);

            /*释放内存*/
            ret = LOS_MemFree(g_testPool, mem);
            if (LOS_OK == ret) {
                dprintf("内存释放成功!\n");
            } else {
                dprintf("内存释放失败!\n");
            }

            return;
        }
        输出结果如下：

        内存池初始化成功!
        内存分配成功
        *mem = 828
        内存释放成功!
    '''
    ],
   "APIs": [
    {
      "api_name": "LOS_MemInit",
      "api_des": "初始化一块指定的动态内存池，大小为size"
    },
    {
      "api_name": "LOS_MemDeInit",
      "api_des": "删除指定内存池，仅打开LOSCFG_MEM_MUL_POOL时有效"
    },
    {
      "api_name": "LOS_MemAlloc",
      "api_des": "从指定动态内存池中申请size长度的内存"
    },
    {
      "api_name": "LOS_MemFree",
      "api_des": "释放已申请的内存"
    },
    {
      "api_name": "LOS_MemRealloc",
      "api_des": "按size大小重新分配内存块，并将原内存块内容拷贝到新内存块。如果新内存块申请成功，则释放原内存块"
    },
    {
      "api_name": "LOS_MemAllocAlign",
      "api_des": "从指定动态内存池中申请长度为size且地址按boundary字节对齐的内存"
    },
    {
      "api_name": "LOS_MemPoolSizeGet",
      "api_des": "获取指定动态内存池的总大小"
    },
    {
      "api_name": "LOS_MemTotalUsedGet",
      "api_des": "获取指定动态内存池的总使用量大小"
    },
    {
      "api_name": "LOS_MemInfoGet",
      "api_des": "获取指定内存池的内存结构信息，包括空闲内存大小、已使用内存大小、空闲内存块数量、已使用的内存块数量、最大的空闲内存块大小"
    },
    {
      "api_name": "LOS_MemPoolList",
      "api_des": "打印系统中已初始化的所有内存池，包括内存池的起始地址、内存池大小、空闲内存总大小、已使用内存总大小、最大的空闲内存块大小、空闲内存块数量、已使用的内存块数量。仅打开LOSCFG_MEM_MUL_POOL时有效"
    },
    {
      "api_name": "LOS_MemFreeBlksGet",
      "api_des": "获取指定内存池的空闲内存块数量"
    },
    {
      "api_name": "LOS_MemUsedBlksGet",
      "api_des": "获取指定内存池已使用的内存块数量"
    },
    {
      "api_name": "LOS_MemTaskIdGet",
      "api_des": "获取申请了指定内存块的任务ID"
    },
    {
      "api_name": "LOS_MemLastUsedGet",
      "api_des": "获取内存池最后一个已使用内存块的结束地址"
    },
    {
      "api_name": "LOS_MemNodeSizeCheck",
      "api_des": "获取指定内存块的总大小和可用大小，仅打开LOSCFG_BASE_MEM_NODE_SIZE_CHECK时有效"
    },
    {
      "api_name": "LOS_MemFreeNodeShow",
      "api_des": "打印指定内存池的空闲内存块的大小及数量"
    },
    {
      "api_name": "LOS_MemIntegrityCheck",
      "api_des": "对指定内存池做完整性检查，仅打开LOSCFG_BASE_MEM_NODE_INTEGRITY_CHECK时有效"
    },
    {
      "api_name": "LOS_MemCheckLevelSet",
      "api_des": "设置内存检查级别"
    },
    {
      "api_name": "LOS_MemCheckLevelGet",
      "api_des": "获取内存检查级别"
    },
    {
      "api_name": "LOS_MemMalloc",
      "api_des": "从指定动态内存池分配size长度的内存给指定模块，并纳入模块统计"
    },
    {
      "api_name": "LOS_MemMfree",
      "api_des": "释放已经申请的内存块，并纳入模块统计"
    },
    {
      "api_name": "LOS_MemMallocAlign",
      "api_des": "从指定动态内存池中申请长度为size且地址按boundary字节对齐的内存给指定模块，并纳入模块统计"
    },
    {
      "api_name": "LOS_MemMrealloc",
      "api_des": "按size大小重新分配内存块给指定模块，并将原内存块内容拷贝到新内存块，同时纳入模块统计。如果新内存块申请成功，则释放原内存块"
    },
    {
      "api_name": "LOS_MemMusedGet",
      "api_des": "获取指定模块的内存使用量，仅打开LOSCFG_MEM_MUL_MODULE时有效"
    }
  ],

  "development_process":'''
    1. 初始化LOS_MemInit。
   初始一个内存池后生成一个内存池控制头、尾节点EndNode，剩余的内存被标记为FreeNode内存节点。注：EndNode作为内存池末尾的节点，size为0。

1. 申请任意大小的动态内存LOS_MemAlloc。
   判断动态内存池中是否存在大于申请量大小的空闲内存块空间，若存在，则划出一块内存块，以指针形式返回，若不存在，返回NULL。如果空闲内存块大于申请量，需要对内存块进行分割，剩余的部分作为空闲内存块挂载到空闲内存链表上。

1. 释放动态内存LOS_MemFree。
   回收内存块，供下一次使用。调用LOS_MemFree释放内存块，则会回收内存块，并且将其标记为FreeNode。在回收内存块时，相邻的FreeNode会自动合并。
  '''

}



StaticMemory_APIs = {
    "usage_scenario" : "当用户需要使用固定长度的内存时，可以通过静态内存分配的方式获取内存，一旦使用完毕，通过静态内存释放函数归还所占用内存，使之可以重复使用。",
    "announcements" : '''
        静态内存池区域，如果是通过动态内存分配方式获得的，在不需要静态内存池时，需要释放该段内存，避免发生内存泄露。
    ''',
    "examples":['''
        VOID Example_StaticMem(VOID)
        {
            UINT32 *mem = NULL;
            UINT32 blkSize = 10;
            UINT32 boxSize = 100;
            UINT32 boxMem[1000];
            UINT32 ret;

            ret = LOS_MemboxInit(&boxMem[0], boxSize, blkSize);
            if(ret != LOS_OK) {
                printf("内存池初始化失败!\n");
                return;
            } else {
                printf("内存池初始化成功!\n");
            }

            /*申请内存块*/
            mem = (UINT32 *)LOS_MemboxAlloc(boxMem);
            if (NULL == mem) {
                printf("内存分配失败!\n");
                return;
            }
            printf("内存分配成功\n");

            /*赋值*/
            *mem = 828;
            printf("*mem = %d\n", *mem);

            /*清除内存内容*/
            LOS_MemboxClr(boxMem, mem);
            printf("清除内存内容成功\n *mem = %d\n", *mem);

            /*释放内存*/
            ret = LOS_MemboxFree(boxMem, mem);
            if (LOS_OK == ret) {
                printf("内存释放成功!\n");
            } else {
                printf("内存释放失败!\n");
            }

            return;
        }

        输出结果如下：
        内存池初始化成功!
        内存分配成功
        *mem = 828
        清除内存内容成功
        *mem = 0
        内存释放成功!
    '''
    ],
    "APIs": [
        {
        "api_name": "LOS_MemboxInit",
        "api_des": "初始化一个静态内存池，根据入参设定其起始地址、总大小及每个内存块大小"
        },
        {
        "api_name": "LOS_MemboxClr",
        "api_des": "清零指定静态内存块的内容"
        },
            {
        "api_name": "LOS_MemboxAlloc",
        "api_des": "从指定的静态内存池中申请一块静态内存块"
        },
        {
        "api_name": "LOS_MemboxFree",
        "api_des": "释放指定的一块静态内存块"
        },
            {
        "api_name": "LOS_MemboxStatisticsGet",
        "api_des": "获取指定静态内存池的信息，包括内存池中总内存块数量、已经分配出去的内存块数量、每个内存块的大小"
        },
        {
        "api_name": "LOS_ShowBox",
        "api_des": "打印指定静态内存池所有节点信息（打印等级是LOS_INFO_LEVEL），包括内存池起始地址、内存块大小、总内存块数量、每个空闲内存块的起始地址、所有内存块的起始地址"
        }
    ],

  "development_process":'''
        1. 规划一片内存区域作为静态内存池。
        2. 调用LOS_MemboxInit初始化静态内存池。
        初始化会将入参指定的内存区域分割为N块（N值取决于静态内存总大小和块大小），将所有内存块挂到空闲链表，在内存起始处放置控制头。
        3. 调用LOS_MemboxAlloc接口分配静态内存。
        系统将会从空闲链表中获取第一个空闲块，并返回该内存块的起始地址。
        4. 调用LOS_MemboxClr接口。
        将入参地址对应的内存块清零。
        5. 调用LOS_MemboxFree接口。
        将该内存块加入空闲链表。
  '''

}



Hwi_APIs = {
    "usage_scenario" : "当有中断请求产生时，CPU暂停当前的任务，转而去响应外设请求。根据需要，用户通过中断申请，注册中断处理程序，可以指定CPU响应中断请求时所执行的具体操作。",
    "announcements" : '''
    根据具体硬件，配置支持的最大中断数及可设置的中断优先级个数。
    中断共享机制，支持不同的设备使用相同的中断号注册同一中断处理程序，但中断处理程序的入参pDevId（设备号）必须唯一，代表不同的设备。即同一中断号，同一dev只能挂载一次；但同一中断号，同一中断处理程序，dev不同则可以重复挂载。
    中断处理程序耗时不能过长，否则会影响CPU对中断的及时响应。
    中断响应过程中不能执行引起调度的函数。
    中断恢复LOS_IntRestore()的入参必须是与之对应的LOS_IntLock()的返回值（即关中断之前的CPSR值）。
    Cortex-M系列处理器中0-15中断为内部使用，Cortex-A7中0-31中断为内部使用，因此不建议用户去申请和创建。
    ''',
    "examples":['''
        #include "los_hwi.h"
        #include "los_typedef.h"
        #include "los_task.h"

        STATIC VOID HwiUsrIrq(VOID)
        {
            printf("\n in the func HwiUsrIrq \n"); 
        }

        /* cpu0 trigger, cpu0 response */
        UINT32 It_Hwi_001(VOID)
        {
            UINT32 ret;
            UINT32 irqNum = 26; /* ppi */
            UINT32 irqPri = 0x3;

            ret = LOS_HwiCreate(irqNum, irqPri, 0, (HWI_PROC_FUNC)HwiUsrIrq, 0);
            if (ret != LOS_OK) {
                return LOS_NOK;
            }

        #ifdef LOSCFG_KERNEL_SMP
            ret = LOS_HwiSetAffinity(irqNum, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
            if (ret != LOS_OK) {
                return LOS_NOK;
            }
        #endif
            ret = LOS_HwiEnable(irqNum);
            if (ret != LOS_OK) {
                return LOS_NOK;
            }

            ret = LOS_HwiTrigger(irqNum);
            if (ret != LOS_OK) {
                return LOS_NOK;
            }

            LOS_TaskDelay(1);

            ret = LOS_HwiDisable(irqNum);
            if (ret != LOS_OK) {
                return LOS_NOK;
            }

            ret = LOS_HwiDelete(irqNum, NULL);
            if (ret != LOS_OK) {
                return LOS_NOK;
            }

            return LOS_OK;
        }

    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_HwiCreate",
      "api_des": "中断创建，注册中断号、中断触发模式、中断优先级、中断处理程序。中断被触发时，handleIrq会调用该中断处理程序"
    },
    {
      "api_name": "LOS_HwiDelete",
      "api_des": "删除中断"
    },
    {
      "api_name": "LOS_IntUnLock",
      "api_des": "打开当前处理器所有中断响应"
    },
    {
      "api_name": "LOS_IntLock",
      "api_des": "关闭当前处理器所有中断响应"
    },
    {
      "api_name": "LOS_IntRestore",
      "api_des": "恢复到使用LOS_IntLock关闭所有中断之前的状态"
    },
    {
      "api_name": "LOS_HwiDisable",
      "api_des": "中断屏蔽（通过设置寄存器，禁止CPU响应该中断）"
    },
    {
      "api_name": "LOS_HwiEnable",
      "api_des": "中断使能（通过设置寄存器，允许CPU响应该中断）"
    },
    {
      "api_name": "LOS_HwiSetPriority",
      "api_des": "设置中断优先级"
    },
    {
      "api_name": "LOS_HwiTrigger",
      "api_des": "触发中断（通过写中断控制器的相关寄存器模拟外部中断）"
    },
    {
      "api_name": "LOS_HwiClear",
      "api_des": "清除中断号对应的中断寄存器的状态位，此接口依赖中断控制器版本，非必需"
    },
    {
      "api_name": "LOS_HwiSendIpi",
      "api_des": "向指定核发送核间中断，此接口依赖中断控制器版本和cpu架构，该函数仅在SMP模式下支持"
    },
    {
      "api_name": "LOS_HwiSetAffinity",
      "api_des": "设置中断的亲和性，即设置中断在固定核响应（该函数仅在SMP模式下支持）"
    }
  ],

  "development_process":'''
    1.调用中断创建接口LOS_HwiCreate创建中断。
    2.如果是SMP模式，调用LOS_HwiSetAffinity设置中断的亲和性，否则直接进入步骤4。
    3.调用LOS_HwiEnable接口使能指定中断。
    4.调用LOS_HwiTrigger接口触发指定中断（该接口通过写中断控制器的相关寄存器模拟外部中断，一般的外设设备，不需要执行这一步）。
    5.调用LOS_HwiDisable接口屏蔽指定中断，此接口根据实际情况使用，判断是否需要屏蔽中断。
    6.调用LOS_HwiDelete接口删除指定中断，此接口根据实际情况使用，判断是否需要删除中断。
  '''

}




Queue_APIs = {
    "usage_scenario" : "队列用于任务间通信，可以实现消息的异步处理。同时消息的发送方和接收方不需要彼此联系，两者间是解耦的。",
    "announcements" : '''
    系统支持的最大队列数是指：整个系统的队列资源总个数，而非用户能使用的个数。例如：系统软件定时器多占用一个队列资源，那么用户能使用的队列资源就会减少一个。
    创建队列时传入的队列名和flags暂时未使用，作为以后的预留参数。
    队列接口函数中的入参timeout是相对时间。
    LOS_QueueReadCopy和LOS_QueueWriteCopy及LOS_QueueWriteHeadCopy是一组接口，LOS_QueueRead和LOS_QueueWrite及LOS_QueueWriteHead是一组接口，两组接口需要配套使用。
    鉴于LOS_QueueWrite和LOS_QueueWriteHead和LOS_QueueRead这组接口实际操作的是数据地址，用户必须保证调用LOS_QueueRead获取到的指针所指向的内存区域在读队列期间没有被异常修改或释放，否则可能导致不可预知的后果。
    鉴于LOS_QueueWrite和LOS_QueueWriteHead和LOS_QueueRead这组接口实际操作的是数据地址，也就意味着实际写和读的消息长度仅仅是一个指针数据，因此用户使用这组接口之前，需确保创建队列时的消息节点大小，为一个指针的长度，避免不必要的浪费和读取失败。
    当队列使用结束后，如果存在动态申请的内存，需要及时释放这些内存。
    ''',
    "examples":['''
        #include "los_task.h"
        #include "los_queue.h"

        static UINT32 g_queue;
        #define BUFFER_LEN 50

        VOID send_Entry(VOID)
        {
            UINT32 i = 0;
            UINT32 ret = 0;
            CHAR abuf[] = "test is message x";
            UINT32 len = sizeof(abuf);

            while (i < 5) {
                abuf[len -2] = '0' + i;
                i++;

                ret = LOS_QueueWriteCopy(g_queue, abuf, len, 0);
                if(ret != LOS_OK) {
                    dprintf("send message failure, error: %x\n", ret);
                }

                LOS_TaskDelay(5);
            }
        }

        VOID recv_Entry(VOID)
        {
            UINT32 ret = 0;
            CHAR readBuf[BUFFER_LEN] = {0};
            UINT32 readLen = BUFFER_LEN;

            while (1) {
                ret = LOS_QueueReadCopy(g_queue, readBuf, &readLen, 0);
                if(ret != LOS_OK) {
                    dprintf("recv message failure, error: %x\n", ret);
                    break;
                }

                dprintf("recv message: %s\n", readBuf);
                LOS_TaskDelay(5);
            }

            while (LOS_OK != LOS_QueueDelete(g_queue)) {
                LOS_TaskDelay(1);
            }

            dprintf("delete the queue success!\n");
        }

        UINT32 Example_CreateTask(VOID)
        {
            UINT32 ret = 0; 
            UINT32 task1, task2;
            TSK_INIT_PARAM_S initParam;

            initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)send_Entry;
            initParam.usTaskPrio = 9;
            initParam.uwStackSize = LOS_TASK_MIN_STACK_SIZE;
            initParam.pcName = "sendQueue";
        #ifdef LOSCFG_KERNEL_SMP
            initParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
        #endif
            initParam.uwResved = LOS_TASK_STATUS_DETACHED;

            LOS_TaskLock();
            ret = LOS_TaskCreate(&task1, &initParam);
            if(ret != LOS_OK) {
                dprintf("create task1 failed, error: %x\n", ret);
                return ret;
            }

            initParam.pcName = "recvQueue";
            initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)recv_Entry;
            ret = LOS_TaskCreate(&task2, &initParam);
            if(ret != LOS_OK) {
                dprintf("create task2 failed, error: %x\n", ret);
                return ret;
            }

            ret = LOS_QueueCreate("queue", 5, &g_queue, 0, BUFFER_LEN);
            if(ret != LOS_OK) {
                dprintf("create queue failure, error: %x\n", ret);
            }

            dprintf("create the queue success!\n");
            LOS_TaskUnlock();
            return ret;
        }

        结果验证
        create the queue success!
        recv message: test is message 0
        recv message: test is message 1
        recv message: test is message 2
        recv message: test is message 3
        recv message: test is message 4
        recv message failure, error: 200061d
        delete the queue success!
    '''
    ],
   "APIs": [
    {
      "api_name": "LOS_QueueCreate",
      "api_des": "创建一个消息队列，由系统动态申请队列空间"
    },
    {
      "api_name": "LOS_QueueCreateStatic",
      "api_des": "创建一个消息队列，由用户分配队列内存空间传入接口"
    },
    {
      "api_name": "LOS_QueueDelete",
      "api_des": "根据队列ID删除一个指定队列"
    },
    {
      "api_name": "LOS_QueueRead",
      "api_des": "读取指定队列头节点中的数据（队列节点中的数据实际上是一个地址）"
    },
    {
      "api_name": "LOS_QueueWrite",
      "api_des": "向指定队列尾节点中写入入参bufferAddr的值（即buffer的地址）"
    },
    {
      "api_name": "LOS_QueueWriteHead",
      "api_des": "向指定队列头节点中写入入参bufferAddr的值（即buffer的地址）"
    },
    {
      "api_name": "LOS_QueueReadCopy",
      "api_des": "读取指定队列头节点中的数据"
    },
    {
      "api_name": "LOS_QueueWriteCopy",
      "api_des": "向指定队列尾节点中写入入参bufferAddr中保存的数据"
    },
    {
      "api_name": "LOS_QueueWriteHeadCopy",
      "api_des": "向指定队列头节点中写入入参bufferAddr中保存的数据"
    },
    {
      "api_name": "LOS_QueueInfoGet",
      "api_des": "获取指定队列的信息，包括队列ID、队列长度、消息节点大小、头节点、尾节点、可读节点数量、可写节点数量、等待读操作的任务、等待写操作的任务、等待mail操作的任务"
    }
  ],
  "development_process":'''
    1.创建队列。创建成功后，可以得到队列ID。
    2.写队列。
    3.读队列。
    4.获取队列信息。
    5.删除队列。
  '''

}


Event_APIs = {
    "usage_scenario" : "事件可应用于多种任务同步场景，在某些同步场景下可替代信号量。",
    "announcements" : '''
    在系统初始化之前不能调用读写事件接口。如果调用，系统运行会不正常。
    在中断中，可以对事件对象进行写操作，但不能进行读操作。
    在锁任务调度状态下，禁止任务阻塞于读事件。
    LOS_EventClear 入参值是：要清除的指定事件类型的反码（~events）。
    为了区别LOS_EventRead接口返回的是事件还是错误码，事件掩码的第25位不能使用
    ''',
    "examples":['''
        #include "los_event.h"
        #include "los_task.h"
        #include "securec.h"

        /* 任务ID */
        UINT32 g_testTaskId;

        /* 事件控制结构体 */
        EVENT_CB_S g_exampleEvent;

        /* 等待的事件类型 */
        #define EVENT_WAIT 0x00000001

        /* 用例任务入口函数 */
        VOID Example_Event(VOID)
        {
            UINT32 ret;
            UINT32 event;

            /* 超时等待方式读事件,超时时间为100 ticks, 若100 ticks后未读取到指定事件，读事件超时，任务直接唤醒 */
            printf("Example_Event wait event 0x%x \n", EVENT_WAIT);

            event = LOS_EventRead(&g_exampleEvent, EVENT_WAIT, LOS_WAITMODE_AND, 100);
            if (event == EVENT_WAIT) {
                printf("Example_Event,read event :0x%x\n", event);
            } else {
                printf("Example_Event,read event timeout\n");
            }
        }

        UINT32 Example_TaskEntry(VOID)
        {
            UINT32 ret;
            TSK_INIT_PARAM_S task1;

            /* 事件初始化 */
            ret = LOS_EventInit(&g_exampleEvent);
            if (ret != LOS_OK) {
                printf("init event failed .\n");
                return -1;
            }

            /* 创建任务 */
            (VOID)memset_s(&task1, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
            task1.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_Event;
            task1.pcName       = "EventTsk1";
            task1.uwStackSize  = OS_TSK_DEFAULT_STACK_SIZE;
            task1.usTaskPrio   = 5;
            ret = LOS_TaskCreate(&g_testTaskId, &task1);
            if (ret != LOS_OK) {
                printf("task create failed .\n");
                return LOS_NOK;
            }

            /* 写g_testTaskId 等待事件 */
            printf("Example_TaskEntry write event .\n");

            ret = LOS_EventWrite(&g_exampleEvent, EVENT_WAIT);
            if (ret != LOS_OK) {
                printf("event write failed .\n");
                return LOS_NOK;
            }

            /* 清标志位 */
            printf("EventMask:%d\n", g_exampleEvent.uwEventID);
            LOS_EventClear(&g_exampleEvent, ~g_exampleEvent.uwEventID);
            printf("EventMask:%d\n", g_exampleEvent.uwEventID);

            /* 删除任务 */
            ret = LOS_TaskDelete(g_testTaskId);
            if (ret != LOS_OK) {
                printf("task delete failed .\n");
                return LOS_NOK;
            }

            return LOS_OK;
        }

        结果验证
        编译运行得到的结果为：

        Example_Event wait event 0x1 
        Example_TaskEntry write event .
        Example_Event,read event :0x1
        EventMask:1
        EventMask:0
    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_EventInit",
      "api_des": "初始化一个事件控制块"
    },
    {
      "api_name": "LOS_EventRead",
      "api_des": "读取指定事件类型，超时时间为相对时间：单位为Tick"
    },
     {
      "api_name": "LOS_EventWrite",
      "api_des": "写指定的事件类型"
    },
    {
      "api_name": "LOS_EventClear",
      "api_des": "清除指定的事件类型"
    },
     {
      "api_name": "LOS_EventPoll",
      "api_des": "根据用户传入的事件ID、事件掩码及读取模式，返回用户传入的事件是否符合预期"
    },
    {
      "api_name": "LOS_EventDestroy",
      "api_des": "销毁指定的事件控制块"
    },
   
  ],

  "development_process":'''
    1.调用事件初始化LOS_EventInit接口，初始化事件等待队列。
    2.写事件LOS_EventWrite，写入指定的事件类型。
    3.读事件LOS_EventRead，可以选择读取模式。
    4.清除事件LOS_EventClear，清除指定的事件类型。
  '''

}



Sem_APIs = {
    "usage_scenario" : "在多任务系统中，信号量是一种非常灵活的同步方式，可以运用在多种场合中，实现锁、同步、资源计数等功能，也能方便的用于任务与任务，中断与任务的同步中。信号量常用于协助一组相互竞争的任务访问共享资源。",
    "announcements" : '''
    由于中断不能被阻塞，因此不能在中断中使用阻塞模式申请信号量。
    ''',
    "examples":['''
        #include "los_sem.h"
        #include "securec.h"

        /* 任务ID */
        static UINT32 g_testTaskId01;
        static UINT32 g_testTaskId02;
        /* 测试任务优先级 */
        #define TASK_PRIO_TEST  5
        /* 信号量结构体id */
        static UINT32 g_semId;

        VOID Example_SemTask1(VOID)
        {
            UINT32 ret;

            printf("Example_SemTask1 try get sem g_semId ,timeout 10 ticks.\n");
            /* 定时阻塞模式申请信号量，定时时间为10ticks */
            ret = LOS_SemPend(g_semId, 10);

            /* 申请到信号量 */
            if (ret == LOS_OK) {
                LOS_SemPost(g_semId);
                return;
            }
            /* 定时时间到，未申请到信号量 */
            if (ret == LOS_ERRNO_SEM_TIMEOUT) {
                printf("Example_SemTask1 timeout and try get sem g_semId wait forever.\n");
                /*永久阻塞模式申请信号量*/
                ret = LOS_SemPend(g_semId, LOS_WAIT_FOREVER);
                printf("Example_SemTask1 wait_forever and get sem g_semId .\n");
                if (ret == LOS_OK) {
                    LOS_SemPost(g_semId);
                    return;
                }
            }
        }

        VOID Example_SemTask2(VOID)
        {
            UINT32 ret;
            printf("Example_SemTask2 try get sem g_semId wait forever.\n");
            /* 永久阻塞模式申请信号量 */
            ret = LOS_SemPend(g_semId, LOS_WAIT_FOREVER);

            if (ret == LOS_OK) {
                printf("Example_SemTask2 get sem g_semId and then delay 20ticks .\n");
            }

            /* 任务休眠20 ticks */
            LOS_TaskDelay(20);

            printf("Example_SemTask2 post sem g_semId .\n");
            /* 释放信号量 */
            LOS_SemPost(g_semId);
            return;
        }

        UINT32 ExampleTaskEntry(VOID)
        {
            UINT32 ret;
            TSK_INIT_PARAM_S task1;
            TSK_INIT_PARAM_S task2;

        /* 创建信号量 */
            LOS_SemCreate(0,&g_semId);

            /* 锁任务调度 */
            LOS_TaskLock();

            /* 创建任务1 */
            (VOID)memset_s(&task1, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
            task1.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_SemTask1;
            task1.pcName       = "TestTsk1";
            task1.uwStackSize  = OS_TSK_DEFAULT_STACK_SIZE;
            task1.usTaskPrio   = TASK_PRIO_TEST;
            ret = LOS_TaskCreate(&g_testTaskId01, &task1);
            if (ret != LOS_OK) {
                printf("task1 create failed .\n");
                return LOS_NOK;
            }

            /* 创建任务2 */
            (VOID)memset_s(&task2, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
            task2.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_SemTask2;
            task2.pcName       = "TestTsk2";
            task2.uwStackSize  = OS_TSK_DEFAULT_STACK_SIZE;
            task2.usTaskPrio   = (TASK_PRIO_TEST - 1);
            ret = LOS_TaskCreate(&g_testTaskId02, &task2);
            if (ret != LOS_OK) {
                printf("task2 create failed .\n");
                return LOS_NOK;
            }

            /* 解锁任务调度 */
            LOS_TaskUnlock();

            ret = LOS_SemPost(g_semId);

            /* 任务休眠40 ticks */
            LOS_TaskDelay(40);

            /* 删除信号量 */
            LOS_SemDelete(g_semId);

            /* 删除任务1 */
            ret = LOS_TaskDelete(g_testTaskId01);
            if (ret != LOS_OK) {
                printf("task1 delete failed .\n");
                return LOS_NOK;
            }
            /* 删除任务2 */
            ret = LOS_TaskDelete(g_testTaskId02);
            if (ret != LOS_OK) {
                printf("task2 delete failed .\n");
                return LOS_NOK;
            }

            return LOS_OK;
        }

        结果验证
        编译运行得到的结果为：

        Example_SemTask2 try get sem g_semId wait forever.
        Example_SemTask1 try get sem g_semId ,timeout 10 ticks.
        Example_SemTask2 get sem g_semId and then delay 20ticks .
        Example_SemTask1 timeout and try get sem g_semId wait forever.
        Example_SemTask2 post sem g_semId .
        Example_SemTask1 wait_forever and get sem g_semId .
    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_SemCreate",
      "api_des": "创建信号量，返回信号量ID"
    },
    {
      "api_name": "LOS_BinarySemCreate",
      "api_des": "创建二值信号量，其计数值最大为1"
    },
     {
      "api_name": "LOS_SemDelete",
      "api_des": "删除指定的信号量"
    },
    {
      "api_name": "LOS_SemPend",
      "api_des": "申请指定的信号量，并设置超时时间"
    },
     {
      "api_name": "LOS_SemPost",
      "api_des": "释放指定的信号量"
    }
  ],

  "development_process":'''
    1.创建信号量LOS_SemCreate，若要创建二值信号量则调用LOS_BinarySemCreate。
    2.申请信号量LOS_SemPend。
    3.释放信号量LOS_SemPost。
    4.删除信号量LOS_SemDelete。
  '''
}



Mux_APIs = {
    "usage_scenario" : "多任务环境下往往存在多个任务竞争同一临界资源的应用场景，互斥锁可以提供任务间的互斥机制，防止两个任务在同一时刻访问相同的临界资源，从而实现独占式访问。",
    "announcements" : '''
    互斥锁不能在中断服务程序中使用。
    Huawei LiteOS作为实时操作系统需要保证任务调度的实时性，尽量避免任务的长时间阻塞，因此在获得互斥锁之后，应该尽快释放互斥锁。
    持有互斥锁的过程中，不得再调用LOS_TaskPriSet等接口更改持有互斥锁任务的优先级。
    互斥锁不支持多个相同优先级任务翻转的场景。
    ''',
    "examples":['''
        /* 互斥锁句柄id */
        UINT32 g_testMux;
        /* 任务ID */
        UINT32 g_testTaskId01;
        UINT32 g_testTaskId02;

        VOID Example_MutexTask1(VOID)
        {
            UINT32 ret;

            printf("task1 try to get  mutex, wait 10 ticks.\n");
            /* 申请互斥锁 */
            ret = LOS_MuxPend(g_testMux, 10);

            if (ret == LOS_OK) {
                printf("task1 get mutex g_testMux.\n");
                /* 释放互斥锁 */
                LOS_MuxPost(g_testMux);
                return;
            } else if (ret == LOS_ERRNO_MUX_TIMEOUT ) {
                    printf("task1 timeout and try to get mutex, wait forever.\n");
                    /* 申请互斥锁 */
                    ret = LOS_MuxPend(g_testMux, LOS_WAIT_FOREVER);
                    if (ret == LOS_OK) {
                        printf("task1 wait forever, get mutex g_testMux.\n");
                        /* 释放互斥锁 */
                        LOS_MuxPost(g_testMux);
                        return;
                    }
            }
            return;
        }

        VOID Example_MutexTask2(VOID)
        {
            printf("task2 try to get  mutex, wait forever.\n");
            /* 申请互斥锁 */
            (VOID)LOS_MuxPend(g_testMux, LOS_WAIT_FOREVER);

            printf("task2 get mutex g_testMux and suspend 100 ticks.\n");

            /* 任务休眠100Ticks */
            LOS_TaskDelay(100);

            printf("task2 resumed and post the g_testMux\n");
            /* 释放互斥锁 */
            LOS_MuxPost(g_testMux);
            return;
        }

        UINT32 Example_TaskEntry(VOID)
        {
            UINT32 ret;
            TSK_INIT_PARAM_S task1;
            TSK_INIT_PARAM_S task2;

            /* 创建互斥锁 */
            LOS_MuxCreate(&g_testMux);

            /* 锁任务调度 */
            LOS_TaskLock();

            /* 创建任务1 */
            memset(&task1, 0, sizeof(TSK_INIT_PARAM_S));
            task1.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_MutexTask1;
            task1.pcName       = "MutexTsk1";
            task1.uwStackSize  = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
            task1.usTaskPrio   = 5;
            ret = LOS_TaskCreate(&g_testTaskId01, &task1);
            if (ret != LOS_OK) {
                printf("task1 create failed.\n");
                return LOS_NOK;
            }

            /* 创建任务2 */
            memset(&task2, 0, sizeof(TSK_INIT_PARAM_S));
            task2.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_MutexTask2;
            task2.pcName       = "MutexTsk2";
            task2.uwStackSize  = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
            task2.usTaskPrio   = 4;
            ret = LOS_TaskCreate(&g_testTaskId02, &task2);
            if (ret != LOS_OK) {
                printf("task2 create failed.\n");
                return LOS_NOK;
            }

            /* 解锁任务调度 */
            LOS_TaskUnlock();
            /* 休眠300Ticks */
            LOS_TaskDelay(300);

            /* 删除互斥锁 */
            LOS_MuxDelete(g_testMux);

            /* 删除任务1 */
            ret = LOS_TaskDelete(g_testTaskId01);
            if (ret != LOS_OK) {
                printf("task1 delete failed .\n");
                return LOS_NOK;
            }
            /* 删除任务2 */
            ret = LOS_TaskDelete(g_testTaskId02);
            if (ret != LOS_OK) {
                printf("task2 delete failed .\n");
                return LOS_NOK;
            }

            return LOS_OK;
        }

        结果验证
        编译运行得到的结果为：

        task2 try to get  mutex, wait forever.
        task2 get mutex g_testMux and suspend 100 ticks.
        task1 try to get  mutex, wait 10 ticks.
        task1 timeout and try to get mutex, wait forever.
        task2 resumed and post the g_testMux
        task1 wait forever,get mutex g_testMux.
    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_MuxCreate",
      "api_des": "创建互斥锁"
    },
    {
      "api_name": "LOS_MuxDelete",
      "api_des": "删除指定互斥锁"
    },
     {
      "api_name": "LOS_MuxPend",
      "api_des": "申请指定互斥锁"
    },
    {
      "api_name": "LOS_MuxPost",
      "api_des": "释放指定互斥锁"
    }
  ],

  "development_process":'''
    1.创建互斥锁LOS_MuxCreate。
    2.申请互斥锁LOS_MuxPend。
    3.释放互斥锁LOS_MuxPost。
    4.删除互斥锁LOS_MuxDelete。
   
  '''
}


Swtmr_APIs = {
    "usage_scenario" : "创建一个单次触发的定时器，超时后执行用户自定义的回调函数。创建一个周期性触发的定时器，超时后执行用户自定义的回调函数。",
    "announcements" : '''
        软件定时器的回调函数中不应执行过多操作，不建议使用可能引起任务挂起或者阻塞的接口或操作，如果使用会导致软件定时器响应不及时，造成的影响无法确定。
        软件定时器使用了系统的一个队列和一个任务资源。软件定时器任务的优先级设定为0，且不允许修改 。
        系统可配置的软件定时器个数是指：整个系统可使用的软件定时器总个数，并非用户可使用的软件定时器个数。例如：系统多占用一个软件定时器，那么用户能使用的软件定时器资源就会减少一个。
        创建单次不自删除属性的定时器，用户需要自行调用定时器删除接口删除定时器，回收定时器资源，避免资源泄露。
        软件定时器的定时精度与系统Tick时钟的周期有关。
    ''',
    "examples":['''
        UINT32 g_timerCount1 = 0;
        UINT32 g_timerCount2 = 0;

        VOID Timer1_CallBack(UINT32 arg)
        {
            UINT64 lastTick;

            g_timerCount1++;
            lastTick=(UINT32)LOS_TickCountGet();
            dprintf("g_timerCount1=%d\n", g_timerCount1);
            dprintf("tick_last1=%d\n", lastTick);
        }

        VOID Timer2_CallBack(UINT32 arg)
        {
            UINT64 lastTick;

            lastTick=(UINT32)LOS_TickCountGet();
            g_timerCount2++;
            dprintf("g_timerCount2=%d\n", g_timerCount2);
            dprintf("tick_last2=%d\n", lastTick);
        }

        VOID Timer_example(VOID)
        {
            UINT16 id1;     // Timer1 id
            UINT16 id2;     // Timer2 id
            UINT32 tick;

            LOS_SwtmrCreate(1000, LOS_SWTMR_MODE_ONCE, Timer1_CallBack, &id1, 1);
            LOS_SwtmrCreate(100, LOS_SWTMR_MODE_PERIOD, Timer2_CallBack, &id2, 1);
            dprintf("create Timer1 success\n");

            LOS_SwtmrStart(id1);
            dprintf("start Timer1 sucess\n");
            LOS_TaskDelay(200);
            LOS_SwtmrTimeGet(id1, &tick);
            dprintf("tick =%d\n", tick);
            LOS_SwtmrStop(id1);
            dprintf("stop Timer1 sucess\n");

            LOS_SwtmrStart(id1);
            LOS_TaskDelay(1000);
            LOS_SwtmrDelete(id1);
            dprintf("delete Timer1 sucess\n");

            LOS_SwtmrStart(id2);
            dprintf("start Timer2\n");
            LOS_TaskDelay(1000);
            LOS_SwtmrStop(id2);
            LOS_SwtmrDelete(id2); 
        }

        结果验证
        得到的结果为：

        Create Timer1 success
        start Timer1 sucess
        tick =800
        Stop Timer1 sucess
        g_timerCount1=1201
        tick_last1=1201
        delete Timer1 success
        Start Timer2
        g_timerCount2=1
        tick_last2=1301
        g_timerCount2=2
        tick_last2=1401
        g_timerCount2=3
        tick_last2=1501
        g_timerCount2=4
        tick_last2=1601
        g_timerCount2=5
        tick_last2=1701
        g_timerCount2=6
        tick_last2=1801
        g_timerCount2=7
        tick_last2=1901
        g_timerCount2=8
        tick_last2=2001
        g_timerCount2=9
        tick_last2=2101
        g_timerCount2=10
        tick_last2=2201
    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_SwtmrCreate",
      "api_des": "初始化一个事件控制块"
    },
    {
      "api_name": "LOS_SwtmrDelete",
      "api_des": "读取指定事件类型，超时时间为相对时间：单位为Tick"
    },
     {
      "api_name": "LOS_SwtmrStart",
      "api_des": "写指定的事件类型"
    },
    {
      "api_name": "LOS_SwtmrStop",
      "api_des": "清除指定的事件类型"
    },
     {
      "api_name": "LOS_SwtmrTimeGet",
      "api_des": "根据用户传入的事件ID、事件掩码及读取模式，返回用户传入的事件是否符合预期"
    }
  ],

  "development_process":'''
    1.创建定时器LOS_SwtmrCreate，设置定时器的定时时长、定时器模式、超时后的回调函数。
    2.启动定时器LOS_SwtmrStart。
    3.获得软件定时器剩余Tick数LOS_SwtmrTimeGet。
    4.停止定时器LOS_SwtmrStop。
    5.删除定时器LOS_SwtmrDelete。
  '''
}



SpinLock_APIs = {
    "usage_scenario" : "自旋锁可以提供任务之间的互斥访问机制，用来防止两个任务在同一时刻访问相同的共享资源。",
    "announcements" : '''
        同一个任务不能对同一把自旋锁进行多次加锁，否则会导致死锁。
        自旋锁中会执行本核的锁任务操作，因此需要等到最外层完成解锁后本核才会进行任务调度。
        LOS_SpinLock与LOS_SpinUnlock允许单独使用，即可以不进行关中断，但是用户需要保证使用的接口只会在任务或中断中使用。如果接口同时会在任务和中断中被调用，请使用LOS_SpinLockSave与LOS_SpinUnlockRestore，因为在未关中断的情况下使用LOS_SpinLock可能会导致死锁。
        耗时的操作谨慎选用自旋锁，可使用互斥锁进行保护。
        未开启SMP的单核场景下，自旋锁功能无效，只有LOS_SpinLockSave与LOS_SpinUnlockRestore接口有关闭恢复中断功能。
        建议LOS_SpinLock和LOS_SpinUnlock，LOS_SpinLockSave和LOS_SpinUnlockRestore配对使用，避免出错。
    ''',
    "examples":['''
        #include "los_spinlock.h"
        #include "los_task.h"

        /* 自旋锁句柄id */
        SPIN_LOCK_S g_testSpinlock;
        /* 任务ID */
        UINT32 g_testTaskId01;
        UINT32 g_testTaskId02;

        VOID Example_SpinTask1(VOID)
        {
            UINT32 i;
            UINTPTR intSave;

            /* 申请自旋锁 */
            dprintf("task1 try to get spinlock\n");
            LOS_SpinLockSave(&g_testSpinlock, &intSave);
            dprintf("task1 got spinlock\n");
            for(i = 0; i < 5000; i++) {
                asm volatile("nop");
            }

            /* 释放自旋锁 */
            dprintf("task1 release spinlock\n");
            LOS_SpinUnlockRestore(&g_testSpinlock, intSave);

            return;
        }

        VOID Example_SpinTask2(VOID)
        {
            UINT32 i;
            UINTPTR intSave;

            /* 申请自旋锁 */
            dprintf("task2 try to get spinlock\n");
            LOS_SpinLockSave(&g_testSpinlock, &intSave);
            dprintf("task2 got spinlock\n");
            for(i = 0; i < 5000; i++) {
                asm volatile("nop");
            }

            /* 释放自旋锁 */
            dprintf("task2 release spinlock\n");
            LOS_SpinUnlockRestore(&g_testSpinlock, intSave);

            return;
        }

        UINT32 Example_TaskEntry(VOID)
        {
            UINT32 ret;
            TSK_INIT_PARAM_S stTask1;
            TSK_INIT_PARAM_S stTask2;

            /* 初始化自旋锁 */
            LOS_SpinInit(&g_testSpinlock);

            /* 创建任务1 */
            memset(&stTask1, 0, sizeof(TSK_INIT_PARAM_S));
            stTask1.pfnTaskEntry  = (TSK_ENTRY_FUNC)Example_SpinTask1;
            stTask1.pcName        = "SpinTsk1";
            stTask1.uwStackSize   = LOSCFG_TASK_MIN_STACK_SIZE;
            stTask1.usTaskPrio    = 5;
        #ifdef LOSCFG_KERNEL_SMP
            /* 绑定任务到CPU0运行 */
            stTask1.usCpuAffiMask = CPUID_TO_AFFI_MASK(0);
        #endif
            ret = LOS_TaskCreate(&g_testTaskId01, &stTask1);
            if(ret != LOS_OK) {
                dprintf("task1 create failed .\n");
                return LOS_NOK;
            }

            /* 创建任务2 */
            memset(&stTask2, 0, sizeof(TSK_INIT_PARAM_S));
            stTask2.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_SpinTask2;
            stTask2.pcName       = "SpinTsk2";
            stTask2.uwStackSize  = LOSCFG_TASK_MIN_STACK_SIZE;
            stTask2.usTaskPrio   = 5;
        #ifdef LOSCFG_KERNEL_SMP
            /* 绑定任务到CPU1运行 */
            stTask1.usCpuAffiMask = CPUID_TO_AFFI_MASK(1);
        #endif
            ret = LOS_TaskCreate(&g_testTaskId02, &stTask2);
            if(ret != LOS_OK) {
                dprintf("task2 create failed .\n");
                return LOS_NOK;
            }

            /* 任务休眠300Ticks */
            LOS_TaskDelay(300);

            /* 删除任务1 */
            ret = LOS_TaskDelete(g_testTaskId01);
            if(ret != LOS_OK) {
                dprintf("task1 delete failed .\n");
                return LOS_NOK;
            }
            /* 删除任务2 */
            ret = LOS_TaskDelete(g_testTaskId02);
            if(ret != LOS_OK) {
                dprintf("task2 delete failed .\n");
                return LOS_NOK;
            }

            return LOS_OK;
        }

        结果验证
        编译运行得到的结果为：

        task2 try to get spinlock
        task2 got spinlock
        task1 try to get spinlock
        task2 release spinlock
        task1 got spinlock
        task1 release spinlock
    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_SpinInit",
      "api_des": "动态初始化自旋锁"
    },
    {
      "api_name": "SPIN_LOCK_INIT",
      "api_des": "静态初始化自旋锁"
    },
    {
      "api_name": "LOS_SpinLock",
      "api_des": "申请指定的自旋锁，如果无法获取锁，会一直循环等待"
    },
    {
      "api_name": "LOS_SpinTrylock",
      "api_des": "尝试申请指定的自旋锁，如果无法获取锁，直接返回失败，而不会一直循环等待"
    },
    {
      "api_name": "LOS_SpinUnlock",
      "api_des": "释放指定的自旋锁"
    },
    {
      "api_name": "LOS_SpinLockSave",
      "api_des": "关中断后，再申请指定的自旋锁"
    },
    {
      "api_name": "LOS_SpinUnlockRestore",
      "api_des": "先释放指定的自旋锁，再恢复中断状态"
    },
    {
      "api_name": "LOS_SpinHeld",
      "api_des": "检查自旋锁是否已经被持有"
    }
  ],
  "development_process":'''
    1.创建自旋锁：使用LOS_SpinInit初始化自旋锁，或者使用SPIN_LOCK_INIT初始化静态内存的自旋锁。
    2.申请自旋锁：使用接口LOS_SpinLock/LOS_SpinTrylock/LOS_SpinLockSave申请指定的自旋锁，申请成功就继续往后执行锁保护的代码；申请失败在自旋锁申请中忙等，直到申请到自旋锁为止。
    3.释放自旋锁：使用LOS_SpinUnlock/LOS_SpinUnlockRestore接口释放自旋锁。锁保护代码执行完毕后，释放对应的自旋锁，以便其他核申请自旋锁。
  '''
}

Time_APIs = {
    "usage_scenario" : "用户需要了解当前系统运行的时间以及Tick与秒、毫秒之间的转换关系等。",
    "announcements" : '''
        时间管理不是单独的功能模块，依赖于OS_SYS_CLOCK和LOSCFG_BASE_CORE_TICK_PER_SECOND两个配置选项。
        系统的Tick数在关中断的情况下不进行计数，故系统Tick数不能作为准确时间使用。
    ''',
    "examples":['''
        前提条件：
        使用每秒的Tick数LOSCFG_BASE_CORE_TICK_PER_SECOND的默认值100。
        配好OS_SYS_CLOCK系统主时钟频率。
        时间转换：

        VOID Example_TransformTime(VOID)
        {
            UINT32 ms;
            UINT32 tick;

            tick = LOS_MS2Tick(10000);    // 10000ms转换为tick
            dprintf("tick = %d \n",tick);
            ms = LOS_Tick2MS(100);        // 100tick转换为ms
            dprintf("ms = %d \n",ms);
        }

        时间转换：
        tick = 1000
        ms = 1000
    ''',
    '''
        时间统计和时间延迟：
        VOID Example_GetTime(VOID)
        {
            UINT32 cyclePerTick;
            UINT64 tickCount;

            cyclePerTick  = LOS_CyclePerTickGet();
            if(0 != cyclePerTick) {
                dprintf("LOS_CyclePerTickGet = %d \n", cyclePerTick);
            }

            tickCount = LOS_TickCountGet();
            if(0 != tickCount) {
                dprintf("LOS_TickCountGet = %d \n", (UINT32)tickCount);
            }

            LOS_TaskDelay(200);
            tickCount = LOS_TickCountGet();
            if(0 != tickCount) {
                dprintf("LOS_TickCountGet after delay = %d \n", (UINT32)tickCount);
            }
        }

        时间统计和时间延迟：
        LOS_CyclePerTickGet = 495000 
        LOS_TickCountGet = 1 
        LOS_TickCountGet after delay = 201
    '''
    ],
   "APIs": [
    {
      "api_name": "LOS_MS2Tick",
      "api_des": "毫秒转换成Tick"
    },
    {
      "api_name": "LOS_Tick2MS",
      "api_des": "Tick转化为毫秒"
    },
    {
      "api_name": "LOS_CyclePerTickGet",
      "api_des": "每个Tick多少Cycle数"
    },
    {
      "api_name": "LOS_TickCountGet",
      "api_des": "获取自系统启动以来的Tick数"
    },
    {
      "api_name": "LOS_GetCpuCycle",
      "api_des": "获取自系统启动以来的Cycle数"
    },
    {
      "api_name": "LOS_CurrNanosec",
      "api_des": "获取自系统启动以来的纳秒数"
    },
    {
      "api_name": "LOS_Udelay",
      "api_des": "以us为单位的忙等，但可以被优先级更高的任务抢占"
    },
    {
      "api_name": "LOS_Mdelay",
      "api_des": "以ms为单位的忙等，但可以被优先级更高的任务抢占"
    }
    ],
  "development_process":'''
   根据实际需求，在板级配置适配时确认是否使能LOSCFG_BASE_CORE_TICK_HW_TIME宏选择外部定时器，并配置系统主时钟频率OS_SYS_CLOCK（单位Hz）。OS_SYS_CLOCK的默认值基于硬件平台配置。
  '''
}



List_APIs = {
    "usage_scenario" : "双向链表是指含有往前和往后两个方向的链表，即每个结点中除存放下一个节点指针外，还增加一个指向前一个节点的指针。其头指针head是唯一确定的。从双向链表中的任意一个结点开始，都可以很方便地访问它的前驱结点和后继结点，这种数据结构形式使得双向链表在查找时更加方便，特别是大量数据的遍历。由于双向链表具有对称性，能方便地完成各种插入、删除等操作，但需要注意前后方向的操作。",
    "announcements" : '''
        需要注意节点指针前后方向的操作。
        链表操作接口，为底层接口，不对入参进行判空，需要使用者确保传参合法。
        如果链表节点的内存是动态申请的，删除节点时，要注意释放内存。
    ''',
    "examples":['''
        #include "stdio.h"
        #include "los_list.h"

        #ifdef __cplusplus
        #if __cplusplus
        extern "C" {
        #endif /* __cpluscplus */
        #endif /* __cpluscplus */

        static UINT32 DLlist_sample(VOID)
        {
            LOS_DL_LIST DLlist = {NULL,NULL};
            LOS_DL_LIST DLlistNode01 = {NULL,NULL};
            LOS_DL_LIST DLlistNode02 = {NULL,NULL};
            LOS_DL_LIST DLlistNode03 = {NULL,NULL};

            dprintf("Initial head\n");
            LOS_ListInit(&DLlist);

            LOS_ListAdd(&DLlist, &DLlistNode01);
            if (DLlistNode01.pstNext == &DLlist && DLlistNode01.pstPrev == &DLlist) {
                dprintf("Add DLlistNode01 success \n");
            }

            LOS_ListTailInsert(&DLlist, &DLlistNode02);
            if (DLlistNode02.pstNext == &DLlist && DLlistNode02.pstPrev == &DLlistNode01) {
                dprintf("Tail insert DLlistNode02 success \n");
            }

            LOS_ListHeadInsert(&DLlistNode02, &DLlistNode03);
            if (DLlistNode03.pstNext == &DLlist && DLlistNode03.pstPrev == &DLlistNode02) {
                dprintf("Head insert DLlistNode03 success \n");
            }

            LOS_ListDelInit(&DLlistNode03);
            LOS_ListDelete(&DLlistNode01);
            LOS_ListDelete(&DLlistNode02);

            if (LOS_ListEmpty(&DLlist)) {
                dprintf("Delete success \n");
            }

            return LOS_OK;
        }

        #ifdef __cplusplus
        #if __cplusplus
        }
        #endif /* __cpluscplus */
        #endif /* __cpluscplus */

        结果验证
        编译运行得到的结果为：

        Initial head 
        Add DLlistNode01 success 
        Tail insert DLlistNode02 success 
        Head insert DLlistNode03 success 
        Delete success 
    '''
    ],
    

    "APIs": [
    {
      "api_name": "LOS_ListInit",
      "api_des": "将指定节点初始化为双向链表节点"
    },
    {
      "api_name": "LOS_DL_LIST_HEAD",
      "api_des": "定义一个节点并初始化为双向链表节点"
    },
    {
      "api_name": "LOS_ListAdd",
      "api_des": "将指定节点插入到双向链表头端"
    },
    {
      "api_name": "LOS_ListHeadInsert",
      "api_des": "将指定节点插入到双向链表头端，同LOS_ListAdd"
    },
    {
      "api_name": "LOS_ListTailInsert",
      "api_des": "将指定节点插入到双向链表尾端"
    },
    {
      "api_name": "LOS_ListDelete",
      "api_des": "将指定节点从链表中删除"
    },
    {
      "api_name": "LOS_ListDelInit",
      "api_des": "将指定节点从链表中删除，并使用该节点初始化链表"
    },
    {
      "api_name": "LOS_ListEmpty",
      "api_des": "判断链表是否为空"
    },
    {
      "api_name": "LOS_DL_LIST_LAST",
      "api_des": "获取指定节点的前驱结点"
    },
    {
      "api_name": "LOS_DL_LIST_FIRST",
      "api_des": "获取指定节点的后继结点"
    },
    {
      "api_name": "LOS_DL_LIST_ENTRY",
      "api_des": "获取包含链表的结构体地址，接口的第一个入参表示的是链表中的某个节点，第二个入参是要获取的结构体名称，第三个入参是链表在该结构体中的名称"
    },
    {
      "api_name": "LOS_OFF_SET_OF",
      "api_des": "获取指定结构体内的成员相对于结构体起始地址的偏移量"
    },
    {
      "api_name": "LOS_DL_LIST_FOR_EACH",
      "api_des": "遍历双向链表"
    },
    {
      "api_name": "LOS_DL_LIST_FOR_EACH_SAFE",
      "api_des": "遍历双向链表，并存储当前节点的后继节点用于安全校验"
    },
    {
      "api_name": "LOS_DL_LIST_FOR_EACH_ENTRY",
      "api_des": "遍历指定双向链表，获取包含该链表节点的结构体地址"
    },
    {
      "api_name": "LOS_DL_LIST_FOR_EACH_ENTRY_SAFE",
      "api_des": "遍历指定双向链表，获取包含该链表节点的结构体地址，并存储包含当前节点的后继节点的结构体地址"
    },
    {
      "api_name": "LOS_DL_LIST_FOR_EACH_ENTRY_HOOK",
      "api_des": "遍历指定双向链表，获取包含该链表节点的结构体地址，并在每次循环中调用钩子函数"
    }
  ],

  "development_process":'''
    1.调用LOS_ListInit/LOS_DL_LIST_HEAD初始双向链表。
    2.调用LOS_ListAdd/LOS_ListHeadInsert向链表头部插入节点。
    3.调用LOS_ListTailInsert向链表尾部插入节点。
    4.调用LOS_ListDelete删除指定节点。
    5.调用LOS_ListEmpty判断链表是否为空。
    6.调用LOS_ListDelInit删除指定节点并以此节点初始化链表。
  '''
}



Atomic_APIs = {
    "usage_scenario" : "有多个任务对同一个内存数据进行加减或交换操作时，使用原子操作保证结果的可预知性。",
    "announcements" : '''
        目前原子操作接口只支持整型数据。
    ''',
    "examples":['''
        #include "los_hwi.h"
        #include "los_atomic.h"
        #include "los_task.h"

        UINT32 g_testTaskId01;
        UINT32 g_testTaskId02;
        Atomic g_sum;
        Atomic g_count;

        UINT32 Example_Atomic01(VOID)
        {
            int i = 0;
            for(i = 0; i < 100; ++i) {
                LOS_AtomicInc(&g_sum);
            }

            LOS_AtomicInc(&g_count);
            return LOS_OK;
        }

        UINT32 Example_Atomic02(VOID)
        {
            int i = 0;
            for(i = 0; i < 100; ++i) {
                LOS_AtomicDec(&g_sum);
            }

            LOS_AtomicInc(&g_count);
            return LOS_OK;
        }

        UINT32 Example_TaskEntry(VOID)
        {
            TSK_INIT_PARAM_S stTask1={0};
            stTask1.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_Atomic01;
            stTask1.pcName       = "TestAtomicTsk1";
            stTask1.uwStackSize  = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
            stTask1.usTaskPrio   = 4;
            stTask1.uwResved     = LOS_TASK_STATUS_DETACHED;

            TSK_INIT_PARAM_S stTask2={0};
            stTask2.pfnTaskEntry = (TSK_ENTRY_FUNC)Example_Atomic02;
            stTask2.pcName       = "TestAtomicTsk2";
            stTask2.uwStackSize  = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
            stTask2.usTaskPrio   = 4;
            stTask2.uwResved     = LOS_TASK_STATUS_DETACHED;

            LOS_TaskLock();
            LOS_TaskCreate(&g_testTaskId01, &stTask1);
            LOS_TaskCreate(&g_testTaskId02, &stTask2);
            LOS_TaskUnlock();

            while(LOS_AtomicRead(&g_count) != 2);
            dprintf("g_sum = %d\n", g_sum);

            return LOS_OK;
        }

        结果验证
        g_sum = 0
    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_AtomicRead",
      "api_des": "读取内存数据"
    },
    {
      "api_name": "LOS_AtomicSet",
      "api_des": "写入内存数据"
    },
    {
      "api_name": "LOS_AtomicAdd",
      "api_des": "对内存数据做加法"
    },
    {
      "api_name": "LOS_AtomicSub",
      "api_des": "对内存数据做减法"
    },
    {
      "api_name": "LOS_AtomicInc",
      "api_des": "对内存数据加1"
    },
    {
      "api_name": "LOS_AtomicIncRet",
      "api_des": "对内存数据加1并返回运算结果"
    },
    {
      "api_name": "LOS_AtomicDec",
      "api_des": "对内存数据减1"
    },
    {
      "api_name": "LOS_AtomicDecRet",
      "api_des": "对内存数据减1并返回运算结果"
    },
    {
      "api_name": "LOS_AtomicXchg32bits",
      "api_des": "交换内存数据，原内存中的值以返回值的方式返回"
    },
    {
      "api_name": "LOS_AtomicCmpXchg32bits",
      "api_des": "比较并交换内存数据，返回比较结果"
    },
    {
      "api_name": "LOS_Atomic64Read",
      "api_des": "读取64位内存数据"
    },
    {
      "api_name": "LOS_Atomic64Set",
      "api_des": "写入64位内存数据"
    },
    {
      "api_name": "LOS_Atomic64Add",
      "api_des": "对64位内存数据做加法"
    },
    {
      "api_name": "LOS_Atomic64Sub",
      "api_des": "对64位内存数据做减法"
    },
    {
      "api_name": "LOS_Atomic64Inc",
      "api_des": "对64位内存数据加1"
    },
    {
      "api_name": "LOS_Atomic64IncRet",
      "api_des": "对64位内存数据加1并返回运算结果"
    },
    {
      "api_name": "LOS_Atomic64Dec",
      "api_des": "对64位内存数据减1"
    },
    {
      "api_name": "LOS_Atomic64DecRet",
      "api_des": "对64位内存数据减1并返回运算结果"
    },
    {
      "api_name": "LOS_AtomicXchg64bits",
      "api_des": "交换64位内存数据，原内存中的值以返回值的方式返回"
    },
    {
      "api_name": "LOS_AtomicCmpXchg64bits",
      "api_des": "比较并交换64位内存数据，返回比较结果"
    }
  ],

  "development_process":'''
   无
  '''
}




Bitmap_APIs = {
    "usage_scenario" : "系统提供标志位的置1和清0操作，可以改变标志位的内容，同时还提供获取状态字中标志位为1的最高位和最低位的功能。用户也可以对系统的寄存器进行位操作。",
    "announcements" : '''
    无。
    ''',
    "examples":['''
        #include "los_bitmap.h"
        #include "los_printf.h"

        static UINT32 Bit_Sample(VOID)
        {
        UINT32 flag = 0x10101010;
        UINT16 pos;

        dprintf("\nBitmap Sample!\n");
        dprintf("The flag is 0x%8x\n", flag);

        pos = 8;
        LOS_BitmapSet(&flag, pos);
        dprintf("LOS_BitmapSet:\t pos : %d, the flag is 0x%0+8x\n", pos, flag);

        pos = LOS_HighBitGet(flag);
        dprintf("LOS_HighBitGet:\t The highest one bit is %d, the flag is 0x%0+8x\n", pos, flag);

        LOS_BitmapClr(&flag, pos);
        dprintf("LOS_BitmapClr:\t pos : %d, the flag is 0x%0+8x\n", pos, flag);

        pos = LOS_LowBitGet(flag);
        dprintf("LOS_LowBitGet:\t The lowest one bit is %d, the flag is 0x%0+8x\n\n", pos, flag);

        return LOS_OK;
        }

        结果验证
        编译运行得到结果：

        Bitmap Sample!
        The flag is 0x10101010
        LOS_BitmapSet: pos : 8,  the flag is 0x10101110
        LOS_HighBitGet:The highest one bit is 28, the flag is 0x10101110
        LOS_BitmapClr: pos : 28, the flag is 0x00101110
        LOS_LowBitGet: The lowest one bit is 4, the flag is 0x00101110
    '''
    ],
    "APIs": [
    {
      "api_name": "LOS_BitmapSet",
      "api_des": "对状态字的某一标志位进行置1操作"
    },
    {
      "api_name": "LOS_BitmapClr",
      "api_des": "对状态字的某一标志位进行清0操作"
    },
    {
      "api_name": "LOS_HighBitGet",
      "api_des": "获取状态字中为1的最高位"
    },
    {
      "api_name": "LOS_LowBitGet",
      "api_des": "获取状态字中为1的最低位"
    }
  ],
  "development_process":'''
   无
  '''
}

