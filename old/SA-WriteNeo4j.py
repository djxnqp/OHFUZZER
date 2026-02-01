import angr, os, textwrap
from collections import deque, defaultdict
from neo4j import GraphDatabase, basic_auth
import Documents, pickle

NEO4J_URI  = "bolt://124.71.108.141:7687"
NEO4J_USER = "neo4j"
NEO4J_PASS = "jiafei123"
driver = GraphDatabase.driver(NEO4J_URI, auth=basic_auth(NEO4J_USER, NEO4J_PASS))

missAPIs = []

# ---------- 工具 ----------
def addr2name(addr, cfg):
    if addr not in addr2name.cache:
        f = cfg.kb.functions.function(addr=addr)
        addr2name.cache[addr] = f.name if f else f"sub_{addr:x}"
    return addr2name.cache[addr]
addr2name.cache = {}

# ---------- 反汇编 snippet ----------
def get_asm_snippet(proj, call_addr, ctx=10):
    """
    以 call_addr 为中心，向前、向后各反汇编 ctx 条指令（含自身）。
    返回字符串，一行一条指令。
    """
    try:
        md = proj.arch.capstone               # 已初始化好的 capstone 实例
        md.detail = False                     # 只要汇编文本，不要细节
        bytes_before = 40                     # 保险字节数，ARM 一条指令 4 B
        bytes_after  = 40
        start = max(call_addr - bytes_before, proj.loader.min_addr)
        end   = min(call_addr + bytes_after,  proj.loader.max_addr)
        data  = proj.loader.memory.load(start, end - start)
        insns = list(md.disasm(data, start))

        # 找到 call_addr 对应的索引
        idx = next((i for i, ins in enumerate(insns) if ins.address == call_addr), None)
        if idx is None:
            return f"{call_addr:08x}: <bl not found>"

        first = max(0, idx - ctx)
        last  = min(len(insns), idx + ctx + 1)
        lines = [f"{ins.address:08x}: {ins.mnemonic}\t{ins.op_str}"
                 for ins in insns[first:last]]
        return "\n".join(lines)
    except Exception as e:
        return f"{call_addr:08x}: <disasm error: {e}>"

# ================= 1. 新增：只取单条 bl 指令 =================
def get_single_asm(proj, call_addr):
    """仅返回 call_addr 处那条 bl 指令文本"""
    try:
        blk = proj.factory.block(call_addr, num_inst=1)
        for ins in blk.capstone.insns:
            if ins.address == call_addr:
                return f"{ins.address:08x}: {ins.mnemonic}\t{ins.op_str}"
        return f"{call_addr:08x}: <bl not found>"
    except Exception as e:
        return f"{call_addr:08x}: <error {e}>"

# ================= 2. 替换：写边逻辑 =================
def write_whole_tree(tree, cfg, proj, call_sites):
    with driver.session() as s:
        # 1) 写节点
        for caller in tree:
            s.run("MERGE (n:Func {addr: $addr}) ON CREATE SET n.name = $name",
                  addr=caller, name=addr2name(caller, cfg))

        # 2) 写边：新增 call_asm_single 属性
        for (caller, callee), addrs in call_sites.items():
            for call_addr in addrs:
                asm_ctx    = get_asm_snippet(proj, call_addr)   # 原前后片段
                asm_single = get_single_asm(proj, call_addr)    # 新增单条
                s.run("""
                    MATCH (caller:Func {addr: $ca})
                    MATCH (callee:Func {addr: $ce})
                    MERGE (caller)-[r:CALL]->(callee)
                    ON CREATE SET r.call_site       = $cs,
                                  r.asm             = $asm,
                                  r.call_asm_single = $single
                    ON MATCH  SET r.call_site       = $cs,
                                  r.asm             = $asm,
                                  r.call_asm_single = $single
                """, ca=caller, ce=callee, cs=call_addr,
                     asm=asm_ctx, single=asm_single)
        edge_cnt = sum(len(v) for v in tree.values())
        print(f"[+] 写入完成，共 {edge_cnt} 条边（含单条 bl 指令）")

# ---------- 打印树 ----------
def print_tree(root_addr, cfg, tree):
    stack, visited = [(root_addr, 0)], set()
    while stack:
        addr, depth = stack.pop()
        if addr in visited:
            continue
        visited.add(addr)
        name = addr2name(addr, cfg)
        indent = '  ' * depth
        print(f"{indent}{name} (0x{addr:x})")
        for child in reversed(tree.get(addr, [])):
            stack.append((child, depth + 1))

