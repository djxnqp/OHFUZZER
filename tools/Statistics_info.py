from pathlib import Path

#############################################################工具区#######################################################
def delete_target_file(file_path):
    """
    删除指定路径的文件（含异常处理）
    
    Args:
        file_path: 要删除的文件路径（字符串或 Path 对象）
    
    Returns:
        bool: 删除成功返回 True，失败返回 False
    """
    file = Path(file_path)  # 统一转换为 Path 对象，兼容跨平台
    try:
        # 1. 验证文件是否存在且是文件（不是文件夹）
        if not file.exists():
            print(f"❌ 错误：文件不存在 → {file_path}")
            return False
        if not file.is_file():
            print(f"❌ 错误：不是文件（可能是文件夹） → {file_path}")
            return False
        
        # 2. 执行删除（Path.unlink() 是 pathlib 内置删除方法，等价于 os.remove()）
        file.unlink()  # 若文件被占用，会抛出异常
        print(f"✅ 成功删除文件 → {file_path}")
        return True
    
    except PermissionError:
        print(f"❌ 错误：权限不足，无法删除 → {file_path}")
        return False
    except Exception as e:
        print(f"❌ 错误：删除失败 → {file_path}，原因：{str(e)}")
        return False


def copy_file_to_folder(source_file, target_folder, overwrite=False):
    """
    将源文件拷贝到目标文件夹（含路径处理和异常处理）
    
    Args:
        source_file: 源文件路径（字符串或 Path 对象，必须是文件）
        target_folder: 目标文件夹路径（字符串或 Path 对象）
        overwrite: 是否覆盖目标文件夹中已存在的同名文件（默认 False，不覆盖）
    
    Returns:
        bool: 拷贝成功返回 True，失败返回 False
    """
    # 统一转换为 Path 对象，兼容跨平台路径
    source = Path(source_file)
    target_dir = Path(target_folder)
    
    try:
        # 1. 校验源文件
        if not source.exists():
            print(f"❌ 错误：源文件不存在 → {source_file}")
            return False
        if not source.is_file():
            print(f"❌ 错误：源路径不是文件（可能是文件夹） → {source_file}")
            return False
        
        # 2. 处理目标文件夹（不存在则自动创建）
        target_dir.mkdir(parents=True, exist_ok=True)  # parents=True 支持创建多级文件夹
        
        # 3. 构建目标文件路径（保留源文件原名）
        target_file = target_dir / source.name  # 等价于 os.path.join(target_dir, source.name)
        
        # 4. 处理同名文件覆盖逻辑
        if target_file.exists():
            if overwrite:
                print(f"⚠️  目标文件已存在，将覆盖 → {target_file}")
            else:
                print(f"❌ 错误：目标文件已存在（未开启覆盖） → {target_file}")
                return False
        
        # 5. 执行拷贝（shutil.copy2 保留文件元数据，比 copy 更实用）
        shutil.copy2(source, target_file)  # 源路径 → 目标路径
        print(f"✅ 成功拷贝文件：\n  源文件 → {source_file}\n  目标路径 → {str(target_file)}")
        return True
    
    except PermissionError:
        print(f"❌ 错误：权限不足，无法拷贝 → {source_file}")
        return False
    except Exception as e:
        print(f"❌ 错误：拷贝失败 → {source_file}，原因：{str(e)}")
        return False



import shutil,json

def get_confirm_ok_json_files(folder_path):
    """
    获取指定文件夹下以 Confirm_OK.json 结尾的所有文件路径
    
    Args:
        folder_path: 文件夹路径（相对路径或绝对路径）
    
    Returns:
        list: 符合条件的文件路径列表（Path对象或字符串）
    """
    # 转换为Path对象（自动处理跨平台路径分隔符）
    folder = Path(folder_path)
    
    # 验证文件夹是否存在
    if not folder.is_dir():
        raise ValueError(f"路径 {folder_path} 不是有效的文件夹")
    
    # 筛选条件：以 Confirm_OK.json 结尾的文件
    # glob 方法支持通配符匹配，** 表示递归子文件夹（如需仅当前文件夹，用 * 即可）
    match_files = list(folder.glob("*Confirm_OK.json"))  # 仅当前文件夹
    # match_files = list(folder.glob("**/*Confirm_OK.json"))  # 递归包含子文件夹
    
    # 可选：转换为字符串路径（如需Path对象可直接返回）
    match_files_str = [str(file) for file in match_files]
    
    return match_files_str



