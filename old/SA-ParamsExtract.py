#!/usr/bin/env python3
"""
支持递归结构体分析的C语言API参数提取工具
"""

import os
import re
import argparse
import Documents, pickle
from pathlib import Path


class RecursiveTypeAnalyzer:
    """支持递归的类型分析器"""
    
    def __init__(self, project_path):
        self.project_path = project_path
        self.struct_definitions = {}
        self.typedef_mappings = {}
        self.enum_definitions = {}
        self.union_definitions = {}
        self._collect_type_definitions()
    
    def _collect_type_definitions(self):
        """收集项目中的所有类型定义"""
        source_files = []
        for root, dirs, files in os.walk(self.project_path):
            for file in files:
                if file.endswith(('.h', '.c')):
                    source_files.append(os.path.join(root, file))
        
        print(f"扫描 {len(source_files)} 个文件收集类型定义...")
        
        for source_file in source_files:
            self._parse_source_file(source_file)
        
        # 递归解析嵌套结构体
        self._resolve_nested_structures()
    
    def _parse_source_file(self, file_path):
        """解析源文件中的类型定义"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()
                self._extract_struct_definitions(content, os.path.basename(file_path))
                self._extract_typedefs(content)
                self._extract_enum_definitions(content, os.path.basename(file_path))
                self._extract_union_definitions(content, os.path.basename(file_path))
                
        except Exception as e:
            pass
    
    def _extract_struct_definitions(self, content, filename):
        """提取结构体定义"""
        # 改进的正则表达式，支持嵌套结构体
        struct_pattern = r'typedef\s+struct\s+(\w+)?\s*\{([^{}]*(?:\{[^{}]*\}[^{}]*)*)\}\s*(\w+)\s*;'
        matches = re.finditer(struct_pattern, content, re.MULTILINE | re.DOTALL)
        
        for match in matches:
            struct_tag = match.group(1) or "anonymous"
            struct_body = match.group(2)
            struct_name = match.group(3)
            
            clean_body = self._clean_struct_body(struct_body)
            
            self.struct_definitions[struct_name] = {
                'tag': struct_tag,
                'definition': clean_body,
                'file': filename,
                'full_definition': f"typedef struct {struct_tag} {{\n{clean_body}\n}} {struct_name};",
                'nested_types': self._extract_nested_types_from_struct(clean_body)
            }
    
    def _extract_nested_types_from_struct(self, struct_body):
        """从结构体体中提取嵌套的类型引用"""
        nested_types = set()
        
        # 匹配类型声明
        type_patterns = [
            r'\b(struct\s+\w+)\s*\*?\s*\w+',  # struct 类型
            r'\b(union\s+\w+)\s*\*?\s*\w+',   # union 类型
            r'\b(enum\s+\w+)\s*\*?\s*\w+',    # enum 类型
            r'\b(\w+)\s*\*?\s*\w+\s*\[?',     # 基本类型和typedef
        ]
        
        for pattern in type_patterns:
            matches = re.finditer(pattern, struct_body)
            for match in matches:
                type_name = match.group(1) if match.lastindex else match.group(0)
                # 清理类型名
                type_name = re.sub(r'\s*\*?\s*\w+.*$', '', type_name).strip()
                if type_name and type_name not in ['char', 'int', 'float', 'double', 'void', 'short', 'long', 'signed', 'unsigned']:
                    nested_types.add(type_name)
        
        return list(nested_types)
    
    def _extract_enum_definitions(self, content, filename):
        """提取枚举定义"""
        enum_pattern = r'typedef\s+enum\s+(\w+)?\s*\{([^}]+)\}\s*(\w+)\s*;'
        matches = re.finditer(enum_pattern, content, re.MULTILINE | re.DOTALL)
        
        for match in matches:
            enum_tag = match.group(1) or "anonymous"
            enum_body = match.group(2)
            enum_name = match.group(3)
            
            self.enum_definitions[enum_name] = {
                'tag': enum_tag,
                'definition': enum_body.strip(),
                'file': filename
            }
    
    def _extract_union_definitions(self, content, filename):
        """提取联合体定义"""
        union_pattern = r'typedef\s+union\s+(\w+)?\s*\{([^}]+)\}\s*(\w+)\s*;'
        matches = re.finditer(union_pattern, content, re.MULTILINE | re.DOTALL)
        
        for match in matches:
            union_tag = match.group(1) or "anonymous"
            union_body = match.group(2)
            union_name = match.group(3)
            
            self.union_definitions[union_name] = {
                'tag': union_tag,
                'definition': union_body.strip(),
                'file': filename
            }
    
    def _extract_typedefs(self, content):
        """提取简单的typedef定义"""
        typedef_pattern = r'typedef\s+([\w\s*]+)\s+(\w+)\s*;'
        matches = re.finditer(typedef_pattern, content)
        
        for match in matches:
            original_type = match.group(1).strip()
            alias = match.group(2).strip()
            self.typedef_mappings[alias] = original_type
    
    def _clean_struct_body(self, body):
        """清理结构体体内容"""
        lines = body.split('\n')
        clean_lines = []
        
        for line in lines:
            line = line.strip()
            if line and not line.startswith('#'):
                # 移除行内注释
                if '//' in line:
                    line = line.split('//')[0].strip()
                if '/*' in line and '*/' in line:
                    line = re.sub(r'/\*.*?\*/', '', line).strip()
                if line:
                    clean_lines.append("    " + line)
        
        return '\n'.join(clean_lines)
    
    def _resolve_nested_structures(self):
        """递归解析嵌套的结构体"""
        max_depth = 5  # 防止无限递归
        for depth in range(max_depth):
            new_types_found = False
            
            for struct_name, struct_info in list(self.struct_definitions.items()):
                for nested_type in struct_info['nested_types']:
                    # 如果嵌套类型还没有定义，尝试在项目中查找
                    if (nested_type not in self.struct_definitions and 
                        nested_type not in self.enum_definitions and 
                        nested_type not in self.union_definitions):
                        
                        # 尝试解析嵌套类型
                        if self._try_resolve_nested_type(nested_type):
                            new_types_found = True
            
            if not new_types_found:
                break
    
    def _try_resolve_nested_type(self, type_name):
        """尝试解析嵌套类型"""
        # 在项目中查找该类型的定义
        source_files = []
        for root, dirs, files in os.walk(self.project_path):
            for file in files:
                if file.endswith(('.h', '.c')):
                    source_files.append(os.path.join(root, file))
        
        for source_file in source_files:
            try:
                with open(source_file, 'r', encoding='utf-8', errors='ignore') as f:
                    content = f.read()
                    
                    # 查找结构体定义
                    struct_pattern = rf'typedef\s+struct\s+(\w+)?\s*\{{([^{{}}]*(?:\{{[^{{}}]*\}}[^{{}}]*)*)\}}\s*{re.escape(type_name)}\s*;'
                    struct_match = re.search(struct_pattern, content, re.MULTILINE | re.DOTALL)
                    if struct_match:
                        struct_tag = struct_match.group(1) or "anonymous"
                        struct_body = struct_match.group(2)
                        clean_body = self._clean_struct_body(struct_body)
                        
                        self.struct_definitions[type_name] = {
                            'tag': struct_tag,
                            'definition': clean_body,
                            'file': os.path.basename(source_file),
                            'full_definition': f"typedef struct {struct_tag} {{\n{clean_body}\n}} {type_name};",
                            'nested_types': self._extract_nested_types_from_struct(clean_body)
                        }
                        return True
                    
                    # 查找枚举定义
                    enum_pattern = rf'typedef\s+enum\s+(\w+)?\s*\{{([^}}]+)\}}\s*{re.escape(type_name)}\s*;'
                    enum_match = re.search(enum_pattern, content, re.MULTILINE | re.DOTALL)
                    if enum_match:
                        enum_tag = enum_match.group(1) or "anonymous"
                        enum_body = enum_match.group(2)
                        
                        self.enum_definitions[type_name] = {
                            'tag': enum_tag,
                            'definition': enum_body.strip(),
                            'file': os.path.basename(source_file)
                        }
                        return True
                    
                    # 查找联合体定义
                    union_pattern = rf'typedef\s+union\s+(\w+)?\s*\{{([^}}]+)\}}\s*{re.escape(type_name)}\s*;'
                    union_match = re.search(union_pattern, content, re.MULTILINE | re.DOTALL)
                    if union_match:
                        union_tag = union_match.group(1) or "anonymous"
                        union_body = union_match.group(2)
                        
                        self.union_definitions[type_name] = {
                            'tag': union_tag,
                            'definition': union_body.strip(),
                            'file': os.path.basename(source_file)
                        }
                        return True
                        
            except Exception:
                continue
        
        return False
    
    def get_parameter_type_info(self, param_declaration):
        """获取参数的详细类型信息"""
        type_info = {
            'declaration': param_declaration,
            'base_type': 'unknown',
            'is_pointer': False,
            'is_struct': False,
            'is_enum': False,
            'is_union': False,
            'struct_definition': None,
            'enum_definition': None,
            'union_definition': None,
            'typedef_original': None,
            'nested_types': []
        }
        
        if '*' in param_declaration:
            type_info['is_pointer'] = True
        
        # 提取类型名称
        clean_decl = re.sub(r'\b\w+$', '', param_declaration).strip()
        clean_decl = re.sub(r'\*\s*\w+$', '*', clean_decl).strip()
        
        base_type_match = re.match(r'^(\w+(?:\s*\*)*)', clean_decl)
        if base_type_match:
            base_type = base_type_match.group(1).replace('*', '').strip()
            type_info['base_type'] = base_type
            
            if base_type in self.struct_definitions:
                type_info['is_struct'] = True
                type_info['struct_definition'] = self.struct_definitions[base_type]
                type_info['nested_types'] = self.struct_definitions[base_type]['nested_types']
            elif base_type in self.enum_definitions:
                type_info['is_enum'] = True
                type_info['enum_definition'] = self.enum_definitions[base_type]
            elif base_type in self.union_definitions:
                type_info['is_union'] = True
                type_info['union_definition'] = self.union_definitions[base_type]
            elif base_type in self.typedef_mappings:
                type_info['typedef_original'] = self.typedef_mappings[base_type]
        
        return type_info
    
    def get_recursive_type_info(self, type_name, visited=None, depth=0):
        """递归获取类型信息"""
        if visited is None:
            visited = set()
        
        if type_name in visited or depth > 5:  # 防止无限递归
            return {}
        
        visited.add(type_name)
        
        type_info = {}
        
        if type_name in self.struct_definitions:
            struct_info = self.struct_definitions[type_name]
            type_info = {
                'name': type_name,
                'type': 'struct',
                'definition': struct_info['full_definition'],
                'file': struct_info['file'],
                'nested_types': {}
            }
            
            # 递归处理嵌套类型
            for nested_type in struct_info['nested_types']:
                if nested_type not in visited:
                    nested_info = self.get_recursive_type_info(nested_type, visited, depth + 1)
                    if nested_info:
                        type_info['nested_types'][nested_type] = nested_info
        
        elif type_name in self.enum_definitions:
            enum_info = self.enum_definitions[type_name]
            type_info = {
                'name': type_name,
                'type': 'enum',
                'definition': f"typedef enum {enum_info['tag']} {{\n{enum_info['definition']}\n}} {type_name};",
                'file': enum_info['file']
            }
        
        elif type_name in self.union_definitions:
            union_info = self.union_definitions[type_name]
            type_info = {
                'name': type_name,
                'type': 'union',
                'definition': f"typedef union {union_info['tag']} {{\n{union_info['definition']}\n}} {type_name};",
                'file': union_info['file']
            }
        
        elif type_name in self.typedef_mappings:
            type_info = {
                'name': type_name,
                'type': 'typedef',
                'original': self.typedef_mappings[type_name]
            }
        
        return type_info


class RecursiveAPIExtractor:
    """支持递归结构体分析的API提取器"""
    
    def __init__(self, api_name, project_path):
        self.api_name = api_name
        self.project_path = project_path
        self.type_analyzer = RecursiveTypeAnalyzer(project_path)
        self.results = []
    
    def extract_from_project(self):
        """从项目中提取API调用"""
        c_files = []
        for root, dirs, files in os.walk(self.project_path):
            for file in files:
                if file.endswith(('.c', '.h')):
                    c_files.append(os.path.join(root, file))
        
        print(f"在 {len(c_files)} 个文件中搜索 {self.api_name}...")
        
        for file_path in c_files:
            self._extract_from_file(file_path)
        
        return self._filter_results()
    
    def _extract_from_file(self, file_path):
        """从单个文件中提取API调用"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()
                
                # 只匹配函数声明
                pattern = rf'\b{re.escape(self.api_name)}\s*\(\s*([^)]*?)\s*\)\s*;'
                matches = re.finditer(pattern, content, re.MULTILINE | re.DOTALL)
                
                for match in matches:
                    self._process_match(match, file_path, content)
                    
        except Exception as e:
            pass
    
    def _process_match(self, match, file_path, content):
        """处理匹配到的API调用"""
        args_text = match.group(1).strip()
        
        # 获取函数名
        function_name = self._find_enclosing_function(content, match.start())
        
        # 获取行号
        line_number = content[:match.start()].count('\n') + 1
        
        # 只处理声明
        arguments = self._parse_parameter_declarations(args_text)
        
        # 计算声明的完整性分数
        completeness_score = self._calculate_completeness_score(arguments)
        
        call_info = {
            'file': os.path.basename(file_path),
            'file_path': file_path,
            'function': function_name,
            'line': line_number,
            'location': f"{os.path.basename(file_path)}:{line_number}",
            'arguments': arguments,
            'full_call': match.group(0).strip(),
            'completeness_score': completeness_score,
            'argument_count': len(arguments)
        }
        
        self.results.append(call_info)
    
    def _calculate_completeness_score(self, arguments):
        """计算声明的完整性分数"""
        if not arguments:
            return 0
        
        score = 0
        for arg in arguments:
            type_info = arg['type_info']
            if type_info['base_type'] != 'unknown':
                score += 2
            if type_info['is_pointer']:
                score += 1
            if type_info['is_struct'] or type_info['typedef_original']:
                score += 3
        
        return score
    
    def _filter_results(self):
        """过滤结果，只保留最完整的声明"""
        if not self.results:
            return []
        
        # 按完整性分数排序
        sorted_results = sorted(self.results, key=lambda x: x['completeness_score'], reverse=True)
        
        # 使用集合跟踪已经看到的声明签名
        seen_signatures = set()
        filtered_results = []
        
        for result in sorted_results:
            # 创建声明签名（基于参数类型）
            signature = self._create_signature(result)
            
            if signature not in seen_signatures:
                seen_signatures.add(signature)
                filtered_results.append(result)
                
                # 如果找到非常完整的声明，就停止收集
                if result['completeness_score'] >= 5:
                    break
        
        return filtered_results[:3]  # 最多返回3个最完整的声明
    
    def _create_signature(self, result):
        """创建声明签名"""
        param_types = []
        for arg in result['arguments']:
            type_info = arg['type_info']
            param_type = f"{type_info['base_type']}{'_ptr' if type_info['is_pointer'] else ''}"
            param_types.append(param_type)
        
        return f"{result['argument_count']}:{','.join(param_types)}"
    
    def _find_enclosing_function(self, content, position):
        """查找包含API调用的函数名"""
        text_before = content[:position]
        function_pattern = r'(\w+)\s+(\w+)\s*\([^{]*\)\s*\{'
        matches = list(re.finditer(function_pattern, text_before))
        
        if matches:
            return matches[-1].group(2)
        
        return 'global'
    
    def _parse_parameter_declarations(self, params_text):
        """解析函数声明中的参数"""
        if not params_text or params_text == 'void':
            return []
        
        arguments = []
        current_param = ""
        paren_depth = 0
        bracket_depth = 0
        
        for char in params_text + ',':
            if char == '(':
                paren_depth += 1
            elif char == ')':
                paren_depth -= 1
            elif char == '[':
                bracket_depth += 1
            elif char == ']':
                bracket_depth -= 1
            
            if char == ',' and paren_depth == 0 and bracket_depth == 0:
                param_text = current_param.strip()
                if param_text:
                    # 提取参数名和类型
                    param_name_match = re.search(r'(\w+(?:\s*\[\s*\d*\s*\])*)$', param_text)
                    if param_name_match:
                        param_name = param_name_match.group(1)
                        param_type = param_text.replace(param_name, '').strip()
                    else:
                        param_name = param_text
                        param_type = param_text
                    
                    type_info = self.type_analyzer.get_parameter_type_info(param_type)
                    
                    arguments.append({
                        'index': len(arguments),
                        'name': param_name,
                        'declaration': param_text,
                        'type_info': type_info
                    })
                current_param = ""
            else:
                current_param += char
        
        return arguments


