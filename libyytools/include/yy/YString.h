/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   字符串工具集：分割、查找、替换、裁剪、填充、大小写转换、
 *          数值转换、HTML/XML 转义与 shell 转义
 *          全部基于 std::string_view 实现，不做无谓的内存拷贝；
 *          另提供基于容器的 join 模板用于拼接字符串序列。
 *          自由函数统一收拢为 YString 类的静态方法。
 * @file    YString.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:18
 * **********************************************************************
 * @remarks
 * - 依赖 std::string_view（<string_view>），基线为 C++17。
 * - string_view 系列接口不拷贝数据，返回的视图**有效期与源字符串绑定**，
 *   源字符串销毁后视图失效；trim 系列返回的也是视图，
 *   若需长期持有请自行转 std::string。
 * - toInt / toDouble 解析失败时返回调用方传入的默认值，不抛异常。
 * - htmlEscape / htmlUnescape、xmlEscape / xmlUnescape 为成对使用，
 *   XML 解码时非法实体（如 &#1;）会被丢弃而非报错。
 * - shellQuote / shellEscape 用于把外部输入安全地拼进命令行，
 *   仍需调用方自行校验业务白名单——转义不等于授权。
 ************************************************************************/
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {
using StringList = std::vector<std::string>;

/************************************************************************
 * @class   YString
 * @brief   字符串工具集（静态方法）
 * @date    2023-04-28 17:18
 * **********************************************************************
 * @remarks
 * 全部方法基于 std::string_view 实现，不做无谓的内存拷贝。
 ************************************************************************/
class YString
{
public:
    /************************************************************************
     * @brief   字符串分割函数
     * @param   tokens 分割后的字符串列表
     * @param   self 需要分割的字符串
     * @param   delimiters 分隔符字符串
     * @return  size_t 分割后的字符串列表的大小
     ************************************************************************/
    static YY_API size_t stringSplit( StringList& tokens,
                                      const std::string& self,
                                      const std::string& delimiters );

    /************************************************************************
     * @brief   字符串分割函数
     * @param   tokens 分割后的字符串列表
     * @param   self 需要分割的字符串
     * @param   delim 分隔符
     * @return  size_t 分割后的字符串列表的大小
     ************************************************************************/
    static YY_API size_t stringSplitChar( StringList& tokens,
                                          const std::string& self,
                                          char delim );

    /************************************************************************
     * @brief   获取不含路径的文件名
     * @param   filename
     * @return  返回 std::string_view 类型的值
     ************************************************************************/
    static YY_API std::string_view getFileBaseName( const char* filename );

    /************************************************************************
     * @brief   获取当前进程名称
     * @return  返回 std::string 类型的值
     ************************************************************************/
    static YY_API std::string getSelfProcessName();

    /************************************************************************
     * @brief   判断字符串是否包含子串
     * @param   str 原字符串
     * @param   sub 子串
     * @return  true 表示包含；false 表示不包含
     ************************************************************************/
    static YY_API bool contains( std::string_view str,
                                 std::string_view sub ) noexcept;

    /************************************************************************
     * @brief   判断字符串是否以指定前缀开头
     * @param   str
     * @param   prefix
     * @return  true 表示成功；false 表示失败
     ************************************************************************/
    static YY_API bool startsWith( std::string_view str,
                                   std::string_view prefix ) noexcept;

    /************************************************************************
     * @brief   判断字符串是否以指定后缀结尾
     * @param   str
     * @param   suffix
     * @return  true 表示成功；false 表示失败
     ************************************************************************/
    static YY_API bool endsWith( std::string_view str,
                                 std::string_view suffix ) noexcept;

    /************************************************************************
     * @brief   查找子串第一次出现的位置
     * @param   str
     * @param   sub
     * @param   pos 起始查找位置
     * @return  size_t 出现位置；未找到返回 std::string::npos
     ************************************************************************/
    static YY_API size_t indexOf( std::string_view str,
                                  std::string_view sub,
                                  size_t pos = 0 ) noexcept;

    /************************************************************************
     * @brief   查找子串最后一次出现的位置
     * @param   str
     * @param   sub
     * @param   pos 由此位置向前查找（默认 npos 表示从末尾开始）
     * @return  size_t 出现位置；未找到返回 std::string::npos
     ************************************************************************/
    static YY_API size_t lastIndexOf( std::string_view str,
                                      std::string_view sub,
                                      size_t pos = std::string::npos ) noexcept;

    /************************************************************************
     * @brief   将字符串中的所有 from 子串替换为 to
     * @param   str 原字符串
     * @param   from 被替换的子串（空串直接返回原串拷贝）
     * @param   to 替换内容
     * @return  std::string 替换后的新字符串
     ************************************************************************/
    static YY_API std::string replaceAll( std::string_view str,
                                          std::string_view from,
                                          std::string_view to );

    /************************************************************************
     * @brief   用分隔符拼接容器中的字符串元素
     * @tparam Container 元素可转换为 string_view 的容器类型
     * @param   container 待拼接的容器
     * @param   delim 分隔符
     * @return  各元素以 delim 连接后的字符串
     ************************************************************************/
    template <typename Container>
    static std::string join( const Container& container,
                             std::string_view delim )
    {
        std::string out;
        bool first = true;
        for ( const auto& item : container )
        {
            if ( !first )
            {
                out.append( delim.data(), delim.size() );
            }
            first = false;
            const std::string_view sv( item );
            out.append( sv.data(), sv.size() );
        }
        return out;
    }

    /************************************************************************
     * @brief   字符串分割（便捷版，返回分割结果列表）
     * @param   str 原字符串
     * @param   delim 分隔符（单字符版本）
     * @param   limit 最大段数；0 表示不限；达到上限后剩余内容并入最后一段
     * @param   keep_empty 是否保留空段
     * @return  StringList 分割结果
     ************************************************************************/
    static YY_API StringList split( std::string_view str,
                                    char delim,
                                    size_t limit    = 0,
                                    bool keep_empty = false );

    /************************************************************************
     * @brief   字符串分割（便捷版，多字符分隔符）
     * @param   str 原字符串
     * @param   delim 分隔符字符串（完整匹配，如 "," 或 "->"）
     * @param   limit 最大段数；0 表示不限；达到上限后剩余内容并入最后一段
     * @param   keep_empty 是否保留空段
     * @return  StringList 分割结果
     ************************************************************************/
    static YY_API StringList split( std::string_view str,
                                    std::string_view delim,
                                    size_t limit    = 0,
                                    bool keep_empty = false );

    /************************************************************************
     * @brief   去除字符串首尾的指定字符（默认空白字符）
     * @param   str
     * @param   chars 需要去除的字符集合
     * @return  std::string_view 修剪后的视图（零拷贝，生命周期与入参绑定）
     ************************************************************************/
    static YY_API std::string_view trim(
        std::string_view str,
        std::string_view chars = " \t\n\r\f\v" ) noexcept;

    /************************************************************************
     * @brief   去除字符串左侧的指定字符（默认空白字符）
     * @param   str
     * @param   chars 需要去除的字符集合
     * @return  std::string_view 修剪后的视图（零拷贝，生命周期与入参绑定）
     ************************************************************************/
    static YY_API std::string_view trimLeft(
        std::string_view str,
        std::string_view chars = " \t\n\r\f\v" ) noexcept;

    /************************************************************************
     * @brief   去除字符串右侧的指定字符（默认空白字符）
     * @param   str
     * @param   chars 需要去除的字符集合
     * @return  std::string_view 修剪后的视图（零拷贝，生命周期与入参绑定）
     ************************************************************************/
    static YY_API std::string_view trimRight(
        std::string_view str,
        std::string_view chars = " \t\n\r\f\v" ) noexcept;

    /************************************************************************
     * @brief   左侧填充至指定宽度
     * @param   str
     * @param   width 目标宽度
     * @param   pad 填充字符
     * @return  返回 std::string 类型的值
     ************************************************************************/
    static YY_API std::string padLeft( std::string_view str,
                                       size_t width,
                                       char pad = ' ' );

    /************************************************************************
     * @brief   右侧填充至指定宽度
     * @param   str
     * @param   width 目标宽度
     * @param   pad 填充字符
     * @return  返回 std::string 类型的值
     ************************************************************************/
    static YY_API std::string padRight( std::string_view str,
                                        size_t width,
                                        char pad = ' ' );

    /************************************************************************
     * @brief   转小写（仅 ASCII 字母，多字节内容不受影响）
     * @param   str
     * @return  返回 std::string 类型的值
     ************************************************************************/
    static YY_API std::string toLower( std::string_view str );

    /************************************************************************
     * @brief   转大写（仅 ASCII 字母，多字节内容不受影响）
     * @param   str
     * @return  返回 std::string 类型的值
     ************************************************************************/
    static YY_API std::string toUpper( std::string_view str );

    /************************************************************************
     * @brief   字符串转 int（非法输入返回默认值，不抛异常）
     * @param   str
     * @param   default_val 转换失败（空串/含非法字符/越界）时的返回值
     * @return  返回 int 类型的值
     ************************************************************************/
    static YY_API int toInt( std::string_view str, int default_val = 0 );

    /************************************************************************
     * @brief   字符串转 double（非法输入返回默认值，不抛异常）
     * @param   str
     * @param   default_val 转换失败（空串/含非法字符/越界）时的返回值
     * @return  返回 double 类型的值
     ************************************************************************/
    static YY_API double toDouble( std::string_view str,
                                   double default_val = 0.0 );

    /************************************************************************
     * @brief   HTML 转义（& < > " '）
     * @param   str 原字符串（UTF-8 / 任意字节串）
     * @return  std::string 转义结果
     ************************************************************************/
    static YY_API std::string htmlEscape( std::string_view str );

    /************************************************************************
     * @brief   HTML 反转义（命名实体 + 十进制/十六进制数字实体）
     * @param   str 含实体的字符串
     * @return  std::string 反转义结果
     ************************************************************************/
    static YY_API std::string htmlUnescape( std::string_view str );

    /************************************************************************
     * @brief   XML 转义（过滤 XML 1.0 非法控制字符后做实体转义）
     * @param   str 原字符串
     * @return  std::string 转义结果
     ************************************************************************/
    static YY_API std::string xmlEscape( std::string_view str );

    /************************************************************************
     * @brief   XML 反转义（命名实体 + 数字实体，并过滤非法控制字符）
     * @param   str 含实体的字符串
     * @return  std::string 反转义结果
     ************************************************************************/
    static YY_API std::string xmlUnescape( std::string_view str );
};

/************************************************************************
 * @brief   shell 方言
 * @date    2026-12-09
 ************************************************************************/
enum class YShellFlavor
{
    Posix,   ///< POSIX sh / bash / dash：单引号包裹，' 写成 '\''
    Windows  ///< Windows cmd.exe：双引号包裹，% 写成 %%
};

/************************************************************************
 * @brief   POSIX shell 单引号转义
 * @param   str 原始参数
 * @return  std::string 可直接拼进命令行的安全片段
 ************************************************************************/
YY_API std::string shellQuote( std::string_view str );

/************************************************************************
 * @brief   Boyer-Moore-Horspool 快速子串匹配器（预编译跳表）
 * @date    2026-12-22
 ************************************************************************/
class YY_API YStringMatcher
{
    DATA_STRUCT_UNIQUE( YStringMatcher )

public:
    explicit YStringMatcher( std::string_view pattern ) noexcept;

    /************************************************************************
     * @brief   拷贝构造（深拷贝跳表）
     ************************************************************************/
    YStringMatcher( const YStringMatcher& other );

    /************************************************************************
     * @brief   拷贝赋值
     ************************************************************************/
    YStringMatcher& operator=( const YStringMatcher& other );

    /************************************************************************
     * @brief   移动构造
     ************************************************************************/
    YStringMatcher( YStringMatcher&& other ) noexcept;

    /************************************************************************
     * @brief   移动赋值
     ************************************************************************/
    YStringMatcher& operator=( YStringMatcher&& other ) noexcept;

    /************************************************************************
     * @brief   析构
     ************************************************************************/
    ~YStringMatcher();

    [[nodiscard]] size_t indexIn( std::string_view text,
                                  size_t from = 0 ) const noexcept;

    [[nodiscard]] std::string_view pattern() const noexcept;

private:
    // _pattern / _skip 下沉到 YStringMatcherData（YString.cpp），
    // 头文件只见 unique_ptr<_pdata>。
};

/************************************************************************
 * @brief   shell 转义（按方言）
 * @param   str 原始参数
 * @param   flavor 目标 shell 方言，默认 Posix
 * @return  std::string 可直接拼进命令行的安全片段
 ************************************************************************/
YY_API std::string shellEscape( std::string_view str,
                                YShellFlavor flavor = YShellFlavor::Posix );

}  // namespace yy
