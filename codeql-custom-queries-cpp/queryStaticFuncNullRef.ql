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
      ) or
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
      deref.getEnclosingFunction() = staticMethod
    )
    or
    exists(FieldAccess deref |
      focusType = deref and 
      deref.getQualifier() = ptrParam.getAnAccess() and
      deref.getEnclosingFunction() = staticMethod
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
      deref.getEnclosingFunction() = staticMethod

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
  exists(FunctionCall call, Expr arg, IfStmt ifStmt, Expr condition |
    // 找到调用静态方法的调用
    call.getTarget() = staticMethod and
    call.getEnclosingFunction() = caller and
    // 找到对应的参数
    arg = getArgumentForParameter(call, ptrParam) and
    // 找到if语句进行NULL检查
    ifStmt.getEnclosingFunction() = caller and
    condition = ifStmt.getCondition() and
    // 检查条件中是否包含对参数的NULL检查
    (
      // 检查 arg == NULL 或 arg == 0
      exists(EqualityOperation eq |
        eq.getParent*() = condition and
        (
          (eq.getLeftOperand() = arg and 
           eq.getRightOperand().getValue().toInt() = 0) or
          (eq.getRightOperand() = arg and 
           eq.getLeftOperand().getValue().toInt() = 0)
        )
      ) or
      // 检查 arg != NULL 或 arg != 0  
      exists(RelationalOperation rel |
        rel.getParent*() = condition and
        rel.getOperator() = "!=" and
        (
          (rel.getLeftOperand() = arg and 
           rel.getRightOperand().getValue().toInt() = 0) or
          (rel.getRightOperand() = arg and 
           rel.getLeftOperand().getValue().toInt() = 0)
        )
      ) or
      //!p
      exists(UnaryOperation notOp |
        notOp.getParent*() = condition and
        notOp.getOperator() = "!"  and
        notOp.getOperand() = arg
      ) or
      //if(p)
      exists( VariableAccess ee | 
        ee.getParent*() = condition and
        ee = arg
      )

    ) and
    // NULL检查在调用之前
    ifStmt.getASuccessor+() = call
  )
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
    result = header.getAbsolutePath()
  )
  or
  not exists(getFunctionHeader(f)) and
  result = "The function is defined in a C file and there is no need to include a header file."
}


// 主查询：查找潜在的漏洞
from StaticMethodWithPointerParams staticMethod, Parameter ptrParam,
     FirstNonStaticCaller caller,Expr focusType
where
  // 静态方法中的指针参数在解引用前未进行NULL检查
  pointerParamDereferencedWithoutNullCheck(staticMethod, ptrParam,focusType) and
  // 找到第一个调用此静态方法的非静态方法
  exists(FunctionCall call |
    call.getTarget() = staticMethod and
    call.getEnclosingFunction() = caller
  ) and
  // 非静态调用者也没有对参数进行NULL检查
  not nonStaticCallerChecksNullBeforeCall(caller, staticMethod, ptrParam)
select staticMethod, 
       "静态方法 '" + staticMethod.getName() + 
       "' 的参数 '" + ptrParam.getName() + 
       "' 在解引用前未进行NULL检查，且调用者 '" + 
       caller.getName() + "' 也未进行NULL检查",
       caller.getLocation(),getFunctionHeaderOrEmpty(caller) as caller_headerfile
       ,focusType.getLocation().getStartLine() as focusLine