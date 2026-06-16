import os
import re

def find_files_with_chinese(root_folder):
    print(f"begin find path: {root_folder}=====================================")
    """查找 root_folder 目录下所有 .h 和 .cpp 文件中，双引号内含中文的文件"""
    pattern = re.compile(r'"([^"]*[\u4e00-\u9fff]+[^"]*)"')  # 直接匹配双引号内包含中文的内容
    
    for dirpath, _, filenames in os.walk(root_folder):
        for filename in filenames:
            if filename.endswith(('.h', '.cpp')):
                file_path = os.path.join(dirpath, filename)
                relative_path = os.path.relpath(file_path, root_folder)
                
                try:
                    with open(file_path, 'r', encoding='utf-8') as f:
                        for line_number, line in enumerate(f, start=1):
                            if pattern.search(line):
                                print(f"{relative_path}: Line {line_number}")
                except (UnicodeDecodeError, FileNotFoundError, PermissionError):
                    pass  # 跳过无法读取的文件
    print("====================================================================")

# 避免code/depend文件夹影响,直接列出需要检查的文件夹
check_list = []
check_list.append("..\\code\\ui")
check_list.append("..\\code\\src")
check_list.append("..\\code\\diagram")
check_list.append("..\\code\\studio")
check_list.append("..\\code\\sources")
check_list.append("..\\code\\base")

for folder_path in check_list:
    find_files_with_chinese(folder_path)
