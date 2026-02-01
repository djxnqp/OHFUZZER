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



// 申请失败立即返回：if (!(p = malloc(...))) return ...;
predicate isReturnUnderDirectAllocFail(MallocCall m, ReturnStmt ret) {
  exists(IfStmt i, Expr cond |
    ret.getParent*() = i.getThen() and
    cond = i.getCondition() and
    cond.getAChild*() = m and
    (
      cond.toString().matches("%!%") or
      cond.toString().matches("%== NULL%") or
      cond.toString().matches("%== 0%") or
      cond.toString().matches("%NULL ==%") or
      cond.toString().matches("%0 ==%")
    )
  )
}

// 申请失败立即返回：L = malloc(...); if (L == NULL || !L || L == 0) return ...
predicate isReturnUnderLValueNullGuard(MallocCall m, ReturnStmt ret) {
  exists (AssignExpr a, Expr l, IfStmt i, Expr cond |
    a.getRValue() = m  and
    l = a.getLValue() and
    ret.getParent*() = i.getThen() and
    cond = i.getCondition() and
    (
      // 判空：L == NULL 或 NULL == L 或 L == 0 或 0 == L
      cond instanceof EQExpr and
      (
        cond.getChild(0).toString() = l.toString() and (cond.getChild(1).toString() = "NULL" or cond.getChild(1).toString() = "0") or
        cond.getChild(1).toString() = l.toString() and (cond.getChild(0).toString() = "NULL" or cond.getChild(0).toString() = "0")
      )
      or
      // 判非：!L
      cond instanceof UnaryOperation and cond.(UnaryOperation).getOperator() = "!" and cond.(UnaryOperation).getOperand().toString() = l.toString()
    )
  )
}

// 申请失败立即返回：if (l<0 || !(*s=malloc(...))) return ...
predicate isReturnUnderAssignNullGuard(MallocCall m, ReturnStmt ret) {
  exists(IfStmt i, Expr cond, AssignExpr a, UnaryOperation u |
    ret.getParent*() = i.getThen() and
    cond = i.getCondition() and
    cond.getAChild*() = a and
    a.getRValue() = m and
    cond.getAChild*() = u and
    u.getOperator() = "!" and
    // 判非对象和赋值左值字符串一致（覆盖 *s 与 (*s)）
    u.getChild(0).toString() = a.getLValue().toString()
  )
}



// if (!d) return ...; 其中 d = malloc(...)
predicate isReturnUnderVarNullGuard(MallocCall m, ReturnStmt ret) {
  exists(AssignExpr a, Expr l, IfStmt i, UnaryOperation u |
    a.getRValue() = m and
    l = a.getLValue() and
    ret.getParent*() = i.getThen() and
    u = i.getCondition().getAChild*() and
    u.getOperator() = "!" and
    u.getOperand().toString() = l.toString()
  )
}

// if ((x = malloc(...)) == NULL) return ...;
predicate isReturnUnderAssignEqNull(MallocCall m, ReturnStmt ret) {
  exists(AssignExpr a, IfStmt i, EQExpr eq |
    a.getRValue() = m and
    ret.getParent*() = i.getThen() and
    eq = i.getCondition() and
    eq.getChild(0) = a and
    (eq.getChild(1).toString() = "NULL" or eq.getChild(1).toString() = "0")
  )
}

// if (cond1 || (path = malloc(...)) == NULL) return ...;
predicate isReturnUnderOrAssignEqNull(MallocCall m, ReturnStmt ret) {
  exists(AssignExpr a, IfStmt i, EQExpr eq |
    a.getRValue() = m and
    ret.getParent*() = i.getThen() and
    i.getCondition().getAChild*() = eq and
    eq.getChild(0) = a and
    (eq.getChild(1).toString() = "NULL" or eq.getChild(1).toString() = "0")
  )
}

