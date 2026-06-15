/**
 * Copyright (c) Chengdu BTS
 * All rights reserved.
 *------------------------------------------------------------------------------
 * \file global.h
 * \brief
 *------------------------------------------------------------------------------
 * \author WangYongliang:  youyuanshanren@163.com
 * \date   2023-04-06
 ******************************************************************************/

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

// invokeMethod
#define InvokeSlot( a ) ( #a )

#define RegType( a )    ( #a )

#define TO_STRING( a )  ( #a )

#define STR_VALUE( a )  ( #a )

// class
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