# ---------- 主流程 ----------
def storeSystemCallCFG(target):
    global missAPIs
    ELF = r"D:\my1\out\realview-pbx-a9\Huawei_LiteOS.elf"
    proj = angr.Project(ELF, load_options={'auto_load_libs': False})
    cfg  = proj.analyses.CFGFast(data_references=True)

    root = cfg.kb.functions.function(name=target)
    if root is None:
        print(f"[!] 找不到函数：{target}")
        missAPIs.append(target)
        return

    tree       = defaultdict(list)          # caller -> [callee]
    call_sites = defaultdict(list)          # (caller,callee) -> [call_addr]
    visited    = set()
    queue      = deque([root.addr])

    while queue:
        caller_addr = queue.popleft()
        if caller_addr in visited:
            continue
        visited.add(caller_addr)

        # 遍历该函数所有基本块，找 bl 指令
        func = cfg.kb.functions.function(addr=caller_addr)
        if not func:
            continue
        for blk in func.blocks:
            for ins in blk.capstone.insns:
                if ins.insn.mnemonic in ('bl', 'blr') and ins.insn.operands:
                    # 取跳转目标
                    target_op = ins.insn.operands[-1]
                    if target_op.type == 2:          # 立即数
                        callee_addr = target_op.imm
                    else:
                        continue          # 寄存器跳转忽略
                    if callee_addr == caller_addr:    # 去尾递归
                        continue
                    tree[caller_addr].append(callee_addr)
                    call_sites[(caller_addr, callee_addr)].append(ins.address)
                    if callee_addr not in visited:
                        queue.append(callee_addr)

    print(f"调用树（从 {target} 到叶子）：")
    print_tree(root.addr, cfg, tree)
    write_whole_tree(tree, cfg, proj, call_sites)

# ---------- 批量跑 ----------
datas = [v for v in vars(Documents).values() if isinstance(v, dict)]
for data in datas[1:]:
    for api in data["APIs"]:
        storeSystemCallCFG(api["api_name"])

driver.close()

with open('missapi_list.pkl', 'wb') as f:
    pickle.dump(missAPIs, f)
with open('missapi_list.pkl', 'rb') as f:
    print(pickle.load(f))



# #!/usr/bin/env python3
# # -*- coding: utf-8 -*-
# """
# 从 Neo4j 中拉取以 LOS_MuxPost 为根的全部完整调用路径
# 并打印成：
# "函数A" 跳转指令: bl xxx、跳转指令上下文: yyy  "函数B" 跳转指令: bl xxx、跳转指令上下文: yyy  "函数C" ...
# """

# from neo4j import GraphDatabase

# # ========== 连接信息 ==========
# URI      = "bolt://124.71.108.141:7687"
# USER     = "neo4j"
# PASSWORD = "jiafei123"

# driver = GraphDatabase.driver(URI, auth=(USER, PASSWORD))

# # ========== Cypher：根到叶子的完整路径 ==========
# QUERY = """
# MATCH path = (root:Func {name:"LOS_MuxPost"})-[:CALL*..]->(leaf:Func)
# WHERE NOT (leaf)-[:CALL]->()      // 叶子：不再调用别人
# RETURN [n IN nodes(path) | n.name]               AS names,
#        [n IN nodes(path) | n.addr]               AS addrs,
#        [r IN relationships(path) | r.call_asm_single] AS bls,
#        [r IN relationships(path) | r.asm]            AS asm_ctx
# """

# # ========== 核心：拼接成指定格式 ==========
# def get_all_paths() -> list[str]:
#     with driver.session() as sess:
#         records = sess.run(QUERY)
#         paths = []
#         for rec in records:
#             names   = rec["names"]      # List[str]
#             addrs   = rec["addrs"]
#             bls     = rec["bls"]        # List[str]
#             asm_ctx = rec["asm_ctx"]    # List[str]
#             path_parts = []
#             for i in range(len(names) - 1):
#                 caller = names[i]
#                 callee = names[i + 1]
#                 bl_single = bls[i].strip()
#                 ctx_single = asm_ctx[i].strip()
#                 path_parts.append(
#                     f'{caller}(0x{addrs[i]:x}) \n<<<跳转指令: {bl_single},跳转指令上下文: {ctx_single}>>>\n'
#                 )
#             # 最后叶子函数
#             path_parts.append(f'{names[-1]}(0x{addrs[-1]:x})')
#             paths.append("  ".join(path_parts))
#         return paths

# # ========== 运行 & 打印 ==========
# if __name__ == "__main__":
#     paths = get_all_paths()
#     print(f"共 {len(paths)} 条完整路径：\n")
#     for idx, p in enumerate(paths, 1):
#         print(f"########第{idx:03d} 条路径:########\n{p}")

# driver.close()