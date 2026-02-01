import cpp

predicate isTarget(Function f) {
  f.getName() = "RamfsMount"
}

/**
 * 定义调用链关系：caller 最终调用到 target
 */
predicate reaches(Function caller, Function target) {
  caller.calls(target)
  or exists(Function mid | caller.calls(mid) and reaches(mid, target))
}

from Function root, Function target
where isTarget(target) and reaches(root, target)
  and not exists(Function higher | higher.calls(root))
select root, "这是调用链的根函数节点"