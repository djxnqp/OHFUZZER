

import cpp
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
  result = "找不到这个函数的头文件"
}

from Function f
where
    f.getFile().getRelativePath() = "components/connectivity/lwm2m/core/bootstrap.c" and exists( Expr e | 
        e.getLocation().getStartLine() = 144    and e.getEnclosingFunction() = f
        
    ) 

select 
    f.getType().getName() + " " + f.getName() + "(" + f.getParameterString() + ")" as func_info,
    f.getBlock().getLocation().getStartLine() as func_block_start_line,
    f.getBlock().getLocation().getEndLine() as func_block_end_line,
    getFunctionHeaderOrEmpty(f) as caller_headerfile