def get_confirm_all_json_files(folder_path):
    """
    获取指定文件夹下以 Confirm_OK.json 结尾的所有文件路径
    
    Args:
        folder_path: 文件夹路径（相对路径或绝对路径）
    
    Returns:
        list: 符合条件的文件路径列表（Path对象或字符串）
    """
    # 转换为Path对象（自动处理跨平台路径分隔符）
    folder = Path(folder_path)
    
    # 验证文件夹是否存在
    if not folder.is_dir():
        raise ValueError(f"路径 {folder_path} 不是有效的文件夹")
    
    # 筛选条件：以 Confirm_OK.json 结尾的文件
    # glob 方法支持通配符匹配，** 表示递归子文件夹（如需仅当前文件夹，用 * 即可）
    match_files = list(folder.glob("*.json"))  # 仅当前文件夹
    # match_files = list(folder.glob("**/*Confirm_OK.json"))  # 递归包含子文件夹
    
    # 可选：转换为字符串路径（如需Path对象可直接返回）
    match_files_str = [str(file) for file in match_files]
    
    return match_files_str


def extract_target_filename(full_file_path):
    """
    从完整文件路径中提取目标文件名部分（去掉最后一个_及后面的随机串、#及后面内容）
    
    提取规则（适配新需求）：
    1. 先从完整路径中获取纯文件名（不含路径、不含后缀）
    2. 按 "#" 分割，取前面的部分（去掉 #Confirm_OK/ERROR 相关内容）
    3. 按最后一个 "_" 分割，取前面的部分（去掉 _随机串 内容）
    
    Args:
        full_file_path: 完整文件路径（字符串或 Path 对象）
    
    Returns:
        str: 提取后的目标文件名（如 atiny_socket_428_458_430）
    """
    # 1. 转换为 Path 对象，提取纯文件名（不含路径、不含后缀）
    file = Path(full_file_path)
    filename_without_ext = file.stem  # 示例结果：atiny_socket_428_458_430_b9e47d0a7b086d00aeb6e4454d371096#Confirm_OK
    
    # 2. 按 "#" 分割，取前面的核心部分（去掉 # 及后面的内容）
    core_part = filename_without_ext.split("#")[0]  # 示例结果：atiny_socket_428_458_430_b9e47d0a7b086d00aeb6e4454d371096
    
    # 3. 按【最后一个 "_"】分割，取前面的部分（去掉最后一个_及后面的随机串）
    # rfind("_") 找最后一个 "_" 的索引，若无 "_" 则返回 -1（此时直接返回 core_part）
    last_underscore_idx = core_part.rfind("_")
    if last_underscore_idx == -1:
        # 极端情况：core_part 中没有 "_"（按需求这种情况可能不存在，但做兼容）
        target_name = core_part
    else:
        target_name = core_part[:last_underscore_idx]  # 截取最后一个 "_" 之前的所有内容
    
    return target_name




#提取模块名字
def extract_target_filename(full_file_path,index):
    """
    从完整文件路径中提取目标文件名部分（去掉最后一个_及后面的随机串、#及后面内容）
    
    提取规则（适配新需求）：
    1. 先从完整路径中获取纯文件名（不含路径、不含后缀）
    2. 按 "#" 分割，取前面的部分（去掉 #Confirm_OK/ERROR 相关内容）
    3. 按最后一个 "_" 分割，取前面的部分（去掉 _随机串 内容）
    
    Args:
        full_file_path: 完整文件路径（字符串或 Path 对象）
    
    Returns:
        str: 提取后的目标文件名（如 atiny_socket_428_458_430）
    """
    # 1. 转换为 Path 对象，提取纯文件名（不含路径、不含后缀）
    file = Path(full_file_path)
    filename_without_ext = file.stem  # 示例结果：atiny_socket_428_458_430_b9e47d0a7b086d00aeb6e4454d371096#Confirm_OK
    
    # 2. 按 "#" 分割，取前面的核心部分（去掉 # 及后面的内容）
    core_part = filename_without_ext.split("#")[0]  # 示例结果：atiny_socket_428_458_430_b9e47d0a7b086d00aeb6e4454d371096
    
    ts = core_part.split("_")
    ts[:] = ts[:index]
    
    return "".join(ts)

