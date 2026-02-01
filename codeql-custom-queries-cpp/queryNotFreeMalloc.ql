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




from Function func, MallocCall malloc, ReturnStmt ret,string a
where
  malloc.getEnclosingFunction() = func and
  ret.getEnclosingFunction() = func and

  // 存在一条控制流路径从 malloc 到 return
  malloc.getBasicBlock().getASuccessor*() = ret.getBasicBlock() and
  //filterNotRightNull(malloc) and

  //没有证据表明 malloc 的值在这条路径上被 free
  not isFreedBeforeReturn(malloc, ret)  and
  a = ""
select malloc,
  "Function " + func.getName() +
  " has malloc at line " + malloc.getLocation().getStartLine() +
  " that may not be freed before return at line " +
  ret.getLocation().getStartLine(),ret.getLocation().getStartLine() as focusLine,
  getFunctionHeaderOrEmpty(func) as caller_headerfile