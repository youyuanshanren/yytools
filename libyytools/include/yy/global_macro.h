/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   全局通用宏集合：类型转换、字符串化、数据成员管理
 *          提供 TO_* / SCAST / RCAST 等类型转换宏、NO_USED 等语句宏，
 *          以及 DATA_STRUCT / DATA_NEW / DATA_DELET 一族用于把类的
 *          实现数据放进 PImpl 隐藏结构的成员管理宏，
 *          还有 DELETE_COPY / DELETE_MOVE 等拷贝/移动语义禁用宏。
 * @file    global_macro.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-06
 * **********************************************************************
 * @remarks
 * - 本头是全库的基础宏头，被几乎所有其它头依赖，
 *   只包含标准头 <memory>，请勿在其中引入业务头文件，避免循环依赖。
 * - PImpl 三件套的使用约定：
 *     class Foo {
 *         DATA_STRUCT_UNIQUE( Foo )   // 声明 std::unique_ptr<FooData> _pdata;
 *     public:
 *         Foo() : DATA_NEW_UNIQUE( Foo ) {}     // 构造并 new
 *         ~Foo() { DATA_DELET }                // 析构并 delete
 *     };
 *   DATA_STRUCT 家族有 raw / shared / unique 三个版本，
 *   配套的 DATA_NEW / DATA_INIT / DATA_DELET 必须成对使用。
 * - DATA_DELET 用 delete 而非 delete[]，仅适用于 new 出来的单对象。
 * - DELETE_COPY / DELETE_MOVE / DELETE_COPY_MOVE 会把相应构造函数与
 *   赋值运算符声明为 deleted，用于表达"该类型不可拷贝/移动"的语义。
 * - CONSTRUCT_MOVE_COPY 提供移动构造的自定义实现，
 *   用于管理 _pdata 的所有权转移；需配合 DATA_STRUCT 家族使用。
 * - TO_* 系列基于 static_cast 做显式类型转换，
 *   RCAST 基于 reinterpret_cast；两者都不做运行时检查。
 ************************************************************************/

#pragma once

#include <memory>

//
#define NO_USED( v )   (void)( v );

#define TO_INT( v )    static_cast<int>( v )

#define TO_UINT( v )   static_cast<uint32_t>( v )

#define TO_ULONG( v )  static_cast<unsigned long>( v )

#define TO_LONG( v )   static_cast<long>( v )

#define TO_LLONG( v )  static_cast<long long>( v )

#define TO_ULLONG( v ) static_cast<unsigned long long>( v )

#define TO_DOUBLE( s ) static_cast<double>( s )

#define TO_BOOL( a )   static_cast<bool>( a )

#define TO_UCHAR( a )  static_cast<uint8_t>( a )

#define TO_CHAR( a )   static_cast<char>( a )

#define TO_USHORT( a ) static_cast<uint16_t>( a )

#define TO_SHORT( a )  static_cast<int16_t>( a )

#define TO_SIZE( a )   static_cast<size_t>( a )

#define TO_UCHARP( a ) reinterpret_cast<uint8_t*>( a )

#define SCAST( s, v )  static_cast<s>( v )

#define RCAST( s, v )  reinterpret_cast<s>( v )

#define STR_BOOL( b )  ( ( b ) ? " Success " : " Failed " )

#define SIZEOF( a )    static_cast<uint32_t>( sizeof( a ) )

// 调用方法
#define InvokeSlot( a ) ( #a )

#define RegType( a )    ( #a )

#define TO_STRING( a )  ( #a )

#define STR_VALUE( a )  ( #a )

// 类
#define DATA_STRUCT( name )       struct name##Data* _pdata = nullptr;

#define DATA_NEW( name )          _pdata( new name##Data )

#define DATA_INIT( name, value )  _pdata( new name##Data( value ) )

#define DATA_DELET                delete _pdata;

#define DATA_STRUCT_SHARE( name ) std::shared_ptr<struct name##Data> _pdata;

#define DATA_NEW_SHARE( name )    _pdata( std::make_shared<name##Data>() )

#define DATA_INIT_SHARE( name, value ) \
    _pdata( std::make_shared<name##Data>( value ) )

#define DATA_STRUCT_UNIQUE( name ) std::unique_ptr<struct name##Data> _pdata;

#define DATA_NEW_UNIQUE( name )    _pdata( std::make_unique<name##Data>() )

#define DATA_INIT_UNIQUE( name, value ) \
    _pdata( std::make_unique<name##Data>( value ) )

#define STATIC_GP( name ) static name gs;

#define D_D( name )       name##Data& data = *_pdata;

#define DELETE_CONSTRUCT_ASSIGN( classname ) \
    classname& operator=( classname& ) = delete;

#define DELETE_CONSTRUCT_COPY( classname ) classname( classname& ) = delete;

#define DELETE_COPY( classname )                       \
    classname( const classname& )            = delete; \
    classname& operator=( const classname& ) = delete;

#define DELETE_MOVE( classname )                  \
    classname( classname&& )            = delete; \
    classname& operator=( classname&& ) = delete;

#define DELETE_COPY_MOVE( classname ) \
    DELETE_COPY( classname )          \
    DELETE_MOVE( classname )

#define CONSTRUCT_MOVE_COPY( classname ) \
    classname( classname&& t )           \
    {                                    \
        if ( _pdata != nullptr )         \
        {                                \
            delete _pdata;               \
        }                                \
        _pdata   = t._pdata;             \
        t._pdata = nullptr;              \
    }
