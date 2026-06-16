# encoding:utf-8
import os
from pickle import TRUE
import string
import sys
import re
from datetime import datetime
#import chardet

#插入的声明
statement ="""/*******************************************************************************
 * @copyright
 * Copyright (c)
 * *****************************************************************************
 * @brief
 * @file    #File#
 * @author  
 * @version 0.0.1
 * @date    #Date#
 * *****************************************************************************
 * @remarks
 ******************************************************************************/
 """

current_py_path = sys.argv[0]
currnt_path, py_name = os.path.split(current_py_path)
#path = sys.path[0]
clang_fomart_path = currnt_path + R'\clang-format.exe'
clang_fomart_file = currnt_path + R'\.clang-format'
clang_fomart_c_file = currnt_path + R'\c.clang-format'

def add_copyright(path):  #扫描文件内容
    try:
        # utf-8-sig utf-8 BOM
        with open(path, 'r+', encoding="utf-8-sig") as f:
            f.seek(0,0)
            content = f.read()
            if content.count("* Copyright (c)") :
                print("Copyright already exists."  + " ["+ path+"]")
                return
            else:
                f.seek(0,0)
                filename = os.path.basename(path)
                versionstr = statement.replace("#File#",str(filename),1)
                # 获取当前日期和时间
                now = datetime.now()
                # 将其格式化为字符串
                date_string = now.strftime("%Y-%m-%d")
                versionstr1 = versionstr.replace("#Date#",date_string,1)
                f.write(versionstr1 + '\n' + content)
                print("Copyright add ok."  + " ["+ path+"]")

    except Exception as ex:
        print("ERROR! exception:" + str(ex) + " ["+ path+"]")

#不需要扫描的文件夹
except_path = [".vs",
               "cmake",
               "3rd", 
               "depend",
               "qml",
               "res",
               "doc",
               "scripts",
               "target",
               "tools",
               "moc",
               "uic",
               "arg",
               "3rdparty",
               ".git",
               ".github",
               "build",
               "common"] 

def is_except(path: str):
    tx1,path_name = os.path.split(path)
    if path_name in except_path:
        print(path_name + " in except_path, continue!")
        return True
    return False

def ScanFolder(path,files): #扫描文件夹
    mlist =[]
    for file in files: #遍历文件夹
        if file in except_path:
            print(file + " in except_path, continue!")
            continue
        newpath = path+"\\"+file
        if os.path.isdir(newpath): #如果是文件打开文件 深度优先遍历
            mlist+=ScanFolder(newpath, os.listdir(newpath))
        elif (os.path.splitext(newpath)[-1] in [".h",".hpp",".cpp",".c",".cc"]):
            mlist.append(newpath)
    return mlist


def code_file_scanf(work_dir):
    files = os.listdir(work_dir)
    list = ScanFolder(work_dir, files)
    return list

def get_file_extension(file_path):
    # 分离文件名和扩展名
    file_name, file_ext = os.path.splitext(file_path)
    # 去除扩展名前的点（可选）
    return file_ext.lstrip('.')

def format_set_file(file):
    if get_file_extension(file) == "c":
        cmd = clang_fomart_path + " -style=file:" + clang_fomart_c_file + " -i " + file
        err = os.system(cmd)
        if err != 0 :
            print("ERROR! clang-format:"+str(err) + ":" + cmd)
        else:
            print("OK! clang-format:[" + file + "]")
    else:
        # cmd = R".\clang-format.exe -style=file:.\.clang-format -i " + file
        cmd = clang_fomart_path + " -style=file:" + clang_fomart_file + " -i " + file
        err = os.system(cmd)
        if err != 0 :
            print("ERROR! clang-format:"+str(err) + ":" + cmd)
        else:
            print("OK! clang-format:[" + file + "]")

def format_set_path(path):
    print(path)
    file_list = code_file_scanf(path);
    for file in file_list:
        format_set_file(file)
        add_copyright(file)

def format_all_code():
    path = currnt_path + "\\..\\code"  #代码目录
    abs_path = os.path.abspath(path)
    format_set_path(abs_path)

if __name__=="__main__":
    try:
        print("##################")
        print("format begin")
        print("current path:" + currnt_path)
        print("##################")
        if len(sys.argv) == 1:
            print("format all code file")
            format_all_code()
        else :
            cmd = sys.argv[1]
            print("format:"+ cmd)
            if(os.path.isdir(cmd)):
                format_set_path(cmd)
            else:
                if( os.path.splitext(cmd)[-1] in [".h",".hpp",".cpp",".c"]):
                    format_set_file(cmd)
                    add_copyright(cmd)
                else:
                    print("file:"+ cmd + "cant't format")
        print("##################")
        print("format finish!")
        print("##################")
        input('press any key exit')
    except Exception as ex:
        print("ERROR! exception:" + str(ex))
