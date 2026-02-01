import cpp

// 查找所有带指针类型参数的静态方法
class StaticMethodWithPointerParams extends Function {
  StaticMethodWithPointerParams() {
    // 方法是静态的
    this.isStatic() and
    // 方法有至少一个指针类型的参数
    exists(Parameter p | p = this.getAParameter() | p.getType() instanceof PointerType)
  }
}

// 检查参数是否在解引用前进行了NULL检查
predicate parameterHasNullCheckBeforeDereference(Function func, Parameter param) {
  exists(IfStmt ifStmt, Expr condition |
    // 找到if语句
    ifStmt.getEnclosingFunction() = func and
    condition = ifStmt.getCondition() and
    // 条件中包含对参数的NULL检查
    (
      // 检查 param == NULL 或 param == 0
      exists(EqualityOperation eq |
        eq.getParent*() = condition and
        (
          (eq.getLeftOperand() = param.getAnAccess() and 
           eq.getRightOperand().getValue().toInt() = 0) or
          (eq.getRightOperand() = param.getAnAccess() and 
           eq.getLeftOperand().getValue().toInt() = 0)
        )
      ) or
      // 检查 param != NULL 或 param != 0
      exists(RelationalOperation rel |
        rel.getParent*() = condition and
        rel.getOperator() = "!=" and
        (
          (rel.getLeftOperand() = param.getAnAccess() and 
           rel.getRightOperand().getValue().toInt() = 0) or
          (rel.getRightOperand() = param.getAnAccess() and 
           rel.getLeftOperand().getValue().toInt() = 0)
        )
      )or
      exists(UnaryOperation notOp |
        notOp.getParent*() = condition and
        notOp.getOperator() = "!"  and
        notOp.getOperand() = param.getAnAccess()
      )or
      exists( VariableAccess ee | 
        ee.getParent*() = condition and
        ee = param.getAnAccess()
      )
    ) and
    // NULL检查在解引用之前
    (
      exists(UnaryOperation deref |
        deref.getOperator() = "*" and
        deref.getOperand() = param.getAnAccess() and
        deref.getEnclosingFunction() = func and
        ifStmt.getASuccessor+() = deref
      )

      or
        exists(FieldAccess deref |
          deref.getQualifier() = param.getAnAccess() and
          deref.getEnclosingFunction() = func and
          ifStmt.getASuccessor+() = deref
        )
        or
        exists(UnaryOperation deref |
          (
          deref.getOperator() = "++" or
          deref.getOperator() = "--"
          ) and
          (
            deref.getOperand() = param.getAnAccess() or
            deref.getOperand().(UnaryOperation).getOperand() = param.getAnAccess()
          )and
          deref.getEnclosingFunction() = func and
          ifStmt.getASuccessor+() = deref
        )
          
    )
  )
}


predicate parameterHasNullCheckBeforeDereference1(Function func, Expr param) {
  exists(IfStmt ifStmt, Expr condition |
    // 找到if语句
    ifStmt.getEnclosingFunction() = func and
    condition = ifStmt.getCondition() and
    // 条件中包含对参数的NULL检查
    (
      // 检查 param == NULL 或 param == 0
      exists(EqualityOperation eq |
        eq.getParent*() = condition and
        (
          (eq.getLeftOperand() = param and 
           eq.getRightOperand().getValue().toInt() = 0) or
          (eq.getRightOperand() = param and 
           eq.getLeftOperand().getValue().toInt() = 0)
        )
      ) or
      // 检查 param != NULL 或 param != 0
      exists(RelationalOperation rel |
        rel.getParent*() = condition and
        rel.getOperator() = "!=" and
        (
          (rel.getLeftOperand() = param and 
           rel.getRightOperand().getValue().toInt() = 0) or
          (rel.getRightOperand() = param and 
           rel.getLeftOperand().getValue().toInt() = 0)
        )
      )or
      exists(UnaryOperation notOp |
        notOp.getParent*() = condition and
        notOp.getOperator() = "!"  and
        notOp.getOperand() = param
      )or
      exists( VariableAccess ee | 
        ee.getParent*() = condition and
        ee = param
      )
    ) and
    // NULL检查在解引用之前
    (
      exists(UnaryOperation deref |
        deref.getOperator() = "*" and
        deref.getOperand() = param and
        deref.getEnclosingFunction() = func and
        ifStmt.getASuccessor+() = deref
      )

      or
        exists(FieldAccess deref |
          deref.getQualifier() = param and
          deref.getEnclosingFunction() = func and
          ifStmt.getASuccessor+() = deref
        )
        or
        exists(UnaryOperation deref |
          (
          deref.getOperator() = "++" or
          deref.getOperator() = "--"
          ) and
          (
            deref.getOperand() = param or
            deref.getOperand().(UnaryOperation).getOperand() = param
          )and
          deref.getEnclosingFunction() = func and
          ifStmt.getASuccessor+() = deref
        )
          
    )
  )
}




