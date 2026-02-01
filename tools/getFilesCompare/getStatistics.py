

import shutil,json,os
from pathlib import Path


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


def get_confirm_error_json_files(folder_path):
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
    match_files = list(folder.glob("*Confirm_ERROR.json"))  # 仅当前文件夹
    # match_files = list(folder.glob("**/*Confirm_OK.json"))  # 递归包含子文件夹
    
    # 可选：转换为字符串路径（如需Path对象可直接返回）
    match_files_str = [str(file) for file in match_files]
    
    return match_files_str

def get_list_comparison(list1, list2, list1_name="列表1", list2_name="列表2"):
    """
    比较两个列表，返回它们的交集和差集。

    :param list1: 第一个列表
    :param list2: 第二个列表
    :param list1_name: 第一个列表的名称，用于输出
    :param list2_name: 第二个列表的名称，用于输出
    :return: 一个包含交集、list1独有的元素、list2独有的元素的元组
    """
    set1 = set(list1)
    set2 = set(list2)

    # 交集 (无序，去重)
    intersection = list(set1 & set2)

    # 差集 (无序，去重)
    only_in_list1 = list(set1 - set2)
    only_in_list2 = list(set2 - set1)
    return (intersection,only_in_list1,only_in_list2)


def copy_file_to_path(source_file, target_path):
    """
    将源文件拷贝到目标路径，保持原文件名不变
    
    参数:
        source_file (str): 源文件的完整路径或相对路径
        target_path (str): 目标路径，可以是目录路径或完整的文件路径
                          如果是目录路径，文件将保持原文件名拷贝到该目录下
                          如果是文件路径，文件将以该文件名保存（但函数设计为不改名，建议传入目录路径）
    """
    # 检查源文件是否存在
    if not os.path.exists(source_file):
        raise FileNotFoundError(f"源文件不存在: {source_file}")
    
    if not os.path.isfile(source_file):
        raise IsADirectoryError(f"指定的源路径不是文件: {source_file}")
    
    # 处理目标路径
    if os.path.isdir(target_path):
        # 如果目标是目录，使用原文件名构建目标文件路径
        file_name = os.path.basename(source_file)
        target_file = os.path.join(target_path, file_name)
    else:
        # 如果目标是文件路径，直接使用（虽然函数设计为不改名，但保留此功能）
        target_file = target_path
    
    # 执行拷贝
    shutil.copy2(source_file, target_file)
    print(f"文件已成功拷贝到: {target_file}")
llm_errpr_report_files = get_confirm_error_json_files(r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew\SA-Report")
monituihuo_errpr_report_files = get_confirm_error_json_files(r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\2nullpointerRefNotStatic\datasnew1\SA-Report")


llmDictTemp = {}
monituihuoDictTemp = {}


llmModuleList = []
monituihuoModuleList = []



for llm_errpr_report_file in llm_errpr_report_files:
    t = extract_target_filename(llm_errpr_report_file)
    llmDictTemp[t] = llm_errpr_report_file
    llmModuleList.append(t)


for monituihuo_errpr_report_file in monituihuo_errpr_report_files:
    t = extract_target_filename(monituihuo_errpr_report_file)
    monituihuoDictTemp[t] = monituihuo_errpr_report_file
    monituihuoModuleList.append(t)




intersection,only_in_llmlist,only_in_monituihuolist = get_list_comparison(llmModuleList,monituihuoModuleList)
#print(intersection)

#存储交集文件
for t in intersection:
    copy_file_to_path(llmDictTemp[t],r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\tools\getFilesCompare\common")


#存储差集文件
for t in only_in_llmlist:
    copy_file_to_path(llmDictTemp[t],r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\tools\getFilesCompare\LLM")



for t in only_in_monituihuolist:
    copy_file_to_path(monituihuoDictTemp[t],r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\tools\getFilesCompare\monituihuo")