#############################################################工具区#######################################################
#基线模型二次验证
def fileConfirmOK(sourceDir,targetDir):
    sources = get_confirm_ok_json_files(sourceDir)   #仓库
    targets = get_confirm_ok_json_files(targetDir)   #待验证的目录
    for target in targets:
        etarget = extract_target_filename(target)
        for source in sources:
            esource = extract_target_filename(source)   
            #print(etarget)
            #print(esource)
            if(esource == etarget):
                #删除target
                delete_target_file(target)
                #copy源到target目录
                copy_file_to_folder(source, targetDir, overwrite=True)
                continue

#sourceDir = r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew\SA-Report"
#targetDir = r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-codecheck\nullpointerderef\datasnew\SA-Report" 
#fileConfirmOK(sourceDir,targetDir)

#统计各种类型的漏洞
'''
'''


#print(extract_target_filename(r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-TscanCode\nullpointerderef\datasnew\SA-Report\tre-mem_53_73_63_175b67531d87d1ff52a002695d8d2e2f#Confirm_ERROR.json"))
#folder_path = r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew\SA-Report"
#print(get_confirm_ok_json_files(folder_path)[0])
#delete_target_file(r"D:\1762397476590.docx")
#copy_file_to_folder(r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew\SA-Report\__rem_pio2f_43_75_56_d5a1054cba1316c08bcd059f29bd5c0d#Confirm_ERROR.json", r"D:", overwrite=True)
#print(extract_target_filename(r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew\SA-Report\__rem_pio2f_43_75_56_d5a1054cba1316c08bcd059f29bd5c0d#Confirm_ERROR.json"))

#targetDir = r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-TscanCode\nullpointerderef\datasnew\SA-Report" 


###############################################################统计各个模块漏洞数量#############################################################

targetDirDict = {
    "1mallocfreeNotStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\1mallocfreeNotStatic\datasnew\SA-Report",
    "2nullpointerRefNotStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew\SA-Report",
    "3mallocfreeStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\3mallocfreeStatic\datasnew\SA-Report",
    "4nullpointerRefStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\4nullpointerRefStatic\datasnew\SA-Report",
    "5baseline-codecheck-nullpointerderef" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-codecheck\nullpointerderef\datasnew\SA-Report",
    "5baseline-cppcheck-nullpointerderef" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-cppcheck\nullpointerderef\datasnew\SA-Report",
    "5baseline-TscanCode-nullpointerderef" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-TscanCode\nullpointerderef\datasnew\SA-Report"
}

statisticalResultsDict = {}


def vulnerabilityStatistics(targetDir):
    res = {}
    all_json = get_confirm_all_json_files(targetDir)
    ok_jsons = get_confirm_ok_json_files(targetDir)
    staticAnalysisTotalNum = len(all_json)   #静态分析总数量
    verifiedVulnerabilitiesNum  = len(ok_jsons)  #已经验证的漏洞数量
    res["staticAnalysisTotalNum"] = staticAnalysisTotalNum
    res["verifiedVulnerabilitiesNum"] = verifiedVulnerabilitiesNum
    for ok_json in ok_jsons:                     #统计各个模块漏洞数量
        if "1mallocfreeNotStatic"  in ok_json:
            key = extract_target_filename(ok_json,-3)
        elif "4nullpointerRefStatic" in ok_json:
            key = extract_target_filename(ok_json,-5)
        else:
            key = extract_target_filename(ok_json,-4)
        if key not in res.keys():
            res[key] = 1
        else:
            res[key] = res[key] + 1
    return res


for td in targetDirDict:
    res = vulnerabilityStatistics(targetDirDict[td])
    statisticalResultsDict[td] = res


