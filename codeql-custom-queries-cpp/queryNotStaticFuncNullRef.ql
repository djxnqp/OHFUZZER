/**
 * @name 对于静态函数，其指针参数在解引用前缺少NULL检查（修正版）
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
    nullCheck.getLocation().getStartLine() < useExpr.getLocation().getStartLine()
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
  not hasNullCheck(p, unsafe) 
select unsafe,
  "函数 '" + f.getName() + "' 的指针参数 '" + p.getName() +
  "' 在解引用前未进行 NULL 检查",getFunctionHeaderOrEmpty(f) as caller_headerfile,
  unsafe.getLocation().getStartLine() as focusLine