predicate filter1 (Parameter p,Expr unsafe,StaticMethodWithPointerParams f) {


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

  
}



// 查找在静态方法中解引用前未进行NULL检查的指针参数
predicate pointerParamDereferencedWithoutNullCheck(StaticMethodWithPointerParams staticMethod, 
                                                  Parameter ptrParam,Expr focusType) {
  // 参数是指针类型
  ptrParam.getType() instanceof PointerType and
  // 参数在静态方法中被解引用
  (
    exists(UnaryOperation deref |
      focusType = deref and 
      deref.getOperator() = "*" and
      deref.getOperand() = ptrParam.getAnAccess() and
      deref.getEnclosingFunction() = staticMethod and
      filter1(ptrParam,deref,staticMethod)
    )
    or
    exists(FieldAccess deref |
      focusType = deref and 
      deref.getQualifier() = ptrParam.getAnAccess() and
      deref.getEnclosingFunction() = staticMethod and
      filter1(ptrParam,deref,staticMethod)
    )
    or
    exists(UnaryOperation deref |
      focusType = deref and 
      (
      deref.getOperator() = "++" or
      deref.getOperator() = "--"
      ) and
      (
        deref.getOperand() = ptrParam.getAnAccess() or
        deref.getOperand().(UnaryOperation).getOperand() = ptrParam.getAnAccess()
      )and
      deref.getEnclosingFunction() = staticMethod and
      filter1(ptrParam,deref,staticMethod)

    ) or
      exists( VariableAccess ee | 
          focusType = ee and 
          ee =  ptrParam.getAnAccess()  and
          ee.getEnclosingFunction() = staticMethod
      )
  ) and
  // 在解引用之前没有对参数进行NULL检查
  not parameterHasNullCheckBeforeDereference(staticMethod, ptrParam)
}

// 查找调用静态方法的非静态方法
class FirstNonStaticCaller extends Function {
  FirstNonStaticCaller() {
    exists(StaticMethodWithPointerParams staticMethod |
      // 非静态方法
      not this.isStatic() and
      // 调用了静态方法
      exists(FunctionCall call |
        call.getTarget() = staticMethod and
        call.getEnclosingFunction() = this
      ) and
      // 在同一个文件内
      this.getLocation().getFile() = staticMethod.getLocation().getFile() /*and
      // 是第一个调用者（按位置排序）
      not exists(Function otherCaller |
        otherCaller != this and
        not otherCaller.isStatic() and
        exists(FunctionCall otherCall |
          otherCall.getTarget() = staticMethod and
          otherCall.getEnclosingFunction() = otherCaller and
          otherCall.getLocation().getFile() = this.getLocation().getFile() and
          otherCall.getLocation().getStartLine() < this.getLocation().getStartLine()
        )
      )*/
    )
  }
}

// 获取函数调用中对应参数的表达式 - 简化版本
Expr getArgumentForParameter(FunctionCall call, Parameter param) {
  // 获取参数在函数参数列表中的索引
  exists(int index |
    index = param.getIndex() and
    result = call.getArgument(index) 
  )
}

