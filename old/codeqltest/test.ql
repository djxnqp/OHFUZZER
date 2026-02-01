import cpp

/**
 * 查找没有 NULL 检查的指针参数使用
 */
from Function f, Parameter p, Expr e, Expr ifExpr, Expr nullCheck
where
    f.hasBody() and               // 只考虑有函数体的函数
    not f.isStatic() and          // 排除 static 函数
    p.getFunction() = f and       // 参数属于该函数
    p.getType().hasQualifiedName("pointer") and // 参数类型为指针
    e = p.getAnAccess() and       // 获取对参数的访问
    e.toString().matches("->*") and // 查找成员访问（->）
    exists(IfStmt ifStmt |       // 查找 if 语句
        ifExpr = ifStmt.getCondition() and  // 确保这是 if 语句的条件部分
        not exists(Expr nullCheck |   // 查找 NULL 判断
            nullCheck = ifExpr and 
            nullCheck.getParent() = ifExpr and // 确保 nullCheck 是 ifExpr 的父节点
            (nullCheck.toString().matches(p.getName() + " == NULL") or // 检查 param == NULL
             nullCheck.toString().matches(p.getName() + " != NULL") or // 检查 param != NULL
             nullCheck.toString().matches("!" + p.getName()) or         // 检查 if (!param)
             nullCheck.toString().matches(p.getName()))                  // 检查 if (param)
        )
    )
select f, p, e, f.getLocation()