statisticalResultsDict.update({

    #添加基线手动分析结果（因为比较少采用手动确认）
    "5baseline-codecheck-memleak" : {'staticAnalysisTotalNum': 0, 'verifiedVulnerabilitiesNum': 0},
    "5baseline-cppcheck-memleak" : {'staticAnalysisTotalNum': 2, 'verifiedVulnerabilitiesNum': 2, 'losramfs': 2},
    "5baseline-TscanCode-memleak" :{'staticAnalysisTotalNum': 0, 'verifiedVulnerabilitiesNum': 0}
})

#print(statisticalResultsDict)


with open("Statistics_info.json", "w", encoding="utf-8") as f:
    json.dump(statisticalResultsDict, f, indent=4, ensure_ascii=False)  # indent=4 格式化缩进，ensure_ascii=False 保留中文



###############################################################统计各个模块漏洞数量#############################################################






###############################################################统计基线模型和论文方法的覆盖率#############################################################


targetDirDict_1 = {
    "1mallocfreeNotStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\1mallocfreeNotStatic\datasnew\SA-Report",
    "2nullpointerRefNotStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew\SA-Report",
    "3mallocfreeStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\3mallocfreeStatic\datasnew\SA-Report",
    "4nullpointerRefStatic" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\4nullpointerRefStatic\datasnew\SA-Report"
}

targetDirDict_2 = {
    "5baseline-codecheck-nullpointerderef" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-codecheck\nullpointerderef\datasnew\SA-Report",
    "5baseline-cppcheck-nullpointerderef" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-cppcheck\nullpointerderef\datasnew\SA-Report",
    "5baseline-TscanCode-nullpointerderef" : r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\5baseLine\scan-report-TscanCode\nullpointerderef\datasnew\SA-Report"
}




statisticalResultsDict_coverage = {}
def vulnerabilityStatistics1(targetDir):
    res = {}
    ok_jsons = get_confirm_ok_json_files(targetDir)
    n = 0
    sum_covered_func_count = 0
    sum_edge_count = 0
    for ok_json in ok_jsons:
        n = n + 1
        f = open(ok_json, newline='', encoding='utf-8') 
        data_dict = json.load(f)
        covered_func_count = data_dict["covered_func_count"]
        #print(covered_func_count)
        sum_covered_func_count = sum_covered_func_count + round(covered_func_count / 3165,2)
        edge_count = data_dict["edge_count"]
        #print(edge_count)
        sum_edge_count = sum_edge_count + round(edge_count / 6069,2)
    
    if(n > 0):
        res = {
            "func_coverage": round(sum_covered_func_count / n, 2),
            "edge_coverage": round(sum_edge_count / n, 2),
        }
    else:
        res = {
            "func_coverage": 0.0,
            "edge_coverage": 0.0,
        }
    print(res)
    return res

#论文工具覆盖率计算

n_func = 0
n_edge = 0


func_c_sum = 0
edge_c_sum = 0

for td in targetDirDict_1:
    res = vulnerabilityStatistics1(targetDirDict_1[td])
    if(res["func_coverage"] != float(0)):
        n_func = n_func + 1
        func_c_sum = func_c_sum + res["func_coverage"]
    if(res["edge_coverage"] != float(0)):
        n_edge = n_edge + 1
        edge_c_sum = edge_c_sum + res["edge_coverage"]



statisticalResultsDict_coverage["local_tool"] = {
    "func_coverage": round(func_c_sum / n_func, 2),
    "edge_coverage": round(edge_c_sum / n_edge, 2)
}



for td in targetDirDict_2:
    res = vulnerabilityStatistics1(targetDirDict_2[td])
    statisticalResultsDict_coverage[td] = res


#存在两个内存泄漏，手动执行测试用例已经验证
statisticalResultsDict_coverage["5baseline-cppcheck-nullpointerderef"] = {
    "func_coverage": 0.03,
    "edge_coverage": 0.03
}


with open("Statistics_coverage_info.json", "w", encoding="utf-8") as f:
    json.dump(statisticalResultsDict_coverage, f, indent=4, ensure_ascii=False)  # indent=4 格式化缩进，ensure_ascii=False 保留中文


###############################################################统计基线模型和论文方法的覆盖率#############################################################




