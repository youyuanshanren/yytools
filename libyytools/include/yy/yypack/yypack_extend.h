/*
* Copyright (C) 2021 Duowan Inc. All rights reserved.
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
*    http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing,
* software distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/
// 基于 xpack 框架，适配为 yypack：FLAG 常量、Alias 与 Extend。

#ifndef YY_YYPACK_EXTEND_H
#define YY_YYPACK_EXTEND_H

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "yypack_config.h"
#include "yypack_util.h"

namespace yypack {

// 字段 FLAG
#define YY_PACK_FLAG_0  0
#define YY_PACK_FLAG_OE ( 1 << 0 )  // omitempty，encode 时跳过空值
#define YY_PACK_FLAG_M  ( 1 << 1 )  // mandatory，decode 时字段缺失抛异常
#define YY_PACK_FLAG_EN ( 1 << 2 )  // empty as null，encode 时空值输出 null
#define YY_PACK_FLAG_SL ( 1 << 3 )  // single line，pretty 时数组单行
#define YY_PACK_FLAG_ATTR       ( 1 << 15 )  // 预留给 XML 属性
#define YY_PACK_FLAG_XML_CONTENT ( 1 << 16 )  // 预留给 XML 内容节点

// 控制 FLAG
#define YY_PACK_CTRL_FLAG_INHERIT ( 1 << 0 )

/************************************************************************
 * @brief   字段别名描述
 *          格式：[def] [type:name[,flag,key@value]] ...
 *          例如："id xml:xid"、"json:_id xml:xid"
 ************************************************************************/
struct Alias
{
    const char* raw;    // 原始成员名
    const char* alias;  // 别名描述字符串

    struct Type
    {
        std::string                        name;
        std::set<std::string>              flags;
        std::map<std::string, std::string> kv_flags;
    };

    Alias( const char* _raw, const char* _alias )
        : raw( _raw ), alias( _alias )
    {
        std::vector<std::string> tps;
        Util::split( tps, alias, ' ' );

        for ( size_t i = 0; i < tps.size(); ++i )
        {
            std::vector<std::string> typeFlag;
            Util::split( typeFlag, tps[ i ], ':', 1 );

            if ( typeFlag.size() == 1 )
            {
                // 无类型前缀：全局默认别名
                def = tps[ i ];
            }
            else
            {
                Type tp;
                std::vector<std::string> nameFlags;
                Util::split( nameFlags, typeFlag[ 1 ], ',' );
                tp.name = nameFlags[ 0 ];
                if ( nameFlags.size() > 1 )
                {
                    for ( size_t j = 1; j < nameFlags.size(); ++j )
                    {
                        std::vector<std::string> kvFlag;
                        Util::split( kvFlag, nameFlags[ j ], '@', 1 );
                        if ( kvFlag.size() == 1 )
                        {
                            tp.flags.insert( nameFlags[ j ] );
                        }
                        else
                        {
                            tp.kv_flags[ kvFlag[ 0 ] ] = kvFlag[ 1 ];
                        }
                    }
                }

                types[ typeFlag[ 0 ] ] = tp;
            }
        }
    }

    /************************************************************************
     * @brief   按后端类型名选择别名
     ************************************************************************/
    const char* Name( const char* type ) const
    {
        std::map<std::string, Type>::const_iterator iter = types.find( type );
        if ( iter == types.end() )
        {
            if ( def.empty() )
            {
                return raw;
            }
            return def.c_str();
        }
        return iter->second.name.c_str();
    }

    /************************************************************************
     * @brief   查询类型别名上的附加 flag / kv flag
     ************************************************************************/
    bool Flag( const std::string& type,
               const std::string& flag,
               std::string*       value = nullptr ) const
    {
        std::map<std::string, Type>::const_iterator it1 = types.find( type );
        if ( it1 != types.end() )
        {
            if ( it1->second.flags.find( flag ) != it1->second.flags.end() )
            {
                return true;
            }
            std::map<std::string, std::string>::const_iterator it2 =
                it1->second.kv_flags.find( flag );
            if ( it2 != it1->second.kv_flags.end() )
            {
                if ( nullptr != value )
                {
                    *value = it2->second;
                }
                return true;
            }
        }
        return false;
    }

private:
    std::string                def;  // 全局默认别名
    std::map<std::string, Type> types;
};

/************************************************************************
 * @brief   字段扩展信息（FLAG + 控制标记 + 可选别名）
 ************************************************************************/
struct Extend
{
    int          flag;
    int          ctrl_flag;
    const Alias* alias;

    Extend( int _flag, const Alias* _alias )
        : flag( _flag ), ctrl_flag( 0 ), alias( _alias )
    {
    }

    explicit Extend( const Extend* ext )
    {
        if ( nullptr != ext )
        {
            flag      = ext->flag;
            ctrl_flag = ext->ctrl_flag;
            alias     = ext->alias;
        }
        else
        {
            flag      = 0;
            ctrl_flag = 0;
            alias     = nullptr;
        }
    }

    static int Flag( const Extend* ext )
    {
        return nullptr == ext ? 0 : ext->flag;
    }

    static int CtrlFlag( const Extend* ext )
    {
        return nullptr == ext ? 0 : ext->ctrl_flag;
    }

    static bool AliasFlag( const Extend*      ext,
                           const std::string& type,
                           const std::string& flag,
                           std::string*       value = nullptr )
    {
        if ( nullptr == ext || nullptr == ext->alias )
        {
            return false;
        }
        return ext->alias->Flag( type, flag, value );
    }

    static bool OmitEmpty( const Extend* ext )
    {
        return nullptr != ext && ( ext->flag & YY_PACK_FLAG_OE );
    }

    static bool EmptyNull( const Extend* ext )
    {
        return nullptr != ext && ( ext->flag & YY_PACK_FLAG_EN );
    }

    static bool Mandatory( const Extend* ext )
    {
        return nullptr != ext && ( ext->flag & YY_PACK_FLAG_M );
    }

    static bool Attribute( const Extend* ext )
    {
        return nullptr != ext && ( ext->flag & YY_PACK_FLAG_ATTR );
    }

    static bool XmlContent( const Extend* ext )
    {
        return nullptr != ext && ( ext->flag & YY_PACK_FLAG_XML_CONTENT );
    }
};

}  // namespace yypack

#endif  // YY_YYPACK_EXTEND_H
