/**
 * @name 查询可能没有释放的mallc的指针
 * @id cpp/unsafe-deref-liteos-fixed
 */
import cpp
import semmle.code.cpp.dataflow.new.DataFlow
import semmle.code.cpp.controlflow.ControlFlowGraph
import semmle.code.cpp.controlflow.Dominance

predicate isMalloc(Function f) {
  f.getName().matches("%malloc%")
}

predicate isFree(Function f) {
  f.getName().matches("%free%")
}

class MallocCall extends FunctionCall {
  MallocCall() {
    isMalloc(this.getTarget())
  }
}

class FreeCall extends FunctionCall {
  FreeCall() {
    isFree(this.getTarget())
  }
}

module MallocToFreeConfig implements DataFlow::ConfigSig {
  predicate isSource(DataFlow::Node node) {
    exists(MallocCall malloc |
      node.asExpr() = malloc
    )
  }

  predicate isSink(DataFlow::Node node) {
    exists(FreeCall free |
      node.asExpr() = free.getArgument(0)
    )
  }
}

module MallocFlow = DataFlow::Global<MallocToFreeConfig>;




predicate isFreedBeforeReturn(MallocCall malloc, ReturnStmt ret) {
  exists(FreeCall free |
    free.getEnclosingFunction() = malloc.getEnclosingFunction() and
    MallocFlow::flow(DataFlow::exprNode(malloc), DataFlow::exprNode(free.getArgument(0))) and
    dominates(free.getBasicBlock(), ret.getBasicBlock())  
  ) 
}







predicate findFunctionCallChainWithPath(Function caller, Function callee, int depth, string path, int callId) {
    depth < 10 and (
        exists(FunctionCall fc |
            fc.getEnclosingFunction() = caller and
            fc.getTarget() = callee and
            depth = 0 and
            path = caller.getType().getName() + " " + caller.getName() + "(" + caller.getParameterString() + ")" + 
                   " -> " + 
                   callee.getType().getName() + " " + callee.getName() + "(" + callee.getParameterString() + ")" and
            callId = fc.getLocation().getStartLine()
        )
        or
        exists(FunctionCall fc, Function intermediate, int intermediateDepth, string intermediatePath, int intermediateCallId |
            fc.getEnclosingFunction() = caller and
            intermediate = fc.getTarget() and
            findFunctionCallChainWithPath(intermediate, callee, intermediateDepth, intermediatePath, intermediateCallId) and
            depth = intermediateDepth + 1 and
            path = caller.getType().getName() + " " + caller.getName() + "(" + caller.getParameterString() + ")" + 
                   " -> " + intermediatePath and
            callId = fc.getLocation().getStartLine()
        )
    )
}

// 判断函数是否是叶子节点（不调用其他函数）
predicate isLeafFunction(Function f) {
    not exists(FunctionCall fc | fc.getEnclosingFunction() = f)
}

// 封装函数：查找从 wcstox 开始，第一层调用是 iswspace 的路径
predicate findWcstoxToIsWspaceChain(Function leafFunc, int depth, string path, int callId,Function wcstoxFunc, Function iswspaceFunc,string firstName) {
   // exists(Function wcstoxFunc, Function iswspaceFunc |
        wcstoxFunc.getName() = firstName and
        //iswspaceFunc.getName() = secondName and
        findFunctionCallChainWithPath(wcstoxFunc, iswspaceFunc, 0, _, _) and // 确保 wcstox 直接调用 iswspace
        findFunctionCallChainWithPath(iswspaceFunc, leafFunc, depth, path, callId) and
        isLeafFunction(leafFunc)
   // )
}


predicate findCallersInSpecificFile(Function target, string fileName, Function caller,FunctionCall notStaticFuncCallPoint) {
  // 确保在指定文件中
  target.getFile().getBaseName() = fileName and
  caller.getFile().getBaseName() = fileName and
  
  // 调用关系
  exists(FunctionCall call |
    call.getTarget() = target and
    call.getEnclosingFunction() = caller and
    notStaticFuncCallPoint = call
  )and
  
  // 非静态函数
  not caller.isStatic()
}


File getFunctionHeader(Function f) {
  exists(DeclarationEntry decl |
    decl = f.getADeclarationEntry() and
    result = decl.getLocation().getFile() and
    result.getExtension() = "h"
  )
  
}

string getFunctionHeaderOrEmpty(Function f) {
  exists(DeclarationEntry decl, File header |
    decl = f.getADeclarationEntry() and
    header = decl.getLocation().getFile() and
    header.getExtension() = "h" and
    result = header.getRelativePath()
  )
  or
  not exists(getFunctionHeader(f)) and
  result = "The function is defined in a C file and there is no need to include a header file."
}


from Function func, MallocCall malloc, ReturnStmt ret,
Function leafFunc, int callDepth, string callPath, int callId,Function wcstoxFunc, Function iswspaceFunc,string firstName, Function caller,FunctionCall notStaticFuncCallPoint

where
  malloc.getEnclosingFunction() = func and
  ret.getEnclosingFunction() = func and

  // 存在一条控制流路径从 malloc 到 return
  malloc.getBasicBlock().getASuccessor*() = ret.getBasicBlock() and
  //filterNotRightNull(malloc) and

  //没有证据表明 malloc 的值在这条路径上被 free
  not isFreedBeforeReturn(malloc, ret)  and  func.isStatic() and
  findCallersInSpecificFile(func,func.getFile().getBaseName() , caller,notStaticFuncCallPoint) and
  firstName =   caller.getName()  and  
  findWcstoxToIsWspaceChain(leafFunc, callDepth, callPath, callId,wcstoxFunc,iswspaceFunc,firstName) 
select  func.getASpecifier() , malloc,
  "Function " + func.getName() +
  " has malloc at line " + malloc.getLocation().getStartLine() +
  " that may not be freed before return at line " +
  ret.getLocation().getStartLine() as unsafe_info,
  ret.getLocation().getStartLine() as focusLine,
  // (callDepth + 1).toString()  as path_depth, // +1 是因为我们额外添加了第一层调用 (wcstox -> iswspace)
    caller.getType().getName() + " " + caller.getName() + "(" + caller.getParameterString() + ")" as caller_func_info,
    caller.getBlock().getLocation().getStartLine() as caller_func_block_start_line,
    caller.getBlock().getLocation().getEndLine() as caller_func_block_end_line,
    
    //callPath as call_path,
    caller,
    notStaticFuncCallPoint,
    notStaticFuncCallPoint.getLocation().getStartLine() as notStaticFunc_CallPoint,
    getFunctionHeaderOrEmpty(caller) as caller_headerfile,
    func.getType().getName() + " " + func.getName() + "(" + func.getParameterString() + ")" as staticMethod_func_info,
    func.getBlock().getLocation().getStartLine() as staticMethod_func_block_start_line,
    func.getBlock().getLocation().getEndLine() as staticMethod_func_block_end_line,
    caller.getFile().getRelativePath() as caller_func_path,
    func.getFile().getRelativePath() as staticMethod_func_path
   // ,func.getFile().getAbsolutePath() as staticMethod_func_path