def recursive_api_extraction(project_path, api_name, output_dir="recursive_output"):
    """
    支持递归结构体分析的API提取主函数
    """
    os.makedirs(output_dir, exist_ok=True)
    report_file = os.path.join(output_dir, f"{api_name}_recursive_report.txt")
    
    print(f"开始提取 API: {api_name}")
    print("=" * 50)
    
    # 使用支持递归的提取器
    extractor = RecursiveAPIExtractor(api_name, project_path)
    results = extractor.extract_from_project()
    
    if results:
        print(f"找到 {len(results)} 个最完整的声明")
        
        # 输出结果到控制台和文件
        with open(report_file, 'w', encoding='utf-8') as f:
            f.write(f"递归结构体API参数提取报告 - {api_name}\n")
            f.write("=" * 80 + "\n\n")
            
            for i, call in enumerate(results, 1):
                print(f"\n{i}. 文件: {call['file']}:{call['line']}")
                print(f"   位置: {call['function']} 函数中")
                print(f"   完整声明: {call['full_call']}")
                print("   详细参数分析:")
                
                f.write(f"{i}. 文件: {call['file']}:{call['line']}\n")
                f.write(f"   位置: {call['function']} 函数中\n")
                f.write(f"   完整声明: {call['full_call']}\n")
                f.write("   详细参数分析:\n")
                
                for arg in call['arguments']:
                    type_info = arg['type_info']
                    
                    print(f"     参数 {arg['index']}: {arg['declaration']}")
                    print(f"       参数名: {arg['name']}")
                    print(f"       基础类型: {type_info['base_type']}")
                    print(f"       是否指针: {type_info['is_pointer']}")
                    
                    f.write(f"     参数 {arg['index']}: {arg['declaration']}\n")
                    f.write(f"       参数名: {arg['name']}\n")
                    f.write(f"       基础类型: {type_info['base_type']}\n")
                    f.write(f"       是否指针: {type_info['is_pointer']}\n")
                    
                    if type_info['typedef_original']:
                        print(f"       typedef原类型: {type_info['typedef_original']}")
                        f.write(f"       typedef原类型: {type_info['typedef_original']}\n")
                    
                    if type_info['is_struct'] and type_info['struct_definition']:
                        print(f"       结构体类型: {type_info['base_type']}")
                        print(f"       结构体定义文件: {type_info['struct_definition']['file']}")
                        print(f"       完整结构体定义:")
                        for line in type_info['struct_definition']['full_definition'].split('\n'):
                            print(f"         {line}")
                        
                        f.write(f"       结构体类型: {type_info['base_type']}\n")
                        f.write(f"       结构体定义文件: {type_info['struct_definition']['file']}\n")
                        f.write(f"       完整结构体定义:\n")
                        for line in type_info['struct_definition']['full_definition'].split('\n'):
                            f.write(f"         {line}\n")
                        
                        # 递归显示嵌套结构体
                        if type_info['nested_types']:
                            print(f"       嵌套类型:")
                            f.write(f"       嵌套类型:\n")
                            for nested_type in type_info['nested_types']:
                                nested_info = extractor.type_analyzer.get_recursive_type_info(nested_type)
                                if nested_info:
                                    print(f"         - {nested_type}: {nested_info.get('type', 'unknown')}")
                                    f.write(f"         - {nested_type}: {nested_info.get('type', 'unknown')}\n")
                                    if nested_info.get('definition'):
                                        print(f"           定义:")
                                        f.write(f"           定义:\n")
                                        for line in nested_info['definition'].split('\n'):
                                            print(f"             {line}")
                                            f.write(f"             {line}\n")
                    
                    print()  # 空行分隔参数
                    f.write("\n")
                
                f.write("\n" + "-" * 80 + "\n\n")
        
        print(f"\n递归分析报告已保存到: {report_file}")
        return results
    else:
        print("未找到完整的声明")
        return []


