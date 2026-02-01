/**
 * @name 查询可能没有释放的malloc指针
 * @id cpp/unsafe-deref-liteos-fixed
 */
import cpp
import semmle.code.cpp.dataflow.new.DataFlow
import semmle.code.cpp.controlflow.ControlFlowGraph
import semmle.code.cpp.controlflow.Dominance

// ------------------- 基础谓词 -------------------
predicate isMalloc(Function f) { f.getName().matches("%malloc%") or f.getName().matches("%atiny_malloc%") }
predicate isFree(Function f)   { f.getName().matches("%free%") }

class MallocCall extends FunctionCall { MallocCall() { isMalloc(this.getTarget()) } }
class FreeCall   extends FunctionCall { FreeCall()   { isFree(this.getTarget()) } }

module MallocToFreeConfig implements DataFlow::ConfigSig {
  predicate isSource(DataFlow::Node node) { exists(MallocCall m | node.asExpr() = m) }
  predicate isSink(DataFlow::Node node)   { exists(FreeCall f | node.asExpr() = f.getArgument(0)) }
}
module MallocFlow = DataFlow::Global<MallocToFreeConfig>;

// ------------------- 辅助谓词 -------------------
predicate isFreedBeforeReturn(MallocCall m, ReturnStmt ret) {
  exists(FreeCall f |
    f.getEnclosingFunction() = m.getEnclosingFunction() and
    MallocFlow::flow(DataFlow::exprNode(m), DataFlow::exprNode(f.getArgument(0))) and
    dominates(f.getBasicBlock(), ret.getBasicBlock())
  )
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



// ------------------- 查询主体 -------------------
from Function func, MallocCall m, ReturnStmt ret
where
  m.getEnclosingFunction() = func and
  ret.getEnclosingFunction() = func and
  m.getBasicBlock().getASuccessor*() = ret.getBasicBlock() and
  not isFreedBeforeReturn(m, ret) and
  not func.isStatic() and

  // 排除参数指针直接返回的情况
  not exists(Parameter p |
    p.getFunction() = func and
    p.getType() instanceof PointerType and
    p.getAnAssignedValue() = m
  )

  // 排除函数返回值直接返回 malloc 结果的情况
  and not exists(Variable v, Expr returnExpr |
    func.getType() instanceof PointerType and
    v.getAnAssignedValue() = m and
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
    isReturnUnderDirectAllocFail(m, ret) or
    isReturnUnderLValueNullGuard(m, ret) or
    isReturnUnderAssignNullGuard(m, ret) or
    isReturnUnderVarNullGuard(m, ret) or
    isReturnUnderAssignEqNull(m, ret) or
    isReturnUnderOrAssignEqNull(m, ret) or
    isReturnUnderPreAssignVarNullGuard(m, ret) or
    isReturnUnderOrWithAssignBangMalloc(m,ret)
  )

select m,
  "Function " + func.getName() +
  " has malloc at line " + m.getLocation().getStartLine() +
  " that may not be freed before return at line " + ret.getLocation().getStartLine() as unsafe_info,
  ret.getLocation().getStartLine() as focusLine,
  func.getType().getName() + " " + func.getName() + "(" + func.getParameterString() + ")" as func_info,
  func.getBlock().getLocation().getStartLine() as func_block_start_line,
  func.getBlock().getLocation().getEndLine() as func_block_end_line,
  func.getFile().getRelativePath() as func_path
