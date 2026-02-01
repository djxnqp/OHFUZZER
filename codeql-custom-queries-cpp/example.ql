import cpp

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

from Function leafFunc, int callDepth, string callPath, int callId,Function wcstoxFunc, Function iswspaceFunc,string firstName
where
    firstName  = "wcstox" and
    findWcstoxToIsWspaceChain(leafFunc, callDepth, callPath, callId,wcstoxFunc,iswspaceFunc,firstName)
select
    "深度: " + (callDepth + 1).toString(), // +1 是因为我们额外添加了第一层调用 (wcstox -> iswspace)
    "路径: " + callPath
  //  "第一个函数: " + wcstoxFunc.getType().getName() + " " + wcstoxFunc.getName() + "(" + wcstoxFunc.getParameterString() + ")",