def main():
    """命令行接口"""
    parser = argparse.ArgumentParser(description='支持递归结构体分析的C语言API参数提取工具')
    parser.add_argument('project_path', help='C项目路径')
    parser.add_argument('api_name', help='要提取的API名称')
    parser.add_argument('-o', '--output', default=r'datas\SA-ParamExtract', help='输出目录')
    
    args = parser.parse_args()

    missAPIs = []   
    with open('missapi_list.pkl', 'rb') as f:
        missAPIs = pickle.load(f)                 #加载已经缺失的API列表
    
    datas = [v for v in vars(Documents).values() if isinstance(v, dict)]
    for data in datas[1:]:
        for api in data["APIs"]:
            if api["api_name"] not in missAPIs:  #存在这个API
                args.project_path, args.api_name, args.output = r"D:\my1",api["api_name"],r"datas\SA-ParamExtract"
                if not os.path.exists(args.project_path):
                    print(f"错误: 项目路径 '{args.project_path}' 不存在")
                    return
                results = recursive_api_extraction(args.project_path, args.api_name, args.output)
                
                if results:
                    print(f"\n✅ 分析完成！成功提取 {len(results)} 个最完整的 {args.api_name} 声明。")
                else:
                    print(f"\n❌ 分析完成！未找到完整的 {args.api_name} 声明。")


if __name__ == "__main__":
    import sys
    
    if len(sys.argv) > 1:
        main()
    else:
        print("支持递归结构体分析的C语言API参数提取工具")
        print("过滤重复信息，只显示最完整的声明")
        print("\n用法: python recursive_api_extractor.py <项目路径> <API名称>")
        print("\n示例:")
        print("  python recursive_api_extractor.py D:\\my1 LOS_TaskCreateOnly")