// 申请失败立即返回：var = malloc(...); if (!var) return ...
predicate isReturnUnderPreAssignVarNullGuard(MallocCall m, ReturnStmt ret) {
    exists(Variable v, Expr returnExpr,IfStmt i , UnaryOperation u|
    ret.getParent*() = i.getThen() and
    v.getAnAssignedValue() = m and
    u = i.getCondition().getAChild*() and
    u.getOperator() = "!" and
    v.getAnAccess() =  i.getCondition().getAChild*()
  )
}


// 覆盖：if (cond || ! ( L = malloc(...) )) return ...
// 要点：在同一 if 条件表达式内，存在赋值 a（RValue 为 malloc）与判非 u（Operand 等价于 a 的 LValue）
predicate isReturnUnderOrWithAssignBangMalloc(MallocCall m, ReturnStmt ret) {
  exists(IfStmt i, Expr cond, AssignExpr a, UnaryOperation u |
    // return 在 if 的 then 分支里
    ret.getParent*() = i.getThen() and
    cond = i.getCondition() and
    cond.getAChild*() = m
  )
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



  // 排除参数指针直接返回的情况
  not exists(Parameter p |
    p.getFunction() = func and
    p.getType() instanceof PointerType and
    p.getAnAssignedValue() = malloc
  )

  // 排除函数返回值直接返回 malloc 结果的情况
  and not exists(Variable v, Expr returnExpr |
    func.getType() instanceof PointerType and
    v.getAnAssignedValue() = malloc and
    returnExpr = ret.getExpr() and
    v.getAnAccess() = returnExpr.getAChild*()
  )

  // 排除 return LOS_OK (业务成功)
  and not  exists(MacroInvocation mi |
    mi.getMacro().getName() = "LOS_OK" and
    // 宏调用位置和 return 表达式位置一致
    mi.getLocation() = ret.getExpr().getLocation()
  )

  // 排除申请失败立即返回的情况
  and not (
    isReturnUnderDirectAllocFail(malloc, ret) or
    isReturnUnderLValueNullGuard(malloc, ret) or
    isReturnUnderAssignNullGuard(malloc, ret) or
    isReturnUnderVarNullGuard(malloc, ret) or
    isReturnUnderAssignEqNull(malloc, ret) or
    isReturnUnderOrAssignEqNull(malloc, ret) or
    isReturnUnderPreAssignVarNullGuard(malloc, ret) or
    isReturnUnderOrWithAssignBangMalloc(malloc,ret)
  ) and


  findCallersInSpecificFile(func,func.getFile().getBaseName() , caller,notStaticFuncCallPoint) and
  firstName =   caller.getName()  and  
  findWcstoxToIsWspaceChain(leafFunc, callDepth, callPath, callId,wcstoxFunc,iswspaceFunc,firstName) 
select   malloc,
  "Function " + func.getName() +
  " has malloc at line " + malloc.getLocation().getStartLine() +
  " that may not be freed before return at line " +
  ret.getLocation().getStartLine() as unsafe_info,
  ret.getLocation().getStartLine() as focusLine,
  // (callDepth + 1).toString()  as path_depth, // +1 是因为我们额外添加了第一层调用 (wcstox -> iswspace)
    caller.getType().getName() + " " + caller.getName() + "(" + caller.getParameterString() + ")" as caller_func_info,
    caller.getBlock().getLocation().getStartLine() as caller_func_block_start_line,
    caller.getBlock().getLocation().getEndLine() as caller_func_block_end_line,
    caller.getFile().getRelativePath() as caller_func_path,
    //callPath as call_path,
    caller,
    notStaticFuncCallPoint,
    notStaticFuncCallPoint.getLocation().getStartLine() as notStaticFunc_CallPoint,
    getFunctionHeaderOrEmpty(caller) as caller_headerfile,
    func.getType().getName() + " " + func.getName() + "(" + func.getParameterString() + ")" as staticMethod_func_info,
    func.getBlock().getLocation().getStartLine() as staticMethod_func_block_start_line,
    func.getBlock().getLocation().getEndLine() as staticMethod_func_block_end_line
   // ,func.getFile().getAbsolutePath() as staticMethod_func_path