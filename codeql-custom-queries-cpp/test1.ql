import cpp

/**
 * 在指定文件中查找调用目标函数的所有非静态函数
 */
predicate findCallersInSpecificFile(Function target, string fileName, Function caller) {
  // 确保在指定文件中
  target.getFile().getBaseName() = fileName and
  caller.getFile().getBaseName() = fileName and
  
  // 调用关系
  exists(FunctionCall call |
    call.getTarget() = target and
    call.getEnclosingFunction() = caller
  )and
  
  // 非静态函数
  not caller.isStatic()
}

// 使用示例：在"main.c"中查找调用"calculate"的所有非静态函数
from Function target, Function caller
where 
  target.getName() = "wcstox" and
  findCallersInSpecificFile(target,target.getFile().getBaseName() , caller)
select caller, 
  "在 main.c 中，非静态函数 '" + caller.getName() + 
  "' 调用了 '" + target.getName() + "'",
  caller.getLocation()