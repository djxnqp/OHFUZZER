/**
 * @name 对于函数，其指针参数在解引用前缺少NULL检查
 * @id cpp/unsafe-deref-liteos-fixed
 */
import cpp

/* 获取参数的所有“潜在解引用”表达式 */
Expr getUnsafeDeref(Parameter p) {
  /* 显式解引用：*ptr */
  result instanceof UnaryOperation and
  result.(UnaryOperation).getOperator() = "*" and
  result.(UnaryOperation).getOperand() = p.getAnAccess()
  or
  /* 成员访问：ptr->field */
  result instanceof FieldAccess and
  result.(FieldAccess).getQualifier() = p.getAnAccess()
  or
  /* 指针自增：(*ptr)++ 或 ptr++ */
  result instanceof UnaryOperation and
  (
    result.(UnaryOperation).getOperator() = "++" or
    result.(UnaryOperation).getOperator() = "--"
  ) and
  (
    result.(UnaryOperation).getOperand() = p.getAnAccess() or
    result.(UnaryOperation).getOperand().(UnaryOperation).getOperand() = p.getAnAccess()
  )
}

/* 检查是否有 NULL 检查 */
predicate hasNullCheck(Parameter p, Expr useExpr) {
  exists(Expr nullCheck |
    nullCheck.getEnclosingFunction() = p.getFunction() and
    (
      /* p == 0 或 p != 0 */
      exists(EqualityOperation eq |
        (eq.getAnOperand() = p.getAnAccess() and
         eq.getAnOperand().(Literal).toString() = "0") and
        eq = nullCheck
      )
      or
      /* !p */
      exists(UnaryOperation notOp |
        notOp.getOperator() = "!" and
        notOp.getOperand() = p.getAnAccess() and
        notOp = nullCheck
      )
      or
      /* if(p) 或 while(p) 等 */
      exists(Stmt stmt |
        stmt.getEnclosingFunction() = p.getFunction() and
        (
          stmt.(IfStmt).getCondition() = p.getAnAccess().getParent*()  
        ) and
        nullCheck = p.getAnAccess()
      )
    ) and
    (
      nullCheck.getLocation().getStartLine() < useExpr.getLocation().getStartLine() or
      nullCheck.getLocation().getStartLine() = useExpr.getLocation().getStartLine()

    )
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


from
  Function f,
  Parameter p,
  Expr unsafe

where
  f.hasDefinition() and
  p.getFunction() = f and
  p.getType() instanceof PointerType and
  not f.isStatic() and
  unsafe = getUnsafeDeref(p) and
  not hasNullCheck(p, unsafe) and
  //firstName =  f.getName() and
  //findWcstoxToIsWspaceChain(leafFunc, callDepth, callPath, callId,wcstoxFunc,iswspaceFunc,firstName) and
  
  // ------------ unsafe之前存在对p的任何解引用 ------------
   // ------------ 修复：仅排除“unsafe之前存在对p的解引用” ------------
  not exists(
    Expr prevDeref
  |
    // 核心修复：完全对齐 getUnsafeDeref，去掉 getAChild*()，精准匹配
    (
      // ptr->field（和你 getUnsafeDeref 一致：FieldAccess + getQualifier）
      prevDeref instanceof FieldAccess and
      prevDeref.(FieldAccess).getQualifier() = p.getAnAccess()
      or
      // *ptr（和你 getUnsafeDeref 一致：UnaryOperation("*") + getOperand）
      prevDeref instanceof UnaryOperation and
      prevDeref.(UnaryOperation).getOperator() = "*" and
      prevDeref.(UnaryOperation).getOperand() = p.getAnAccess()
      or
      // 补充：兼容 getUnsafeDeref 中的自增/自减（如 ptr++、(*ptr)++）
      prevDeref instanceof UnaryOperation and
      (prevDeref.(UnaryOperation).getOperator() = "++" or prevDeref.(UnaryOperation).getOperator() = "--") and
      (
        prevDeref.(UnaryOperation).getOperand() = p.getAnAccess() or
        (prevDeref.(UnaryOperation).getOperand() instanceof UnaryOperation and
         prevDeref.(UnaryOperation).getOperand().(UnaryOperation).getOperator() = "*" and
         prevDeref.(UnaryOperation).getOperand().(UnaryOperation).getOperand() = p.getAnAccess())
      )
    )
    and
    prevDeref.getEnclosingFunction() = f  // 同一函数内
    and
    // 修复控制流：用“位置顺序”+“控制流可达”双重验证（更稳妥）
    prevDeref.getLocation().getStartLine() < unsafe.getLocation().getStartLine()  // 代码行在前
    and prevDeref.getBasicBlock().getASuccessor*() = unsafe.getBasicBlock()  // 前置解引用能到unsafe
  )
  // -----------------------------------------------------------------------------
  // -----------------------------------------------------------------------------

select unsafe as unsafe_pos,
   "函数 '" + f.getName() + "' 的指针参数 '" + p.getName() +
  "' 在解引用前未进行 NULL 检查" as unsafe_info,
  unsafe.getLocation().getStartLine() as focusLine,
  // (callDepth + 1).toString()  as path_depth, // +1 是因为我们额外添加了第一层调用 (wcstox -> iswspace)
    f.getType().getName() + " " + f.getName() + "(" + f.getParameterString() + ")" as func_info,
    f.getBlock().getLocation().getStartLine() as func_block_start_line,
    f.getBlock().getLocation().getEndLine() as func_block_end_line,
    f.getFile().getRelativePath() as func_path,
   // callPath as call_path,
   getFunctionHeaderOrEmpty(f) as caller_headerfile