// 检查非静态调用者是否在调用前对参数进行了NULL检查
predicate nonStaticCallerChecksNullBeforeCall(FirstNonStaticCaller caller, 
                                             StaticMethodWithPointerParams staticMethod,
                                             Parameter ptrParam) {
  exists(FunctionCall call,Expr arg |
        // 找到调用静态方法的调用
        call.getTarget() = staticMethod and
        call.getEnclosingFunction() = caller  and
        arg = getArgumentForParameter(call, ptrParam) and
        (
            exists(UnaryOperation deref |
            deref.getOperator() = "*" and
            deref.getOperand() = arg and
            deref.getEnclosingFunction() = caller
            )
            or
            exists(FieldAccess deref |
            deref.getQualifier() = arg and
            deref.getEnclosingFunction() = caller
            )
            or
            exists(UnaryOperation deref |
            (
            deref.getOperator() = "++" or
            deref.getOperator() = "--"
            ) and
            (
                deref.getOperand() = arg or
                deref.getOperand().(UnaryOperation).getOperand() = arg
            )and
            deref.getEnclosingFunction() = caller

            ) or
            exists( VariableAccess ee | 
                ee = arg and
                ee.getEnclosingFunction() = caller
            )
        ) 
        and
        // 在解引用之前没有对参数进行NULL检查
        not parameterHasNullCheckBeforeDereference1(caller, arg)
        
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
predicate findWcstoxToIsWspaceChain(Function leafFunc, int depth, string path, int callId,Function wcstoxFunc, Function iswspaceFunc,string firstName,string secondName) {
   // exists(Function wcstoxFunc, Function iswspaceFunc |
        wcstoxFunc.getName() = firstName and
        iswspaceFunc.getName() = secondName and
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



// 主查询：查找潜在的漏洞
from StaticMethodWithPointerParams staticMethod, Parameter ptrParam,
     FirstNonStaticCaller caller,Expr focusType,FunctionCall notStaticFuncCallPoint,
     Function leafFunc, int callDepth, string callPath, int callId,Function wcstoxFunc, Function iswspaceFunc,string firstName,string secondName
where
  // 静态方法中的指针参数在解引用前未进行NULL检查
  pointerParamDereferencedWithoutNullCheck(staticMethod, ptrParam,focusType) and

  

  // 找到第一个调用此静态方法的非静态方法
  exists(FunctionCall call |
    call.getTarget() = staticMethod and
    call.getEnclosingFunction() = caller
  ) and
  // 非静态调用者也没有对参数进行NULL检查
  not nonStaticCallerChecksNullBeforeCall(caller, staticMethod, ptrParam) and



  
  firstName = caller.getName() and
  secondName = staticMethod.getName() and
  findWcstoxToIsWspaceChain(leafFunc, callDepth, callPath, callId,wcstoxFunc,iswspaceFunc,firstName,secondName) and
  notStaticFuncCallPoint.getEnclosingFunction() = caller and notStaticFuncCallPoint.getTarget() = staticMethod
  select  staticMethod as static_method, 
        caller    as caller_name,
       "静态方法 '" + staticMethod.getName()  + 
       "' 的参数 '" + ptrParam.getName() + 
       "' 在解引用前未进行NULL检查，且调用者 '" + 
        caller.getName() + "' 也未进行NULL检查"  as bug_info,
       // (callDepth + 1).toString()  as path_depth, // +1 是因为我们额外添加了第一层调用 (wcstox -> iswspace)
        //callPath as call_path,
        wcstoxFunc.getType().getName() + " " + wcstoxFunc.getName() + "(" + wcstoxFunc.getParameterString() + ")" as first_func_info,
        wcstoxFunc.getBlock().getLocation().getStartLine() as first_func_block_start_line,
        wcstoxFunc.getBlock().getLocation().getEndLine() as first_func_block_end_line,
        wcstoxFunc.getFile().getRelativePath() as first_func_path,
        staticMethod.getType().getName() + " " + staticMethod.getName() + "(" + staticMethod.getParameterString() + ")" as staticMethod_func_info,
        staticMethod.getBlock().getLocation().getStartLine() as staticMethod_func_block_start_line,
        staticMethod.getBlock().getLocation().getEndLine() as staticMethod_func_block_end_line,
        staticMethod.getFile().getRelativePath() as staticMethod_func_path,
        getFunctionHeaderOrEmpty(wcstoxFunc) as caller_headerfile,
        focusType.getLocation().getStartLine() as focusLine,
        notStaticFuncCallPoint,
        notStaticFuncCallPoint.getLocation().getStartLine() as notStaticFunc_CallPoint


     